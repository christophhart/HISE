/* ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace interpreter
{

bool Engine::useIndex = false;

namespace
{
	template <typename T> T readLayoutValue(const uint8* data)
	{
		T value;
		memcpy(&value, data, sizeof(value));
		return value;
	}

	void fillLayoutValues(ValueTree& layout, const uint8* data)
	{
		if (layout.hasType(Identifier("NativeType")))
		{
			auto type = Types::Helpers::getTypeFromTypeName(layout["type"].toString());

			if (type == Types::ID::Integer)
				layout.setProperty("Value", readLayoutValue<int>(data), nullptr);
			else if (type == Types::ID::Float)
				layout.setProperty("Value", readLayoutValue<float>(data), nullptr);
			else if (type == Types::ID::Double)
				layout.setProperty("Value", readLayoutValue<double>(data), nullptr);

			return;
		}

		for (int i = 0; i < layout.getNumChildren(); i++)
		{
			auto child = layout.getChild(i);
			if (child.hasType(Identifier("TemplateParameter")) || child.hasType(Identifier("Method")))
				layout.removeChild(i--, nullptr);
		}

		for (auto child : layout)
		{
			auto offset = (size_t)(int)child["offset"];
			auto address = data + offset;
			auto type = Types::Helpers::getTypeFromTypeName(child["type"].toString());

			if (type == Types::ID::Integer)
				child.setProperty("Value", readLayoutValue<int>(address), nullptr);
			else if (type == Types::ID::Float)
				child.setProperty("Value", readLayoutValue<float>(address), nullptr);
			else if (type == Types::ID::Double)
				child.setProperty("Value", readLayoutValue<double>(address), nullptr);
			else if (type == Types::ID::Pointer)
			{
				auto nested = child.getChildWithName("DataLayout");
				if (nested.isValid())
					fillLayoutValues(nested, address);
				else
					child.setProperty("Value", "0x" + String::toHexString(
						(uint64)readLayoutValue<void*>(address)), nullptr);
			}

			child.setProperty("address", "0x" + String::toHexString((uint64)address), nullptr);
		}
	}
}

Engine::Engine(jit::GlobalScope& scope, const Statement::Ptr rootTree_, UriLocationTree::Ptr locationTree_,
	jit::FunctionCollectionBase* sharedRoot):
  Executor(scope.getBreakpointOwner()),
  rootTree(rootTree_),
	locationTree(locationTree_),
	rootScope(new Scope(Scope::ScopeType::Root, nullptr, this, {})),
	borrowedRoot(sharedRoot),
	globalScope(scope)
{
	using namespace nodes;

	// Namespace blocks contain root-level definitions but do not execute as a block.
	// Register their functions and initialisers alongside direct root definitions.
	auto collectDefinition = [&](auto&& collect, const Statement::Ptr& c) -> void
	{
		if (auto block = c->getTyped<StatementBlock>())
		{
			for (const auto& child : block->childStatements)
				collect(collect, child);
		}
		else if (auto f = c->getTyped<Function>())
			rootFunctions.add(f);
		else if (auto tf = c->getTyped<TemplatedFunction>())
		{
			for (auto f : tf->childStatements)
			{
				if (auto df = f->getTyped<Function>())
					rootFunctions.add(df);
			}
		}
		else if (auto td = c->getTyped<TemplateDefinition>())
		{
			for (auto tdc : td->childStatements)
			{
				if (auto cs = tdc->getTyped<ClassStatement>())
					rootClassDefinitions.add(cs);
			}
		}
		else if (auto cs = c->getTyped<ClassStatement>())
			rootClassDefinitions.add(cs);
		else if (auto as = c->getTyped<Assignment>())
			rootVariableDefinitions.add(as);
		else if (auto cd = c->getTyped<ComplexTypeDefinition>())
			rootVariableDefinitions.add(cd);
	};

	if (auto st = rootTree->getTyped<SyntaxTree>())
	{
		for (const auto& c : st->childStatements)
			collectDefinition(collectDefinition, c);
	}

	// PASS 1: allocate scopes
	DefinitionBase::allocateChildStatements(rootTree.get(), rootScope.get());

	auto rootResult = rootScope->finalise(borrowedRoot.get());
	if (rootResult.failed())
		throw rootResult.getErrorMessage();

	// PASS 2: resolve data pointers
	rootTree->resolveDataPointersRecursive(rootScope.get());

	// Keep move targets stable so a paused UI thread only publishes a pointer to immutable data.
	auto collectMoveTargets = [&](auto&& collect, Statement* statement) -> void
	{
		if (statement->getTyped<nodes::InlinedFunction>())
			return;

		if (auto* block = statement->getTyped<StatementWithBlockExecutor>())
		{
			auto* executor = block->getBlockExecutor();

			for (int i = 0; i <= statement->childStatements.size(); ++i)
			{
				const auto& location = executor->locations[(size_t)i];
				if (location.charIndex >= 0)
					moveTargets.push_back({ statement, i, location });
			}
		}

		if (auto* conditional = statement->getTyped<nodes::IfStatement>())
		{
			auto addUnbracedBranch = [&](const Statement* branch)
			{
				if (branch == nullptr || branch->getTyped<StatementWithBlockExecutor>() != nullptr)
					return;

				auto* block = statement->parent.get();
				while (block != nullptr && block->getTyped<StatementWithBlockExecutor>() == nullptr)
					block = block->parent.get();

				if (block == nullptr)
					return;

				const Statement* directChild = statement;
				while (directChild->parent.get() != block)
					directChild = directChild->parent.get();

				for (int i = 0; i < block->childStatements.size(); ++i)
				{
				if (block->childStatements.getUnchecked(i) == directChild)
				{
					auto location = branch->locationBuilder->createLocation((int)branch->astNode[AstIds::charIndex]);
					if (location.charIndex >= 0)
						moveTargets.push_back({ block, i, location, branch });
					break;
				}
				}
			};

			addUnbracedBranch(conditional->trueBranch.get());
			addUnbracedBranch(conditional->falseBranch.get());
		}

		for (auto child : statement->childStatements)
			collect(collect, child);
	};

	collectMoveTargets(collectMoveTargets, rootTree.get());

	// MIR has already initialised borrowed root symbols; do not construct them twice.
	if (borrowedRoot == nullptr)
		for (auto i : rootVariableDefinitions)
			i->perform(rootScope.get(), nullptr);
}

Engine::~Engine()
{
	destroyNativeRoots();
}

const Statement* Engine::resolveBreakpoint(const UriBreakpoint& bp) const
{
	return resolveBreakpointTargets(bp).getFirst();
}

Array<UriLocationTree*> Engine::functionsAt(const UriLocation& location) const
{
	Array<UriLocationTree*> functions;
	if (locationTree == nullptr || location.charIndex < 0 || !locationTree->sameUriAndProcessorId(location))
		return functions;

	auto collect = [&](auto&& self, UriLocationTree& node) -> void
	{
		if (node.category == Identifier("Function"))
		{
			if (node.containsLocation(location)) functions.add(&node);
			return;
		}
		for (auto child : node)
			self(self, *child);
	};
	collect(collect, *locationTree);
	return functions;
}

Array<const Statement*> Engine::resolveBreakpointTargets(const UriBreakpoint& bp) const
{
	Array<const Statement*> targets;

	// Composed library functions need not share the root URI or even a contiguous file range.
	// Use the same mapped checkpoints as BlockExecutor, not offsets in the generated wrapper.
	const auto& builder = *rootTree->locationBuilder;
	if (!builder.sourceLines.empty() && bp.uri != builder.baseLocation.uri)
	{
		if (bp.line <= 0 || bp.processorId != builder.baseLocation.processorId)
			return targets;

		int firstColumn = std::numeric_limits<int>::max();
		for (const auto& target : moveTargets)
		{
			// Synthetic branch destinations and block exits are not statement starts.
			if (target.forcedBranch != nullptr || target.index >= target.block->childStatements.size())
				continue;

			const auto& location = target.location;
			if (location.line != bp.line || location.uri != bp.uri || location.col > firstColumn)
				continue;

			if (location.col < firstColumn)
			{
				firstColumn = location.col;
				targets.clear();
			}

			// Keep all specializations at this source position.
			targets.addIfNotAlreadyThere(target.block->childStatements.getUnchecked(target.index).get());
		}
		return targets;
	}

	// Specializations have overlapping source ranges but distinct executable statements.
	// Select the nearest source position once, not a later fallback in a discarded branch.
	int bestIndex = std::numeric_limits<int>::max();
	const Statement* candidate = nullptr;
	auto visit = [&](auto&& self, Statement* statement, const UriLocationTree& node) -> void
	{
		if (statement->getTyped<nodes::InlinedFunction>())
			return;

		if (statement->getTyped<StatementWithBlockExecutor>() != nullptr)
		{
			for (auto child : statement->childStatements)
			{
				auto location = statement->locationBuilder->createLocation((int)child->astNode[AstIds::charIndex]);

				if (!node.containsLocation(location) || location.charIndex < bp.charIndex ||
					location.charIndex > bestIndex)
					continue;

				if (location.charIndex < bestIndex)
				{
					targets.clear();
					bestIndex = location.charIndex;
				}
				else if (candidate != nullptr)
					continue;
				candidate = child;
			}
		}

		for (auto child : statement->childStatements)
			self(self, child, node);
	};

	for (auto* node : functionsAt(bp))
	{
		if (auto* fn = dynamic_cast<Statement*>(node->data->getProperty("statement").getObject()))
		{
			candidate = nullptr;
			visit(visit, fn, *node);
			if (candidate != nullptr) targets.add(candidate);
		}
	}
	return targets;
}

bool Engine::isWithinStatement(const Statement* statement, const Statement* ancestor)
{
	for (auto* node = statement; node != nullptr; node = node->parent.get())
		if (node == ancestor)
			return true;

	return false;
}

UriLocation Engine::moveInstructionPointer(const UriBreakpoint& newLocation)
{
	const auto frameId = pausedFrameId.load(std::memory_order_acquire);
	if (frameId == 0 || locationTree == nullptr || newLocation.charIndex < 0 ||
		!locationTree->sameUriAndProcessorId(newLocation))
		return {};

	auto* function = pausedFunction.load(std::memory_order_relaxed);
	auto* checkpoint = pausedStatement.load(std::memory_order_relaxed);
	auto functions = functionsAt(newLocation);
	if (std::none_of(functions.begin(), functions.end(), [function](const UriLocationTree* node)
		{ return node->data->getProperty("statement").getObject() == function; }))
		return {};

	const MoveTarget* best = nullptr;
	int distance = std::numeric_limits<int>::max();

	for (const auto& candidate : moveTargets)
	{
		if (!isWithinStatement(candidate.block, function) ||
			!candidate.location.sameUriAndProcessorId(newLocation))
			continue;

		const auto delta = candidate.location.charIndex - newLocation.charIndex;
		if (delta >= 0 && delta < distance)
		{
			best = &candidate;
			distance = delta;
		}
	}

	if (best == nullptr)
		return {};

	// Enter loops through their setup, never directly into an uninitialised body.
	const Statement* entry = best->forcedBranch != nullptr ? best->forcedBranch : best->block;
	if (best->forcedBranch == nullptr && best->index < entry->childStatements.size())
		entry = entry->childStatements.getUnchecked(best->index).get();

	for (auto* parent = entry; parent != nullptr && parent != function; parent = parent->parent.get())
	{
		if ((parent->getTyped<nodes::WhileLoop>() || parent->getTyped<nodes::Loop>()) &&
			!isWithinStatement(checkpoint, parent))
		{
			for (const auto& candidate : moveTargets)
			{
				if (candidate.forcedBranch == parent ||
					(candidate.index < candidate.block->childStatements.size() &&
					candidate.block->childStatements.getUnchecked(candidate.index) == parent))
				{
					best = &candidate;
					break;
				}
			}
		}
	}

	// A move out of a live scope cannot skip its compiler-inserted destructor statements.
	for (auto* block = checkpoint; block != nullptr && block != function; block = block->parent.get())
	{
		if (!block->getTyped<nodes::StatementBlock>() || isWithinStatement(best->block, block))
			continue;

		const Statement* activeChild = checkpoint;
		while (activeChild != block && activeChild->parent.get() != block)
			activeChild = activeChild->parent.get();

		for (auto child : block->childStatements)
		{
			if (child == activeChild)
				break;

			if (auto* definition = child->getTyped<nodes::ComplexTypeDefinition>())
				if (!definition->isReference && definition->type.getComplexType() != nullptr &&
					definition->type.getComplexType()->hasDestructor())
					return {};
		}
	}

	moveFrameId.store(frameId, std::memory_order_relaxed);
	pendingMove.store(best, std::memory_order_release);

	const Statement* resolvedStatement = best->forcedBranch != nullptr ? best->forcedBranch :
		(best->block->childStatements.size() > best->index
			? best->block->childStatements.getUnchecked(best->index).get() : nullptr);

	if (auto* loop = resolvedStatement != nullptr ? resolvedStatement->getTyped<nodes::WhileLoop>() : nullptr)
	{
		if (loop->initialiser != nullptr)
			return loop->locationBuilder->createLocation((int)loop->initialiser->astNode[AstIds::charIndex]);
	}

	return best->location;
}

bool Engine::moveEntersBranch(const Statement* branch) const
{
	auto* target = pendingMove.load(std::memory_order_acquire);
	if (currentFrame == nullptr || moveFrameId.load(std::memory_order_relaxed) != currentFrame->id)
		return false;

	return (target != nullptr && isWithinStatement(target->block, branch)) ||
		(forcedMoveBranch != nullptr && isWithinStatement(forcedMoveBranch, branch));
}

void Engine::finishMovedBranch(const Statement* branch)
{
	if (forcedMoveBranch == branch)
		forcedMoveBranch = nullptr;
}

bool Engine::isInstructionMoveForCurrentFrame()
{
	const auto id = moveFrameId.load(std::memory_order_relaxed);

	for (auto* frame = currentFrame; frame != nullptr; frame = frame->caller)
	{
		if (frame->id == id)
			return frame == currentFrame;
	}

	// A late UI request must not redirect a later invocation.
	pendingMove.store(nullptr, std::memory_order_release);
	return false;
}

bool Engine::redirectInstructionPointer(Statement::BlockExecutor& block, int& index)
{
	auto* target = pendingMove.load(std::memory_order_acquire);
	if (target == nullptr || currentFrame == nullptr ||
		moveFrameId.load(std::memory_order_relaxed) != currentFrame->id)
		return false;

	if (target->block == &block.parent)
	{
		index = target->index;
		forcedMoveBranch = target->forcedBranch;
		skipMovedCheckpoint = index < block.parent.childStatements.size()
			? block.parent.childStatements.getUnchecked(index).get() : &block.parent;
		pendingMove.store(nullptr, std::memory_order_release);
		return true;
	}

	if (!isWithinStatement(target->block, &block.parent))
		return false;

	const Statement* child = target->block;
	while (child->parent.get() != &block.parent)
		child = child->parent.get();

	for (int i = 0; i < block.parent.childStatements.size(); ++i)
	{
		if (block.parent.childStatements.getUnchecked(i) == child)
		{
			index = i;
			return true;
		}
	}

	return false;
}

Engine::FunctionFrame::FunctionFrame(Engine& engine_, const Statement& function_):
	engine(engine_),
	caller(engine.currentFrame),
	function(function_),
	id(engine.nextFrameId++)
{
	engine.currentFrame = this;
}

Engine::FunctionFrame::~FunctionFrame()
{
	engine.onFunctionExit(*this);
	engine.currentFrame = caller;
}

void Engine::setNextBreakpointAction(UriBreakpoint::Owner::NextBreakpointAction action)
{
	Executor::setNextBreakpointAction(action);

	stepTargetFrameId = currentFrame != nullptr ? currentFrame->id : 0;
	stepOutReady = false;

	if (action != UriBreakpoint::Owner::NextBreakpointAction::Resume)
		breakpointCheckFlags.fetch_or(kPendingStepFlag, std::memory_order_relaxed);
	else
		breakpointCheckFlags.fetch_and(~kPendingStepFlag, std::memory_order_relaxed);
}

void Engine::onFunctionExit(const FunctionFrame& frame)
{
	if (moveFrameId.load(std::memory_order_relaxed) == frame.id)
	{
		pendingMove.store(nullptr, std::memory_order_release);
		skipMovedCheckpoint = nullptr;
		forcedMoveBranch = nullptr;
	}

	using Action = UriBreakpoint::Owner::NextBreakpointAction;

	if ((getCurrentBreakpointAction() == Action::StepOver || getCurrentBreakpointAction() == Action::StepOut) &&
		stepTargetFrameId == frame.id)
	{
		if (frame.caller == nullptr)
			setNextBreakpointAction(Action::Resume);
		else
		{
			// A return without another checkpoint transfers the pending step to the caller.
			stepTargetFrameId = frame.caller->id;
			stepOutReady = true;
		}
	}
	else if (getCurrentBreakpointAction() == Action::StepInto && frame.caller == nullptr)
	{
		setNextBreakpointAction(Action::Resume);
	}
}

void Engine::attachBreakpointCallstack(UriError& event) const
{
	auto appendFrame = [&](auto&& append, const FunctionFrame* frame) -> void
	{
		if (frame == nullptr)
			return;

		append(append, frame->caller);

		if (auto* function = frame->function.getTyped<nodes::Function>())
		{
			const UriLocation& frameLocation = frame->lastLocation != nullptr
				? *frame->lastLocation : static_cast<const UriLocation&>(event);
			event.callstack.push_back({ function->fData.id.toString(), frameLocation });
		}
	};

	appendFrame(appendFrame, currentFrame);
}

UriError Engine::dumpAtDebugLocation()
{
	auto info = UriError::info("data dump");
	auto* statement = debugCall;
	if (pausedFrameId.load(std::memory_order_acquire) != 0)
	{
		statement = pausedStatement.load(std::memory_order_relaxed);
		info.fillLocation(statement->locationBuilder->createLocation((int)statement->astNode[AstIds::charIndex]));
	}
	else
		info.fillLocation(debugLocation);
	if (statement != nullptr)
		info.metadata = inspectStatement(*statement, {});
	return info;
}

bool Engine::queueBreakpointUpdate(const Array<UriBreakpoint>& requested)
{
	BreakpointMap next;

	for (const auto& bp : requested)
	{
		if (!bp.enabled || bp.expression != "true" || !bp.breakOnHit)
			continue;

		for (auto* statement : resolveBreakpointTargets(bp))
			next.emplace(statement, bp);
	}

	const bool hasTargets = !next.empty();
	const juce::ScopedLock lock(pendingBreakpointLock);
	pendingBreakpoints.swap(next);
	breakpointUpdatePending.store(true, std::memory_order_release);
	return hasTargets;
}

void Engine::refreshBreakpointsAtFunctionEntry()
{
	if (!hasBreakpointChecks() || !breakpointUpdatePending.load(std::memory_order_acquire))
		return;

	const juce::ScopedTryLock lock(pendingBreakpointLock);
	if (!lock.isLocked() || !breakpointUpdatePending.load(std::memory_order_relaxed))
		return;

	// Leave the retired map for the next publisher to destroy, including on audio entry.
	resolvedBreakpoints.swap(pendingBreakpoints);
	breakpointUpdatePending.store(false, std::memory_order_release);
}

bool Engine::beforeStatement(Statement* statement, const UriLocation& location)
{
	if (currentFrame == nullptr)
		return false;

	currentFrame->lastLocation = &location;

	if (skipMovedCheckpoint == statement)
	{
		skipMovedCheckpoint = nullptr;
		return false;
	}

	auto found = resolvedBreakpoints.find(statement);
	const bool breakpointHit = found != resolvedBreakpoints.end() && found->second.enabled && found->second.breakOnHit;
	using Action = UriBreakpoint::Owner::NextBreakpointAction;
	bool stepping = false;

	switch (getCurrentBreakpointAction())
	{
	case Action::StepInto:
		stepping = true;
		break;
	case Action::StepOver:
		stepping = currentFrame != nullptr && currentFrame->id == stepTargetFrameId;
		break;
	case Action::StepOut:
		stepping = stepOutReady && currentFrame != nullptr && currentFrame->id == stepTargetFrameId;
		break;
	default:
		break;
	}

	if (!breakpointHit && !stepping)
		return false;

	UriError event = UriError::fail(breakpointHit ? "Breakpoint hit" : "Step");
	event.fillLocation(location);
	event.sourceType = UriError::Debug;
	event.errorType = UriError::Breakpoint;
	attachBreakpointCallstack(event);

	pausedFunction.store(&currentFrame->function, std::memory_order_relaxed);
	pausedStatement.store(statement, std::memory_order_relaxed);
	pausedFrameId.store(currentFrame->id, std::memory_order_release);

	try
	{
		getOwner().stopOnBreakpoint(event);
	}
	catch (...)
	{
		pausedFrameId.store(0, std::memory_order_release);
		pendingMove.store(nullptr, std::memory_order_release);
		throw;
	}

	pausedFrameId.store(0, std::memory_order_release);
	refreshBreakpointsAtFunctionEntry();
	return true;
}

Array<jit::NamespacedIdentifier> Engine::getFunctionIds() const
{
	Array<jit::NamespacedIdentifier> ids;

	for (const auto& f : rootFunctions)
	{
		const auto& id = f->getTyped<nodes::Function>()->fData.id;
		if (!SnexCallableObjectBase::FunctionCollection::isCableFunction(id.toString())) ids.add(id);
	}

	return ids;
}

jit::FunctionData Engine::resolveInterpretedFunctionCall(const jit::FunctionData& fd,
	const jit::StructType* receiverType)
{
	// A specialized root template ID has a parent (eg. getArgs::9), but is still a root function.
	for (const auto& f : rootFunctions)
	{
		if (f->getTyped<nodes::Function>()->fData.matchIdArgsAndTemplate(fd))
			return f->getTyped<nodes::Function>()->fData;
	}

	if (!fd.id.isExplicit())
	{
		for (auto c : rootClassDefinitions)
		{
			if (auto f = c->getTyped<nodes::ClassStatement>()->resolveFunctionCall(fd, receiverType))
				return *f;
		}
	}

	return {};
}

jit::FunctionData Engine::resolveLifecycleBody(const String& receiver, const jit::NamespacedIdentifier& id)
{
	jit::FunctionData body;
	body.id = id;
	body.returnType = Types::ID::Void;
	for (auto c : rootClassDefinitions)
		if (auto f = c->getTyped<nodes::ClassStatement>()->resolveFunctionCall(body, nullptr, &receiver))
			return *f;
	return {};
}

jit::FunctionData Engine::getFunction(const jit::NamespacedIdentifier& functionId)
{
	for (const auto& f : rootFunctions)
	{
		if (f->getTyped<nodes::Function>()->fData.id == functionId)
			return f->getTyped<nodes::Function>()->fData;
	}

	return {};
}

void Engine::initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc, CallbackSafety* safety)
{
	FunctionCollectionBase::initialiseScriptnodeFunctions(fc);

	using SID = ScriptnodeCallbacks::ID;
	using FC = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	std::map<Identifier, int> internalProperties;

	for (auto c : *locationTree)
	{
		if (c->category == Identifier("InternalProperty"))
		{
			internalProperties[c->id] = (int)c->data->getProperty("Value");
		}
	}

	ExternalData::forEachType([&](ExternalData::DataType dt)
	{
		auto id = ExternalData::getNumIdentifier(dt);
		
		if (internalProperties.find(id) != internalProperties.end())
			fc.nodeProperties.externalDataSlots[(int)dt] = internalProperties[id];
	});

	auto sid2fc = [](SID id, const String& firstArgs) -> FC
	{
		if (id == SID::ProcessFunction)
		{
			if (firstArgs == "ProcessDataDyn&")
				return FC::processDyn;
			if (firstArgs == "ProcessData<2>&")
				return FC::process2;
			if (firstArgs == "ProcessData<1>&")
				return FC::process1;
		}

		if (id == SID::ProcessFrameFunction)
		{
			if (firstArgs == "dyn<float>&" || firstArgs == "block&")
				return FC::processFrameDyn;
			if (firstArgs == "span<float, 2>&")
				return FC::processFrame2;
			if (firstArgs == "span<float, 1>&")
				return FC::processFrame1;
		}

		switch (id)
		{
		case SID::PrepareFunction:			return FC::prepare;
		case SID::ResetFunction:			return FC::reset;
		case SID::HandleEventFunction:		return FC::handleHiseEvent;
		case SID::HandleModulation:			return FC::handleModulation;
		case SID::SetExternalDataFunction:  return FC::setExternalData;
		}

		return FC::unknown;
	};

	for (auto rf: rootFunctions)
	{
		const auto& f = rf->getTyped<nodes::Function>()->fData;
		auto firstArgs = f.args.isEmpty() ? String() : f.args[0].typeInfo.toString();

		auto name = f.id.id.toString();
		if (fc.isCableFunction(name))
		{
			bool bind = name.startsWith("snexCableBind");
			bool valid = f.args.size() == 1 && f.returnType.getType() == Types::ID::Void &&
			             (bind ? firstArgs == "const CableBinding&" : firstArgs == "double");
			fc.addCableFunction(name, f.object, f.function, valid);
			if (safety && safety->unsafeParameter.isEmpty())
				safety->unsafeParameter = rf->astNode["UnsafeCallPath"].toString();
			continue;
		}
		auto pIndex = ScriptnodeCallbacks::getParameterCallbackIndex(name);

		if (pIndex != -1)
		{
			fc.parameterFunctions.push_back({ pIndex, f.object, f.function });
			if (safety != nullptr && safety->unsafeParameter.isEmpty())
				safety->unsafeParameter = rf->astNode["UnsafeCallPath"].toString();
		}
		else
		{
			auto cb = ScriptnodeCallbacks::getCallbackId(f.id);

			auto c = sid2fc(cb, firstArgs);
			if (cb == SID::ConnectToRuntimeTarget && ScriptnodeCallbacks::isRuntimeTargetCallback(f))
				c = FC::connectToRuntimeTarget;

			if (c != FC::unknown)
			{
				jassert(f.object != nullptr);
				jassert(f.function != nullptr);
				fc.functions[(int)c] = { f.object, f.function };
				if (safety != nullptr)
					safety->paths[(int)c] = rf->astNode["UnsafeCallPath"].toString();
			}
		}
	}

}

Array<jit::Symbol> Engine::getAllVariables() const
{
	return rootScope->getSymbols();
}

VariableStorage Engine::getVariable(const Identifier& id) const
{
	if (auto entry = rootScope->find(id))
	{
		auto type = entry->symbol.typeInfo.getType();
		if (type == Types::ID::Integer || type == Types::ID::Float || type == Types::ID::Double)
			return rootScope->resolveDataPointer(rootScope->id.getChildId(id)).read();

		jassertfalse;
	}

	return {};
}

size_t Engine::getMainObjectSize() const
{
	return rootScope->getDataSize();
}

jit::FunctionCollectionBase::RootStorage Engine::getNativeRootStorage(const Identifier& id) const
{
	const auto symbol = NamespacedIdentifier::fromString(id.toString());
	if (auto* owner = rootScope->getChildScope(symbol.getParent()))
		if (auto* entry = owner->find(symbol.getIdentifier()))
			if (auto data = owner->resolveDataPointer(symbol))
				return { data.getDataPointer(), entry->size, entry->symbol.typeInfo.toStringWithoutAlias() };

	return {};
}

void* Engine::getVariablePtr(const Identifier& id) const
{
	if (auto data = rootScope->resolveDataPointer(rootScope->id.getChildId(id)))
		return data.getDataPointer();

	return nullptr;
}

juce::String Engine::dumpTable()
{
	return juce::String();
}

ValueTree Engine::getDataLayout(int dataIndex) const
{
	auto symbols = getAllVariables();
	if (!isPositiveAndBelow(dataIndex, symbols.size()))
		return {};

	const auto& symbol = symbols.getReference(dataIndex);
	auto data = static_cast<const uint8*>(getVariablePtr(symbol.id.id));
	if (data == nullptr)
		return {};

	ValueTree layout;
	if (symbol.typeInfo.isComplexType())
		layout = symbol.typeInfo.getComplexType()->createDataLayout();
	else
	{
		layout = ValueTree("NativeType");
		layout.setProperty("type", symbol.typeInfo.toStringWithoutAlias(), nullptr);
	}

	layout.setProperty("ObjectId", symbol.id.id.toString(), nullptr);
	fillLayoutValues(layout, data);
	return layout;
}

var Engine::inspectStatement(Statement& statement, const Identifier& name)
{
	// An empty name enumerates the same bindings for Console.dump(). Inner scopes win.
	DynamicObject::Ptr values = new DynamicObject();
	auto wanted = [&](const Identifier& id)
	{
		return (!name.isValid() || name == id) && !values->hasProperty(id);
	};
	auto members = [&](jit::StructType& type, void* instance)
	{
		if (instance == nullptr) return;
		for (int i = 0; i < type.getNumMembers(); ++i)
		{
			auto id = type.getMemberName(i);
			if (!wanted(id)) continue;
			Scope::ResolvedReference member;
			member.type = type.getMemberTypeInfo(id);
			member.immediateLocation = { instance, type.getMemberOffset(id) };
			values->setProperty(id, member.type.readAsVar(member.getDataPointer()));
		}
	};

	auto scope = DefinitionBase::findNextParentScope(statement);
	void* receiver = nullptr;
	while (scope != nullptr)
	{
		jit::StructType* classType = nullptr;
		if (scope->scopeType == Scope::ScopeType::Class)
		{
			for (auto* p = &statement; p != nullptr; p = p->parent.get())
			{
				if (auto* c = p->getTyped<nodes::ClassStatement>())
				{
					if (c->statementScope != scope) continue;
					classType = c->classType;
					members(*classType, receiver);
					break;
				}
			}
			receiver = nullptr;
		}

		// references includes both owned symbols and live reference arguments. Class storage
		// describes the layout only; never use its placeholder bytes for instance members.
		for (const auto& ref : scope->references)
		{
			if (!wanted(ref.id) || (classType && classType->hasMember(ref.id))) continue;
			if (ref.address.first == nullptr) continue;
			auto address = ref.address.readAsPointer().getDataPointer();
			values->setProperty(ref.id, ref.type.readAsVar(address));
		}

		if (scope->scopeType == Scope::ScopeType::Function || scope->scopeType == Scope::ScopeType::InlinedFunction)
		{
			auto self = scope->resolveDataPointer(scope->id.getChildId("this"));
			if (self && self.getLValueCopy().first != nullptr)
			{
				if (scope->scopeType == Scope::ScopeType::Function)
					receiver = *static_cast<void**>(self.getDataPointer());
				else if (self.type.isComplexType())
					if (auto* type = dynamic_cast<jit::StructType*>(self.type.getComplexType().get()))
						members(*type, self.read().getDataPointer());
			}
		}
		scope = scope->parent;
	}
	return name.isValid() ? values->getProperty(name) : var(values.get());
}

var Engine::evaluateOnBreakpoint(const UriLocation::WithExpression& expression)
{
	if (expression.first.isEmpty()) return {};
	const Identifier name(expression.first);
	if (pausedFrameId.load(std::memory_order_acquire) != 0)
		if (auto* paused = pausedStatement.load(std::memory_order_relaxed))
			return inspectStatement(*paused, name);

	for (auto node = locationTree->getInnerTree(expression.second); node != nullptr; node = node->getParent())
		if (auto* st = dynamic_cast<Statement*>(node->data->getProperty("statement").getObject()))
			return inspectStatement(*st, name);
	return {};
}




} // namespace interpreter
} // namespace snex
