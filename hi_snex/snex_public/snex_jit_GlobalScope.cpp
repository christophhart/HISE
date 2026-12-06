#include "snex_jit_GlobalScope.h"
/*  ===========================================================================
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


namespace snex {
namespace jit {
using namespace juce;
USE_ASMJIT_NAMESPACE;

int DebugHandler::Tokeniser::readNextToken(CodeDocument::Iterator& source)
{
	auto c = source.nextChar();

	if (c == '|')
	{
		while (!source.isEOF() && source.peekNextChar() != '{')
			source.skip();

		return BaseCompiler::MessageType::ValueName;
	}
	if (c == '{')
	{
		source.skipToEndOfLine();
		return BaseCompiler::MessageType::ValueDump;
	}
	if (c == 'P')
	{
		source.skipToEndOfLine(); return BaseCompiler::MessageType::PassMessage;
	}
	if (c == 'W')
	{
		source.skipToEndOfLine(); return BaseCompiler::MessageType::Warning;
	}
	if (c == 'O')
	{
		source.skipToEndOfLine(); return BaseCompiler::MessageType::AsmJitMessage;
	}
	if (c == 'E')
	{
		source.skipToEndOfLine(); return BaseCompiler::MessageType::Error;
	}
	if (c == '-')
	{
		c = source.nextChar();

		source.skipToEndOfLine();

		if (c == '-')
			return BaseCompiler::MessageType::VerboseProcessMessage;
		else
			return BaseCompiler::MessageType::ProcessMessage;
	}

	return BaseCompiler::MessageType::ProcessMessage;
}

juce::CodeEditorComponent::ColourScheme DebugHandler::Tokeniser::getDefaultColourScheme()
{
	CodeEditorComponent::ColourScheme scheme;

	scheme.set("Error", Colour(0xFFCC6666));
	scheme.set("Warning", Colour(0xFFFFFF66));
	scheme.set("Pass", Colour(0xFF66AA66));
	scheme.set("Process", Colours::white);
	scheme.set("VerboseProcess", Colours::lightgrey);
	scheme.set("AsmJit", Colours::lightblue);
	scheme.set("ValueDump", Colours::white);
	scheme.set("ValueName", Colours::lightblue);

	return scheme;
}

struct GlobalScope::RuntimeCallableFunctionClass: public jit::JitCallableObject
{
	RuntimeCallableFunctionClass(const NamespacedIdentifier& className) :
		JitCallableObject(className)
	{};

	void registerCallable(const Identifier& id, const Callable& f)
	{
		jassert(!finalised);

		auto i = new Item();
		i->callback = f;
		i->fData.id = getClassName().getChildId(id);
		i->fData.object = reinterpret_cast<uint8*>(i) + offsetof(Item, callback);
		i->fData.returnType = TypeInfo(f.returnType, false, false, true);

		switch (f.returnType)
		{
		case Types::ID::Integer:
			i->addVariadic<int>(f.getArgumentTypes(), f.getNumArguments());
			break;
		case Types::ID::Double:
			i->addVariadic<double>(f.getArgumentTypes(), f.getNumArguments());
			break;
		case Types::ID::Float:
			i->addVariadic<float>(f.getArgumentTypes(), f.getNumArguments());
			break;
		case Types::ID::Block:
			i->addVariadic<void*>(f.getArgumentTypes(), f.getNumArguments());
			break;
		case Types::ID::Void:
			i->addVariadic<void>(f.getArgumentTypes(), f.getNumArguments());
			break;
		}

		items.add(i);
	}

	void registerAllObjectFunctions(GlobalScope* gs) override
	{
		for (const auto& i : items)
		{
			addFunction(new FunctionData(i->fData));
		}
	}

	void addToGlobalScope(GlobalScope& gs)
	{
		if (auto blockType = gs.getBlockType())
		{
			for (auto i : items)
				i->fData.replaceBlockWithDynType(blockType);
		}

		gs.registerObjectFunction(this);
		finalised = true;
	}

private:

	struct Item
	{
		template <typename RT, typename... Ts> void addVariadic(const Types::ID* args, int numArgs)
		{
			if constexpr (sizeof...(Ts) > Callable::NumMaxArguments)
				return;
			else
			{
				if (numArgs == 0)
				{
					fData.function = (void*)Callable::callStatic<RT, Ts...>;
					return;
				}

				auto firstType = args[0];
				jit::Symbol a;
				a.id = NamespacedIdentifier("a" + String(numArgs));
				a.typeInfo = TypeInfo(firstType);
				a.resolved = true;
				fData.args.add(a);

				switch (firstType)
				{
				case Types::ID::Integer:
					addVariadic<RT, Ts..., int>(args + 1, numArgs - 1);
					break;
				case Types::ID::Double:
					addVariadic<RT, Ts..., double>(args + 1, numArgs - 1);
					break;
				case Types::ID::Float:
					addVariadic<RT, Ts..., float>(args + 1, numArgs - 1);
					break;
				case Types::ID::Block:
					addVariadic<RT, Ts..., void*>(args + 1, numArgs - 1);
					break;
				}
			}
		}

		Callable callback;
		FunctionData fData;
	};

	bool finalised = false;
	OwnedArray<Item> items;
};

GlobalScope::GlobalScope() :
	FunctionClass({}),
	BaseScope({}, nullptr),
	runtimeError(Result::ok()),
	polyHandler(false)
{
	blockType = new DynType(TypeInfo(Types::ID::Float));
	blockType->setAlias(NamespacedIdentifier("block"));

	objectClassesWithJitCallableFunctions.add(new ConsoleFunctions(this));
	
	auto l = getDefaultDefinitions();
	
	ExternalPreprocessorDefinition npv(ExternalPreprocessorDefinition::Type::Definition);
	npv.name = "NUM_POLYPHONIC_VOICES";
	npv.value = String(1);
	l.add(npv);

	setPreprocessorDefinitions(l);

	addNoInliner("prepare");
	addNoInliner("setExternalData");

	jassert(scopeType == BaseScope::Global);

}


void GlobalScope::registerObjectFunction(FunctionClass* objectClass)
{
	currentMap.clear();
	objectClassesWithJitCallableFunctions.add(objectClass);

	if (auto jco = dynamic_cast<JitCallableObject*>(objectClass))
		jco->registerToMemoryPool(this);
	else
		jassertfalse;
}

void GlobalScope::deregisterObject(const NamespacedIdentifier& id)
{
	bool somethingDone = false;

	for (int i = 0; i < objectClassesWithJitCallableFunctions.size(); i++)
	{
		if (objectClassesWithJitCallableFunctions[i]->getClassName() == id)
		{
			if (auto jco = dynamic_cast<JitCallableObject*>(objectClassesWithJitCallableFunctions[i].get()))
				jco->detachFromMemoryPool();

			objectClassesWithJitCallableFunctions.remove(i--);
			somethingDone = true;
		}
	}

	if (somethingDone)
	{
		currentMap.clear();
		for (auto l : deleteListeners)
		{
			if (l.get() != nullptr)
				l->objectWasDeleted(id);
		}
	}
}

void GlobalScope::registerFunctionsToNamespaceHandler(NamespaceHandler& handler)
{
	NamespaceHandler::ScopedNamespaceSetter sns(handler, NamespacedIdentifier());

	blockType = handler.registerComplexTypeOrReturnExisting(blockType);

	jassert(dynamic_cast<DynType*>(blockType.get()) != nullptr);

	addFunctionClass(new MathFunctions(false, blockType));

    NamespaceHandler::SymbolDebugInfo di;
    
	for (auto of : objectClassesWithJitCallableFunctions)
	{
		handler.addSymbol(of->getClassName(), TypeInfo(Types::ID::Pointer, true), NamespaceHandler::StaticFunctionClass, di);
	}

	for (auto rc : registeredClasses)
	{
		handler.addSymbol(rc->getClassName(), TypeInfo(Types::ID::Pointer, true), NamespaceHandler::StaticFunctionClass, di);
	}
}

void GlobalScope::registerCodeTransformer(CodeTransformer* ownedTransformer)
{
	transformers.add(ownedTransformer);
}

void GlobalScope::swapCodeTransformers(OwnedArray<CodeTransformer>& other)
{
	transformers.swapWith(other);
}

void GlobalScope::transformCode(Compiler& c, String& p)
{
	for (auto t : transformers)
		t->processCode(c, p);
}

bool GlobalScope::hasFunction(const NamespacedIdentifier& symbol) const
{
	for (auto of : objectClassesWithJitCallableFunctions)
	{
		if (of->hasFunction(symbol))
			return true;
	}

	for (auto rc : registeredClasses)
	{
		if (rc->hasFunction(symbol))
			return true;
	}

	return false;
}

void GlobalScope::addMatchingFunctions(Array<FunctionData>& matches, const NamespacedIdentifier& symbol) const
{
	FunctionClass::addMatchingFunctions(matches, symbol);

	for (auto of : objectClassesWithJitCallableFunctions)
		of->addMatchingFunctions(matches, symbol);
}

void GlobalScope::addObjectDeleteListener(ObjectDeleteListener* l)
{
	deleteListeners.addIfNotAlreadyThere(l);
}

void GlobalScope::removeObjectDeleteListener(ObjectDeleteListener* l)
{
	deleteListeners.removeAllInstancesOf(l);
}

ReferenceCountedArray<FunctionClass> GlobalScope::addRuntimeCallables(const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables)
{
	ReferenceCountedArray<FunctionClass> newClasses;

	if (!runtimeCallables.empty())
	{
		for (const auto& item : runtimeCallables)
		{
			auto id = NamespacedIdentifier(item.classId).getChildId(item.methodName);

			auto found = false;

			for (auto c : newClasses)
			{
				if (c->getClassName() == id.getParent())
				{
					auto typed = dynamic_cast<RuntimeCallableFunctionClass*>(c);
					typed->registerCallable(item.methodName, item.callback);
					found = true;
					break;
				}
			}

			if (!found)
			{
				auto newClass = new RuntimeCallableFunctionClass(id.getParent());
				newClass->registerCallable(item.methodName, item.callback);
				newClasses.add(newClass);
			}
		}

		for (auto c : newClasses)
		{
			auto typed = dynamic_cast<RuntimeCallableFunctionClass*>(c);
			typed->addToGlobalScope(*this);
		}
	}

	return newClasses;
}

snex::jit::FunctionClass::Map GlobalScope::getMap()
{
	if (currentMap.isEmpty())
	{
		currentMap = FunctionClass::getMap();

		for (auto f : objectClassesWithJitCallableFunctions)
			currentMap.addArray(f->getMap());
	}

	return currentMap;
}

void GlobalScope::sendBlinkMessage(int lineNumber)
{
	for (auto dh : debugHandlers)
	{
		if (dh != nullptr)
			dh->blink(lineNumber);
	}
}

void GlobalScope::publishUriLog(const String& message)
{
	if (uriLogger == nullptr)
		return;

	hise::UriError event;
	event.fillLocation(uriBaseLocation);
	event.errorType = hise::UriError::Info;
	event.errorMessage = message.trimEnd();

	if (message.startsWith("Line"))
	{
		auto line = message.fromFirstOccurrenceOf("Line", false, false).getIntValue();

		if (uriLocationBuilder != nullptr)
			event.fillLocation(uriLocationBuilder->createLocationFromLineAndCol(line, 1));
		else
		{
			event.line = line;
			event.col = 1;
		}
	}

	uriLogger->logUriError(hise::UriError::Log, event);
}

void GlobalScope::publishUriRuntimeError(const RuntimeError& error)
{
	jassert(MessageManager::getInstance()->isThisTheMessageThread());

	if (uriLogger == nullptr)
		return;

	hise::UriError event;
	event.fillLocation(uriBaseLocation);
	event.errorType = hise::UriError::Error;
	event.errorMessage = error.toString().fromFirstOccurrenceOf(":", false, false).trim();

	auto line = jmax(1, error.lineNumber);
	auto col = jmax(1, error.colNumber);

	if (uriLocationBuilder != nullptr)
		event.fillLocation(uriLocationBuilder->createLocationFromLineAndCol(line, col));
	else
	{
		event.line = line;
		event.col = col;
	}

	uriLogger->logUriError(hise::UriError::Runtime, event);
}

void GlobalScope::logMessage(const String& message)
{
	if (MessageManager::getInstance()->isThisTheMessageThread())
	{
		for (auto dh : debugHandlers)
		{
			if (dh != nullptr)
				dh->logMessage(BaseCompiler::AsmJitMessage, message);
		}

		publishUriLog(message);
	}
	else
	{
		{
			SimpleReadWriteLock::ScopedReadLock sl(messageLock);
			pendingMessages.add(message);
		}
		
		triggerAsyncUpdate();
	}
}

void GlobalScope::addOptimization(const juce::String& passId)
{
	optimizationPasses.addIfNotAlreadyThere(passId);

	if (passId == OptimizationIds::Inlining)
	{
		removeFunctionClass(NamespacedIdentifier("Math"));
		addFunctionClass(new MathFunctions(true, blockType));
	}
}

void GlobalScope::clearOptimizations()
{
	optimizationPasses.clear();

	removeFunctionClass(NamespacedIdentifier("Math"));

	addFunctionClass(new MathFunctions(false, blockType));
}

bool GlobalScope::checkRuntimeErrorAfterExecution()
{
	if (!currentRuntimeError.wasOk() && isRuntimeErrorCheckEnabled())
	{
		auto m = currentRuntimeError.toString();

		runtimeError = Result::fail(m);

		for (auto& dh : debugHandlers)
		{
			if(dh.get() != nullptr)
				dh->logMessage(BaseCompiler::Error, m);
		}

		if (uriLogger != nullptr)
		{
			if (MessageManager::getInstance()->isThisTheMessageThread())
			{
				publishUriRuntimeError(currentRuntimeError);
			}
			else
			{
				int expected = 0;

				if (pendingRuntimeErrorState.compare_exchange_strong(expected, 1, std::memory_order_acq_rel))
				{
					pendingRuntimeError = currentRuntimeError;
					pendingRuntimeErrorState.store(2, std::memory_order_release);
					triggerAsyncUpdate();
				}
			}
		}

		currentRuntimeError = {};

		return true;
	}

	runtimeError = Result::ok();

	return false;
}

void GlobalScope::setPreprocessorDefinitions(var d, bool clearExisting)
{
	if(clearExisting)
		preprocessorDefinitions.clear();

	if (auto obj = d.getDynamicObject())
	{
		for (auto& o : obj->getProperties())
		{
			ExternalPreprocessorDefinition d(ExternalPreprocessorDefinition::Type::Definition);
			d.name = o.name.toString();
			d.value = o.value.toString();
			
			preprocessorDefinitions.addIfNotAlreadyThere(d);
		}
	}
}

void GlobalScope::setPreprocessorDefinitions(const ExternalPreprocessorDefinition::List& d, bool clearExisting)
{
	if(clearExisting)
		preprocessorDefinitions.clear();

	for (auto& a : d)
		preprocessorDefinitions.addIfNotAlreadyThere(a);

}

ExternalPreprocessorDefinition::List GlobalScope::getDefaultDefinitions()
{
	ExternalPreprocessorDefinition::List defaultMacros;

	{
		ExternalPreprocessorDefinition declareNode(ExternalPreprocessorDefinition::Type::Macro);
		declareNode.name = "DECLARE_NODE(className)";
		declareNode.value = "__internal_property(\"IsNode\", 1); __internal_property(\"NodeId\", className);";
		declareNode.description = "Use this macro inside a class to make it a valid node. The `className` must be the exact same ID as the class and you need to define a `template <int P> void setParameter(double v)` method.  ";

		defaultMacros.add(declareNode);
	}

	{
		ExternalPreprocessorDefinition son(ExternalPreprocessorDefinition::Type::Macro);
		son.name = "SNEX_NODE(className)";
		son.value = "__internal_property(\"NodeId\", className);";
		defaultMacros.add(son);
	}

	{
		

		ExternalPreprocessorDefinition son(ExternalPreprocessorDefinition::Type::Macro);
		son.name = "SNEX_INIT_FILTER(externalData, index)";
		son.value = "// nothing to do";
		defaultMacros.add(son);
	}

	{
		ExternalPreprocessorDefinition dpe(ExternalPreprocessorDefinition::Type::Macro);
		dpe.name = "DECLARE_PARAMETER_EXPRESSION(name, expression)";
		dpe.value = "struct name { static double op(double input) { return expression; }};";
		
		defaultMacros.add(dpe);
	}

	{
		// #define SNEX_METADATA_ID(dsp1_t);
		ExternalPreprocessorDefinition declareId(ExternalPreprocessorDefinition::Type::Macro);
		declareId.name = "SNEX_METADATA_ID(className)";
		declareId.value = "__internal_property(\"NodeId\", className);";
		
		defaultMacros.add(declareId);
	}

	{
		// #define SNEX_METADATA_NUM_CHANNELS(numChannels);
		ExternalPreprocessorDefinition nc(ExternalPreprocessorDefinition::Type::Macro);
		nc.name = "SNEX_METADATA_NUM_CHANNELS(numChannels)";
		nc.value = "static const int NumChannels = numChannels;";

		defaultMacros.add(nc);
	}
	
	
	{
		// #define SNEX_METADATA_ENCODED_PARAMETERS(NumElements) static const span<unsigned int, NumElements> encodedParameters =
		ExternalPreprocessorDefinition pd(ExternalPreprocessorDefinition::Type::Macro);
		pd.name = "SNEX_METADATA_ENCODED_PARAMETERS(NumElements)";
		pd.value = "const span<int, NumElements> encodedParameters ="; 
		defaultMacros.add(pd);
	}
	
	{
		// #define MIN_MAX(minValue, maxValue) static const double min = minValue; static const double max = maxValue;
		ExternalPreprocessorDefinition mm(ExternalPreprocessorDefinition::Type::Macro);
		mm.name = "MIN_MAX(minValue, maxValue";
		mm.value = "static const double min = minValue; static const double max = maxValue;";
		mm.description = "used by DECLARE_PARAMETER_RANGE";

		defaultMacros.add(mm);
	}
	{
		// #define RANGE_FUNCTION(id) static double id(double input) { return ranges::id(min, max, input); }

		ExternalPreprocessorDefinition rf(ExternalPreprocessorDefinition::Type::Macro);
		rf.name = "RANGE_FUNCTION(id)";
		rf.value = "static double id(double input) { return ranges::id(min, max, input); }";

		defaultMacros.add(rf);
	}

	{
		// #define RANGE_FUNCTION_3(id) static double id(double input) { return ranges::id(min, max, skew, input); }

		ExternalPreprocessorDefinition rfs(ExternalPreprocessorDefinition::Type::Macro);
		rfs.name = "RANGE_FUNCTION_3(id, functionId, thirdParameter)";
		rfs.value = "static double id(double input) { return ranges::functionId(min, max, thirdParameter, input); }";

		defaultMacros.add(rfs);
	}

	{
		// #define DECLARE_PARAMETER_RANGE(name, minValue, maxValue) 
		// struct name { MIN_MAX(minValue, maxValue) RANGE_FUNCTION(to0To1); RANGE_FUNCTION(from0To1) };
		ExternalPreprocessorDefinition dpr(ExternalPreprocessorDefinition::Type::Macro);
		dpr.name = "DECLARE_PARAMETER_RANGE(name, minValue, maxValue)";
		dpr.value = "struct name { MIN_MAX(minValue, maxValue) RANGE_FUNCTION(to0To1); RANGE_FUNCTION(from0To1) };";
		
		defaultMacros.add(dpr);
	}

	{
		/* #define DECLARE_PARAMETER_RANGE_SKEW(name, min, max, skew) struct name {\
		static constexpr double to0To1(double input) {  return RANGE_BASE::to0To1Skew(min, max, skew, input); }\
		static constexpr double from0To1(double input){ return RANGE_BASE::from0To1Skew(min, max, skew, input);} */
	
		ExternalPreprocessorDefinition dprs(ExternalPreprocessorDefinition::Type::Macro);
		dprs.name = "DECLARE_PARAMETER_RANGE_SKEW(name, minValue, maxValue, skewValue)";
		dprs.value = "struct name { MIN_MAX(minValue, maxValue) static const double skew = skewValue; RANGE_FUNCTION_3(to0To1, to0To1Skew, skew); RANGE_FUNCTION_3(from0To1, from0To1Skew, skew) };";

		defaultMacros.add(dprs);
	}

	{
		// #define DECLARE_PARAMETER_RANGE_STEP(name, min, max, step) struct name

		ExternalPreprocessorDefinition dprs(ExternalPreprocessorDefinition::Type::Macro);
		dprs.name = "DECLARE_PARAMETER_RANGE_STEP(name, minValue, maxValue, stepValue)";
		dprs.value = "struct name { MIN_MAX(minValue, maxValue) static const double step = stepValue; RANGE_FUNCTION_3(to0To1, to0To1Step, step); RANGE_FUNCTION_3(from0To1, from0To1Step, step) };";

		defaultMacros.add(dprs);
	}

	return defaultMacros;
}

