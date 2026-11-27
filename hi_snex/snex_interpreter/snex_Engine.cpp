#include "snex_Engine.h"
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

Engine::Engine(jit::GlobalScope& scope, const Statement::Ptr rootTree_, UriLocationTree::Ptr locationTree_):
  Executor(scope.getBreakpointOwner()),
  rootTree(rootTree_),
	locationTree(locationTree_),
	rootScope(new Scope(Scope::ScopeType::Root, nullptr, this, {})),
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

	auto rootResult = rootScope->finalise();
	jassert(rootResult.wasOk());

	// PASS 2: resolve data pointers
	rootTree->resolveDataPointersRecursive(rootScope.get());

	// PASS 3: initialise root members
	for (auto i : rootVariableDefinitions)
		i->perform(rootScope.get(), nullptr);
}

Engine::~Engine()
{
}

const Statement* Engine::resolveBreakpoint(const UriBreakpoint& bp) const
{
	if (locationTree == nullptr || bp.charIndex < 0 ||
		!locationTree->sameUriAndProcessorId(bp))
		return nullptr;

	auto node = locationTree->getInnerTree(bp);

	while (node != nullptr && node->category != Identifier("Function"))
		node = node->getParent();

	if (node == nullptr || !node->containsLocation(bp))
		return nullptr;

	auto* function = dynamic_cast<Statement*>(node->data->getProperty("statement").getObject());

	if (function == nullptr)
		return nullptr;

	const Statement* best = nullptr;
	int bestDistance = std::numeric_limits<int>::max();

	std::function<void(Statement*)> visit = [&](Statement* statement)
	{
		if (statement->getTyped<nodes::InlinedFunction>())
			return;

		if (statement->getTyped<StatementWithBlockExecutor>() != nullptr)
		{
			for (auto child : statement->childStatements)
			{
				auto location = statement->locationBuilder->createLocation((int)child->astNode[AstIds::charIndex]);

				if (node->containsLocation(location) && location.charIndex >= bp.charIndex &&
					location.charIndex - bp.charIndex < bestDistance)
				{
					best = child;
					bestDistance = location.charIndex - bp.charIndex;
				}
			}
		}

		for (auto child : statement->childStatements)
			visit(child);
	};

	visit(function);
	return best;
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
	nextBreakpointAction = action;
	stepTargetFrameId = currentFrame != nullptr ? currentFrame->id : 0;
	stepOutReady = false;

	if (action != UriBreakpoint::Owner::NextBreakpointAction::Resume)
		breakpointCheckFlags.fetch_or(kPendingStepFlag, std::memory_order_relaxed);
	else
		breakpointCheckFlags.fetch_and(~kPendingStepFlag, std::memory_order_relaxed);
}

void Engine::onFunctionExit(const FunctionFrame& frame)
{
	using Action = UriBreakpoint::Owner::NextBreakpointAction;

	if ((nextBreakpointAction == Action::StepOver || nextBreakpointAction == Action::StepOut) &&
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
	else if (nextBreakpointAction == Action::StepInto && frame.caller == nullptr)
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

void Engine::queueBreakpointUpdate(const Array<UriBreakpoint>& requested)
{
	const juce::ScopedLock lock(pendingBreakpointLock);
	pendingBreakpoints = requested;
	breakpointUpdatePending.store(true, std::memory_order_release);
}

void Engine::setResolvedBreakpoints(const Array<UriBreakpoint>& requested)
{
	resolvedBreakpoints.clear();

	for (const auto& bp : requested)
	{
		if (bp.expression != "true" || !bp.breakOnHit)
			continue;

		if (auto* statement = resolveBreakpoint(bp))
			resolvedBreakpoints.emplace(statement, bp);
	}
}

void Engine::refreshBreakpointsAtFunctionEntry()
{
	if (!hasBreakpointChecks() || !breakpointUpdatePending.load(std::memory_order_acquire) ||
		juce::AudioThreadGuard::isAudioThread())
		return;

	Array<UriBreakpoint> requested;
	{
		const juce::ScopedLock lock(pendingBreakpointLock);
		if (!breakpointUpdatePending.load(std::memory_order_relaxed))
			return;

		requested.swapWith(pendingBreakpoints);
		breakpointUpdatePending.store(false, std::memory_order_release);
	}

	setResolvedBreakpoints(requested);
}

void Engine::beforeStatement(Statement* statement, const UriLocation& location)
{
	if (currentFrame != nullptr)
		currentFrame->lastLocation = &location;

	auto found = resolvedBreakpoints.find(statement);
	const bool breakpointHit = found != resolvedBreakpoints.end() && found->second.enabled && found->second.breakOnHit;
	using Action = UriBreakpoint::Owner::NextBreakpointAction;
	bool stepping = false;

	switch (nextBreakpointAction)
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
		return;

	UriError event = UriError::fail(breakpointHit ? "Breakpoint hit" : "Step");
	event.fillLocation(location);
	event.sourceType = UriError::Debug;
	event.errorType = UriError::Breakpoint;
	attachBreakpointCallstack(event);

	getOwner().stopOnBreakpoint(event);
	refreshBreakpointsAtFunctionEntry();
}

Array<jit::NamespacedIdentifier> Engine::getFunctionIds() const
{
	Array<jit::NamespacedIdentifier> ids;

	for (const auto& f : rootFunctions)
	{
		ids.add(f->getTyped<nodes::Function>()->fData.id);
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

jit::FunctionData Engine::getFunction(const jit::NamespacedIdentifier& functionId)
{
	for (const auto& f : rootFunctions)
	{
		if (f->getTyped<nodes::Function>()->fData.id == functionId)
			return f->getTyped<nodes::Function>()->fData;
	}

	return {};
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

var Engine::evaluateOnBreakpoint(const UriLocation::WithExpression& expression)
{ 
	if (auto innerTree = locationTree->getInnerTree(expression.second))
	{
		while (innerTree != nullptr)
		{
			if (auto st = dynamic_cast<Statement*>(innerTree->data->getProperty("statement").getObject()))
			{
				auto scope = DefinitionBase::findNextParentScope(*st);
				auto id = expression.first;

				while (scope != nullptr)
				{
					auto scopedId = scope->id.getChildId(id);

					if (auto rr = scope->resolveDataPointer(scopedId))
					{
						return rr.type.readAsVar(rr.getDataPointer());
					}

					scope = scope->parent;
				}
			}

			innerTree = innerTree->getParent();
		}
	}

	return var(); 
}




} // namespace interpreter
} // namespace snex
