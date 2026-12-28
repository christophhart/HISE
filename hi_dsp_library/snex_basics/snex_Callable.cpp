#include "snex_Callable.h"
/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licenses for using HISE in an closed source project are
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

using namespace Types;

Callable::Signature Callable::Signature::withReturnType(Types::ID t) const
{
	auto copy = *this;
	copy.returnType = t;
	return copy;
}

Callable::Signature Callable::Signature::withArgument(Types::ID t) const
{
	auto copy = *this;

	if (isPositiveAndBelow(getNumArgs(), NumMaxArguments))
		copy.args[getNumArgs()] = t;

	return copy;
}

int Callable::Signature::getNumArgs() const
{
	for (int i = 0; i < args.size(); i++)
	{
		if (args[i] == Types::ID::Dynamic)
			return i;
	}

	return NumMaxArguments;
}

Callable::Signature Callable::parseSignature(const String& s)
{
	auto rt = s.upToFirstOccurrenceOf("(", false, false);
	Signature sig;
	sig = sig.withReturnType(Types::Helpers::getTypeFromTypeName(rt.trim()));

	if (!sig)
	{
		return {};
	}

	auto argString = s.fromFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf(")", false, false).trim();
	auto args = StringArray::fromTokens(argString, ",", "");

	auto idx = 0;

	for (auto a : args)
	{
		if (idx >= NumMaxArguments)
			return {};

		auto at = Types::Helpers::getTypeFromTypeName(a.trim());


		if (at == Types::ID::Dynamic)
			return {};

		sig = sig.withArgument(at);

		idx++;
	}

	return sig;
}

void Callable::fillSignature(const Signature& s)
{
	returnType = s.returnType;

	for (int i = 0; i < s.getNumArgs(); i++)
		addArgs(s.args[i]);
}

var Callable::call(const var::NativeFunctionArgs& args) const
{
	return callback(args);
}

bool Callable::addArgs(ID t)
{
	if (isPositiveAndBelow(numArgs, NumMaxArguments))
	{
		if (t == ID::Block)
			args[numArgs] = var(new VariantBuffer(0));
		else
			args[numArgs] = var();

		argumentTypes[numArgs] = t;
		numArgs++;
		return true;
	}

	return false;
}

const ID* Callable::getArgumentTypes() const { return argumentTypes.data(); }

int Callable::getNumArguments() const { return numArgs; }

bool Callable::isValidCallableTree(const UriLocationTree& tree)
{
	if (tree.category == Identifier("function"))
	{
		auto validType = [](const DynamicObject::Ptr data, bool isReturnType)
		{
			auto type = data->getProperty("typeInfo").toString();
			auto t = type == "dyn<float>" ? Types::ID::Block : Types::Helpers::getTypeFromTypeName(type);

			if (t == Types::ID::Dynamic || t == Types::ID::Pointer)
				return false;

			// Block arguments borrow a VariantBuffer for the duration of the call.
			// Returning a block requires an independent ownership contract.
			if (t == Types::ID::Event || (isReturnType && t == Types::ID::Block))
				return false;

			auto isConst = (bool)data->getProperty("isConst");
			auto isRef = (bool)data->getProperty("isRef");

			if (isRef)
				return false;

			return true;
		};

		if (!validType(tree.data, true))
			return false;
		
		auto numParameters = 0;

		for (auto p : tree)
		{
			if (p->category == Identifier("parameter"))
			{
				numParameters++;

				if (numParameters > NumMaxArguments)
					return false;

				if (!validType(p->data, false))
					return false;
			}
		}

		return true;
	}

	return false;
}

Callable::Signature Callable::toSignature() const
{
	Signature s;
	s.returnType = returnType;

	for (int i = 0; i < getNumArguments(); i++)
	{
		s = s.withArgument(argumentTypes[i]);
	}

	return s;
}

String Callable::Signature::getFunctionSignature(const Identifier& idToUse) const
{
	String s;
	s << Types::Helpers::getTypeName(returnType);

	if(idToUse.isValid())
		s << " " << idToUse.toString();

	s << "(";

	for (int i = 0; i < getNumArgs(); i++)
		s << Types::Helpers::getTypeName(args[i]) << ", ";

	s = s.upToLastOccurrenceOf(", ", false, false);
	s << ")";
	return s;
}