void GlobalScope::clearDebugMessages()
{
	if (MessageManager::getInstance()->isThisTheMessageThread())
	{
		for (auto dh : debugHandlers)
		{
			if (dh != nullptr)
				dh->clearLogger();
		}

		if (uriLogger != nullptr)
			uriLogger->clearUriErrors(hise::UriError::Log);
	}
	else
	{
		{
			hise::SimpleReadWriteLock::ScopedWriteLock sl(messageLock);
			pendingMessages.clearQuick();
		}

		clearNext = true;
		triggerAsyncUpdate();
	}
}

void GlobalScope::handleAsyncUpdate()
{
	int expected = 2;

	if (pendingRuntimeErrorState.compare_exchange_strong(expected, 3, std::memory_order_acq_rel))
	{
		auto error = pendingRuntimeError;
		pendingRuntimeErrorState.store(0, std::memory_order_release);
		publishUriRuntimeError(error);
	}

	if (clearNext)
	{
		for (auto dh : debugHandlers)
		{
			if (dh != nullptr)
				dh->clearLogger();
		}

		if (uriLogger != nullptr)
			uriLogger->clearUriErrors(hise::UriError::Log);

		clearNext = false;
		return;
	}

	Array<String> thisTime;

	{
		hise::SimpleReadWriteLock::ScopedWriteLock sl(messageLock);
		std::swap(pendingMessages, thisTime);
	}

	for (const auto& t : thisTime)
	{
		for (auto dh : debugHandlers)
		{
			if (dh != nullptr)
				dh->logMessage(BaseCompiler::AsmJitMessage, t);
		}

		publishUriLog(t);
	}
}

TypeParserBase::TypeParserBase(const String& s, bool includeTemp, const ReferenceCountedArray<ComplexType>& list):
	includeTemplate(includeTemp),
	typeRegistry(list)
{
	code = s;
	parse();
}

TypeInfo TypeParserBase::getTypeInfo() const
{
	if (t == Types::ID::Pointer && !typeRegistry.isEmpty())
	{
		auto nid = getComplexTypeId();

		for (auto ct : typeRegistry)
		{
			if (ct->matchesId(nid))
				return TypeInfo(ct).withModifiers(isConst, isRef, isStatic);
		}
	}

	return TypeInfo(t, isConst, isRef, isStatic);
}

String TypeParserBase::getTrailingString() const
{
	return code;
}

NamespacedIdentifier TypeParserBase::parseNamespacedIdentifier()
{
	return NamespacedIdentifier::fromString(parseIdentifier());
}

NamespacedIdentifier TypeParserBase::getComplexTypeId() const
{
	jassert(t == Types::ID::Pointer);
	return NamespacedIdentifier::fromString(typeId);
}

FunctionData TypeParserBase::parseFunctionData()
{
	FunctionData f;

	f.returnType = getTypeInfo();
	f.id = parseNamespacedIdentifier();

	auto templateArgs = skipTemplate();

	if (templateArgs.isNotEmpty())
	{
		auto tId = templateArgs.removeCharacters(" <>,");

		f.id = f.id.getChildId(tId);
	}

	auto rest = getTrailingString().trim().removeCharacters("()");

	while (rest.isNotEmpty())
	{
		TypeParserBase a(rest, true, typeRegistry);

		jit::Symbol arg;
		arg.typeInfo = a.getTypeInfo();
		f.mirComplexArgumentTypes.add(arg.typeInfo.getType() == Types::ID::Pointer &&
			a.getComplexTypeId() != NamespacedIdentifier("void*") ? a.getComplexTypeId().toString() : String());
		arg.id = f.id.getChildId(a.parseNamespacedIdentifier().getIdentifier());

		rest = a.getTrailingString().fromFirstOccurrenceOf(",", false, false);

		f.args.add(arg);
	}

	return f;
}