void Callable::setArgument(int index, VariableStorage value)
{
	if (argumentTypes[index] == Types::ID::Block)
	{
		auto b = args[index].getBuffer();
		auto source = static_cast<block*>(value.getDataPointer());

		if (source != nullptr && source->size() > 0)
			b->referToData(source->begin(), source->size());
		else
			b->invalidateReference();
	}
	else
		args[index] = value.toVar();
}

bool Callable::setBlockReturn(const var& value)
{
	if (auto buffer = value.getBuffer())
	{
		if (buffer->size > 0)
			returnBlock.referToRawData(buffer->begin(), buffer->size);
		else
			returnBlock.referToNothing();

		return true;
	}

	returnBlock.referToNothing();
	jassertfalse;
	return false;
}

String SnexCallableObjectBase::CreateData::getCodeFromFileUri() const
{
	jassert(File::isAbsolutePath(getUri()));

	auto sourceFile = File(getUri());

	if (sourceFile.getFileExtension() == ".snob")
		sourceFile = sourceFile.withFileExtension(".snex");

	jassert(sourceFile.existsAsFile());

	return sourceFile.loadFileAsString();
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withUri(const String& uri) const
{
	auto copy = *this;
	copy.url.second.uri = uri;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withInstanceId(const String& instanceId) const
{
	auto copy = *this;
	copy.url.first = instanceId;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withContext(Context c) const
{
	auto copy = *this;
	copy.context = c;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withPolyHandler(PolyHandler* p) const
{
	auto copy = *this;
	copy.polyHandler = p;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withParameters(std::vector<scriptnode::parameter::pod>& parameters) const
{
	auto copy = *this;
	copy.parameters.clear();
	copy.parameters = parameters;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withParameter(const scriptnode::parameter::pod& parameter) const
{
	auto copy = *this;
	auto pCopy = parameter;
	pCopy.index = copy.parameters.size();
	pCopy.ok = true;
	copy.parameters.push_back(std::move(pCopy));
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withParameters(const StringArray& parameterIds) const
{
	auto copy = *this;
	copy.parameters.clear();

	for (const auto& id : parameterIds)
	{
		scriptnode::parameter::pod data;
		data.setId(id);
		data.index = copy.parameters.size();
		data.ok = true;
		data.setRange({ 0.0, 1.0 });
		copy.parameters.push_back(std::move(data));
	}
	
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withParameters(int numAnonymousParameters) const
{
	auto copy = *this;
	copy.parameters.clear();

	for (int i = 0; i < numAnonymousParameters; i++)
	{
		scriptnode::parameter::pod data;
		data.setId(String("param") + String(i));
		data.setRange({ 0.0, 1.0 });
		data.index = copy.parameters.size();
		data.ok = true;
		copy.parameters.push_back(std::move(data));
	}

	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withNumChannels(int numChannels) const
{
	auto copy = *this;
	copy.numChannels = numChannels;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withOptimizations(const StringArray& optimizations) const
{
	auto copy = *this;
	copy.optimizations = optimizations;
	return copy;
}

SnexCallableObjectBase::Ptr SnexCallableObjectBase::Factory::create(const CreateData& cd)
{
	for (const auto& item : items)
	{
		if (auto n = item(cd))
		{
			if (createdObjects.addIfNotAlreadyThere(n.get()))
			{
				n->setBackend(getFactoryId());
				n->registerCallbacks();
			}
				
			return n;
		}
	}

	return nullptr;
}

void SnexCallableObjectBase::Factory::rebuild()
{
	items.clear();
	registerTypes();
}

var SnexCallableObjectBase::call(const Identifier& id, const var::NativeFunctionArgs& a) const
{
	for (const auto& p : functionMap)
	{
		if (p.first == id)
			return p.second.call(a);
	}
	
	return var();
}

bool SnexCallableObjectBase::addRuntimeCallable(const RuntimeCallable& newCallable)
{
	for (auto& f : runtimeCallables)
	{
		if (f == newCallable)
		{
			f = newCallable;
			return false;
		}
	}

	runtimeCallables.push_back(newCallable);
	return true;
}

void SnexCallableObjectBase::clearRuntimeCallables()
{
	runtimeCallables.clear();
}

void SnexCallableObjectBase::setExternalDataHolder(ExternalDataHolder* holder)
{
	jassert(holder != this);
	externalDataSource = holder != this ? holder : nullptr;
}

int SnexCallableObjectBase::getNumDataObjects(ExternalData::DataType type) const
{
	if (auto holder = externalDataSource.get())
		return holder->getNumDataObjects(type);

	return 0;
}

Table* SnexCallableObjectBase::getTable(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getTable(index);

	return nullptr;
}

SliderPackData* SnexCallableObjectBase::getSliderPack(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getSliderPack(index);

	return nullptr;
}

MultiChannelAudioBuffer* SnexCallableObjectBase::getAudioFile(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getAudioFile(index);

	return nullptr;
}

FilterDataObject* SnexCallableObjectBase::getFilterData(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getFilterData(index);

	return nullptr;
}

SimpleRingBuffer* SnexCallableObjectBase::getDisplayBuffer(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getDisplayBuffer(index);

	return nullptr;
}

bool SnexCallableObjectBase::removeDataObject(ExternalData::DataType type, int index)
{
	if (auto holder = externalDataSource.get())
		return holder->removeDataObject(type, index);

	return false;
}

void SnexCallableObjectBase::linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex)
{
	if (auto holder = externalDataSource.get())
		holder->linkTo(type, src, srcIndex, dstIndex);
}

void SnexCallableObjectBase::bumpCompileCounter()
{
	compileCounter++;
}

bool SnexCallableObjectBase::forEachFunction(const std::function<bool(const std::pair<Identifier, Callable>&)>& f) const
{
	for (const auto& fm : functionMap)
	{
		if (f(fm))
			return true;
	}

	return false;
}

bool SnexCallableObjectBase::forEachRuntimeCallable(const std::function<bool(const RuntimeCallable&)>& f) const
{
	for (const auto& r : runtimeCallables)
	{
		if (f(r))
			return true;
	}

	return false;
}

bool SnexCallableObjectBase::forEachScriptnodeFunction(const std::function<bool(const std::pair<FunctionCollection::CallbackSlot, void*>)>& f) const
{
	for (int i = 1; i < (int)FunctionCollection::CallbackSlot::numCallbacks; i++)
	{
		auto func = this->scriptnodeFunctions.functions[i].second;

		if (f({ (FunctionCollection::CallbackSlot)i, func }))
			return true;
	}

	return false;
}

void SnexCallableObjectBase::setBackend(const Identifier& id)
{
	if (backend.isNull())
		backend = id;
}

SnexCallableObjectBase::CallWrapper::~CallWrapper()
{
	if (obj != nullptr)
		--obj->usedCounter;
}

void SnexCallableObjectBase::CallWrapper::setObject(SnexCallableObjectBase::Ptr b)
{
	if (obj == b)
		return;

	if (obj != nullptr)
		--obj->usedCounter;

	obj = b;
	lastCompileCounter.clear();

	if (obj != nullptr)
	{
		++obj->usedCounter;

		for (int i = 0; i < obj->functionMap.size(); i++)
			lastCompileCounter.add(0);
	}
}

Array<Identifier> SnexCallableObjectBase::CallWrapper::getFunctionIds() const
{
	Array<Identifier> args;

	for (const auto& p : obj->functionMap)
		args.add(p.first);

	return args;
}

bool SnexCallableObjectBase::CallWrapper::checkIfStale(FunctionCollection::CallbackSlot cb)
{
	auto v = scriptnodeCompileCounter[(int)cb];

	if (v == -1)
		return false;

	return obj->compileCounter != v;
}

bool SnexCallableObjectBase::CallWrapper::checkIfStale(int index) const
{
	if (lastCompileCounter.size() != obj->functionMap.size())
		return true;

	if (isPositiveAndBelow(index, lastCompileCounter.size()))
	{
		return obj->compileCounter != lastCompileCounter[index];
	}

	return true;
}

SnexCallableObjectBase::FunctionCollection::ChannelMask SnexCallableObjectBase::CallWrapper::getChannelConfigMask() const
{
	return obj->scriptnodeFunctions.getChannelConfig();
}

auto SnexCallableObjectBase::CallWrapper::getBlockChannels() const -> FunctionCollection::ChannelMask
{
	return obj->scriptnodeFunctions.getProcessingChannels().block;
}

auto SnexCallableObjectBase::CallWrapper::getFrameChannels() const -> FunctionCollection::ChannelMask
{
	return obj->scriptnodeFunctions.getProcessingChannels().frame;
}

std::pair<void*, void*> SnexCallableObjectBase::CallWrapper::getScriptnodeCallback(FunctionCollection::CallbackSlot cb) const
{
	return obj->scriptnodeFunctions.functions[(int)cb];
}

const SnexCallableObjectBase::FunctionCollection::ParameterCall* SnexCallableObjectBase::CallWrapper::getScriptnodeParameterCallback(int parameterIndex) const
{
	const auto& parameters = obj->scriptnodeFunctions.parameterFunctions;
	
	for (const auto& p : parameters)
	{
		if (p.parameterIndex == parameterIndex)
			return &p;
	}

	return nullptr;
}

bool SnexCallableObjectBase::CallWrapper::getIndexAndNumArgsForSnexFunction(const Identifier& id, int& index, int& numArgs) const
{
	jassert(index == -1);
	int idx = 0;

	for (auto f : obj->functionMap)
	{
		if (f.first == id)
		{
			index = idx;
			numArgs = f.second.getNumArguments();
			if (lastCompileCounter.size() != obj->functionMap.size())
			{
				lastCompileCounter.clear();
				for (int i = 0; i < obj->functionMap.size(); i++)
					lastCompileCounter.add(0);
			}

			lastCompileCounter.set(index, obj->compileCounter);
			return true;
		}

		idx++;
	}

	return false;
}

var SnexCallableObjectBase::CallWrapper::call(int index, const var::NativeFunctionArgs& args)
{
	// if this hits, you need to invalidate the index and rebuild it
	jassert(lastCompileCounter[index] == obj->compileCounter);

	UriBreakpoint::ScopedChildBreakpointHandler scbh(nullptr, dynamic_cast<UriBreakpoint::Owner*>(obj.get()));
	return obj->functionMap[index].second.call(args);
}



void SnexCallableObjectBase::CallWrapper::createParameters(scriptnode::ParameterDataList& data)
{
	if (obj == nullptr)
		return;

	using PC = FunctionCollection::ParameterCall;

	int numParameters = obj->cd.parameters.size();

	for (int i = 0; i < numParameters; i++)
	{
		scriptnode::parameter::data d;
		d.info = obj->cd.parameters[i];

		if (auto ptr = getScriptnodeParameterCallback(i))
		{
			if (ptr->obj != nullptr)
				d.callback.referTo(const_cast<PC*>(ptr), PC::callWrapped);
			else
				d.callback.referTo(ptr->f, PC::callRawPtr);
		}
		else
		{
			d.callback.referTo(obj.get(), PC::unresolved);
		}

		data.add(std::move(d));
	}
}

SnexCallableObjectBase::FunctionCollection::FunctionCollection()
{
	memset(functions.data(), 0, sizeof(std::pair<void*, void*>) * (int)CallbackSlot::numCallbacks);
}

String SnexCallableObjectBase::FunctionCollection::getCallbackSignatureList(const std::vector<CallbackSlot>& list)
{
	auto cb2string = [](CallbackSlot c) -> String
	{
		switch (c)
		{
			case CallbackSlot::prepare: return "void prepare(PrepareSpecs*)";
			case CallbackSlot::reset: return "void reset()";
			case CallbackSlot::handleHiseEvent: return "void handleHiseEvent(HiseEvent*)";
			case CallbackSlot::process1: return "void process(ProcessData<1>&)";
			case CallbackSlot::process2: return "void process(ProcessData<2>&)";
			case CallbackSlot::processDyn: return "void process(ProcessDataDyn&)";
			case CallbackSlot::processFrame1: return "void processFrame(span<float, 1>&)";
			case CallbackSlot::processFrame2: return "void processFrame(span<float, 2>&)";
			case CallbackSlot::processFrameDyn: return "void processFrame(dyn<float>&)";
			case CallbackSlot::setExternalData: return "void setExternalData(ExternalData*,int)";
			case CallbackSlot::handleModulation: return "int handleModulation(double*)";
			case CallbackSlot::connectToRuntimeTarget:
				return "void connectToRuntimeTarget(int,runtime_target::connection*)";
		}

		return String();
	};

	StringArray sa;

	for (auto cb : list)
		sa.add(cb2string(cb));

	return sa.joinIntoString(";");
}

SnexCallableObjectBase::FunctionCollection::ChannelMask SnexCallableObjectBase::FunctionCollection::getChannelConfig() const
{
	return nodeProperties.channelMaskFromDefinedCallbacks;
}

void SnexCallableObjectBase::FunctionCollection::addCableFunction(const String& name, void* receiver,
                                                                  void* function, bool valid)
{
	const bool bind = name.startsWith("snexCableBind");
	const int index = name.getTrailingIntValue();
	auto& placement = cablePlacements[index];
	auto& call = bind ? placement.binder : placement.value;
	if (!valid || !function || call.f || name != String(bind ? "snexCableBind" : "snexCableValue") + String(index))
		cableStatus = Result::fail("Invalid internal cable callback: " + name);
	else
		call = { index, receiver, function };
}

Result SnexCallableObjectBase::FunctionCollection::bindCables() const
{
	if (cableStatus.failed()) return cableStatus;
	for (const auto& entry : cablePlacements)
		if (!entry.second.binder.f || !entry.second.value.f)
			return Result::fail("Incomplete cable binding " + String(entry.first));

	for (const auto& entry : cablePlacements)
	{
		const auto& binder = entry.second.binder;
		const auto* value = &entry.second.value;
		if (binder.obj)
			reinterpret_cast<void(*)(void*, const ParameterCall*)>(binder.f)(binder.obj, value);
		else
			reinterpret_cast<void(*)(const ParameterCall*)>(binder.f)(value);
	}
	return Result::ok();
}

void SnexCallableObjectBase::FunctionCollection::ProcessingChannels::add(CallbackSlot slot)
{
	switch (slot)
	{
		case CallbackSlot::process1:        block = ChannelMask(block | ChannelMask::MonoMask); break;
		case CallbackSlot::process2:        block = ChannelMask(block | ChannelMask::StereoMask); break;
		case CallbackSlot::processDyn:      block = ChannelMask(block | ChannelMask::DynamicMask); break;
		case CallbackSlot::processFrame1:   frame = ChannelMask(frame | ChannelMask::MonoMask); break;
		case CallbackSlot::processFrame2:   frame = ChannelMask(frame | ChannelMask::StereoMask); break;
		case CallbackSlot::processFrameDyn: frame = ChannelMask(frame | ChannelMask::DynamicMask); break;
		default: break;
	}
}

bool SnexCallableObjectBase::FunctionCollection::matchesFixedChannels() const
{
	const auto fixed = nodeProperties.getFixChannelAmount;
	const auto available = ChannelMask(channels.block | channels.frame);
	return fixed == -1 || scriptnode::StaticNodeProperties::isChannelMatch(fixed, available);
}

void SnexCallableObjectBase::FunctionCollection::initialise()
{
	if (nodeProperties.initialised)
		return;

	channels = {};
	for (int i = 0; i < (int)CallbackSlot::numCallbacks; ++i)
		if (functions[i].second != nullptr)
			channels.add(static_cast<CallbackSlot>(i));

	nodeProperties.channelMaskFromDefinedCallbacks = ChannelMask(channels.block & channels.frame);
	nodeProperties.ok = (bool)*this;
	nodeProperties.initialised = true;
}

void SnexCallableObjectBase::FunctionCollection::clear()
{
	for (auto& f : functions)
		f = { nullptr, nullptr };

	parameterFunctions.clear();
	cablePlacements.clear();
	cableStatus = Result::ok();

	channels = {};
	nodeProperties.clearRuntimeProperties();
}

Result SnexCallableObjectBase::FunctionCollection::getReport() const
{
	if (nodeProperties.ok)
		return Result::ok();

	if (!matchesFixedChannels())
		return Result::fail("process callbacks doesn't match getFixChannelAmount() value");

	String msg;

	msg << "missing scriptnode callbacks: ";

#define CHECK_F(x) if(functions[(int)CallbackSlot::x].second == nullptr) { msg << String(#x) << " "; };

	CHECK_F(reset);
	CHECK_F(prepare);

#undef CHECK_F

	return Result::fail(msg);
}

bool SnexCallableObjectBase::FunctionCollection::isEmpty() const
{
	auto empty = true;

	for (auto f : functions)
		empty &= f.second == nullptr;

	return empty;
}

String SnexCallableObjectBase::RuntimeCallable::getFunctionSignature() const
{
	String s;
	s << classId.toString() << "." << methodName.toString();
	return callback.toSignature().getFunctionSignature(s);
}

bool SnexCallableObjectBase::RuntimeCallable::writeToOutputStream(OutputStream& os) const
{
	if (!os.writeByte(BeginMarker)) return false;
	if (!os.writeBool(realtimeSafe)) return false;
	if (!os.writeBool(isDebugCall)) return false;
	if (!os.writeString(classId.toString())) return false;
	if (!os.writeByte('.')) return false;
	if (!os.writeString(methodName.toString())) return false;
	if (!os.writeByte(':')) return false;
	if (!os.writeString(callback.toSignature().getFunctionSignature(Identifier()))) return false;
	if (!os.writeByte(EndMarker)) return false;

	return true;
}

SnexCallableObjectBase::RuntimeCallable SnexCallableObjectBase::RuntimeCallable::readFromStream(InputStream& is, bool readByteMarker)
{
	RuntimeCallable rb;

	if (readByteMarker && is.readByte() != BeginMarker)
		return {};

	rb.realtimeSafe = is.readBool();
	rb.isDebugCall = is.readBool();
	rb.classId = is.readString();

	if (is.readByte() != '.')
		return {};

	rb.methodName = is.readString();

	if (is.readByte() != ':')
		return {};

	auto sig = Callable::parseSignature(is.readString());

	if (!sig)
		return {};

	rb.callback.fillSignature(sig);

	if (is.readByte() != EndMarker)
		return {};

	rb.callback.callback = [](const var::NativeFunctionArgs& a) -> var
		{
			// This callback is just a stub and should never be executed...
			jassertfalse;
			return var();
		};

	return rb;
}

void SnexCallableObjectBase::RuntimeCallable::writeList(const std::vector<RuntimeCallable>& list, OutputStream& os, int apiVersion)
{
	os.writeByte(HeaderByte);
	os.writeByte(FormatVersion);
	os.writeInt(apiVersion);

	for (const auto& rb : list)
		rb.writeToOutputStream(os);

	os.writeByte(LastByte);
}

std::vector<SnexCallableObjectBase::RuntimeCallable> SnexCallableObjectBase::RuntimeCallable::createList(InputStream& is, int expectedApiVersion, Result* r)
{
	std::vector<RuntimeCallable> list;

	auto withError = [&](const String& errorMessage)
		{
			if (r != nullptr)
				*r = Result::fail(errorMessage);

			return std::vector<RuntimeCallable>();
		};

	if (is.readByte() != HeaderByte)
		return withError("Header byte mismatch");

	auto version = is.readByte();

	if (version != FormatVersion)
		return withError("Format version mismatch. Rebuild list");

	auto apiVersion = is.readInt();

	if (apiVersion != expectedApiVersion)
		return withError("API version mismatch. expected: " + String(expectedApiVersion) + ". actual: " + String(apiVersion));

	while (!is.isExhausted())
	{
		auto nextMarker = is.readByte();

		if (nextMarker == LastByte)
		{
			if (is.isExhausted())
				break;
			else
				return withError("last byte marker before EOF");
		}
		else if (nextMarker = BeginMarker)
		{
			auto rb = readFromStream(is, false);

			if (rb.classId.isValid())
				list.push_back(rb);
		}
		else
			return withError("error reading callable at position " + String(is.getPosition()));
	}

	return list;
}

SnexCallableObjectBase::RuntimeCallable SnexCallableObjectBase::RuntimeCallable::createClassDotMethod(const String& signature, const var::NativeFunction& callback)
{
	RuntimeCallable rb;

	auto id = signature.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("(", false, false).trim();

	jassert(id.containsChar('.'));

	rb.classId = id.upToFirstOccurrenceOf(".", false, false);
	rb.methodName = id.fromFirstOccurrenceOf(".", false, false);
	rb.isDebugCall = rb.classId == Identifier("Console");

	auto sig = signature.replace(id, "");

	rb.callback.fillSignature(Callable::parseSignature(sig));
	rb.callback.callback = callback;
	
	return rb;
}

Result HardcodedSnexObject::buildIndexes(const StringArray& signatures)
{
	runtimeIndexes.clear();
	std::vector<int> resolved;
	for (const auto& signature : signatures)
	{
		auto match = std::find_if(runtimeCallables.begin(), runtimeCallables.end(), [&](const RuntimeCallable& f)
		{
			return f && f.getFunctionSignature() == signature;
		});

		if (match == runtimeCallables.end())
		{
			auto name = signature.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("(", false, false);
			return Result::fail("Can't resolve " + name.quoted() + ": " + signature);
		}
		resolved.push_back((int)std::distance(runtimeCallables.begin(), match));
	}
	runtimeIndexes.swap(resolved);
	return Result::ok();
}



} // namespace snex