void TypeParserBase::skipWhiteSpace()
{
	auto start = code.begin();
	auto end = code.end();

	while (start != end)
	{
		if (CharacterFunctions::isWhitespace(*start))
			start++;
		else
			break;
	}

	if (start != code.begin())
		code = String(start, end);
}

String TypeParserBase::parseIdentifier()
{
	skipWhiteSpace();

	auto start = code.begin();
	auto end = code.end();
	auto ptr = start;

	while (ptr != end)
	{
		auto c = *ptr;

		if (CharacterFunctions::isLetterOrDigit(c) ||
			c == ':' || c == '_' || c == '-' || c == '*' || c == '~' || c == '=' || c == '+' || c == '[' || c == ']')
			ptr++;
		else
			break;
	}

	auto id = String(start, ptr);

	code = String(ptr, end);

	return id;
}

bool TypeParserBase::matchIf(const char* token)
{
	skipWhiteSpace();

	if (code.startsWith(token))
	{
		auto s = code.begin();
		auto e = code.end();

		int offset = String(token).length();

		code = String(s + offset, e);
		return true;
	}

	return false;
}

String TypeParserBase::skipTemplate()
{
	skipWhiteSpace();

	if (code.startsWithChar('<'))
	{
		int numOpenTemplateBrackets = 0;

		auto start = code.begin();
		auto end = code.end();
		auto ptr = start;

		while (ptr != end)
		{
			auto c = *ptr;

			if (c == '<')
				numOpenTemplateBrackets++;
			if (c == '>')
				numOpenTemplateBrackets--;

			ptr++;

			if (numOpenTemplateBrackets == 0)
				break;
		}

		auto tp = String(start, ptr);
		code = String(ptr, end);

		jassert(numOpenTemplateBrackets == 0);
		return tp;
	}

	return {};
}

void TypeParserBase::parse()
{
	isStatic = matchIf(JitTokens::static_);
	isConst = matchIf(JitTokens::const_);

	typeId = parseIdentifier();

	if (typeId == "double")     t = Types::ID::Double;
	else if (typeId == "float") t = Types::ID::Float;
	else if (typeId == "int")   t = Types::ID::Integer;
	else if (typeId == "void*") t = Types::ID::Pointer;
	else if (typeId == "void")  t = Types::ID::Void;
	else						t = Types::ID::Pointer;

	if (includeTemplate)
		typeId << skipTemplate();
	else
		skipTemplate();

	while (matchIf(JitTokens::double_colon))
	{
		typeId << JitTokens::double_colon;
		typeId << parseIdentifier();

		if (includeTemplate)
			typeId << skipTemplate();
		else
			skipTemplate();
	}

	isRef = matchIf("&");

	skipWhiteSpace();
}

}
}
