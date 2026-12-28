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
 *   information about commercial licensing:
 *
 *   http://www.hise.audio/
 *
 *   HISE is based on the JUCE library,
 *   which also must be licenced for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

namespace scriptnode
{
using namespace juce;
using namespace hise;

OpaqueNode::OpaqueNode()
{
}

OpaqueNode::~OpaqueNode()
{
	callDestructor();
}

void OpaqueNode::deleteSnexNode(void* node)
{
	delete static_cast<SnexCallableObjectNode*>(node);
}

void OpaqueNode::create(std::unique_ptr<SnexCallableObjectNode>&& wrapper)
{
	callDestructor();

	auto* node = wrapper.release();
	if (node == nullptr)
		return;

	connectRuntimeFunc = nullptr;
	if (auto fc = node->getScriptnodeFunctions())
	{
		properties = fc->nodeProperties;
		if (fc->functions[(int)SnexCallableObjectNode::CallbackSlot::connectToRuntimeTarget].second)
			connectRuntimeFunc = prototypes::static_wrappers<SnexCallableObjectNode>::connectToRuntimeTarget;
	}

	resolvedObjectPtr = node;
	destructFunc = deleteSnexNode;

	prepareFunc = prototypes::static_wrappers<SnexCallableObjectNode>::prepare;
	resetFunc = prototypes::static_wrappers<SnexCallableObjectNode>::reset;
	eventFunc = prototypes::static_wrappers<SnexCallableObjectNode>::handleHiseEvent;
	processFunc = prototypes::static_wrappers<SnexCallableObjectNode>::template process<ProcessDataDyn>;
	monoFrame = prototypes::static_wrappers<SnexCallableObjectNode>::template processFrame<MonoFrame>;
	stereoFrame = prototypes::static_wrappers<SnexCallableObjectNode>::template processFrame<StereoFrame>;
	modFunc = prototypes::static_wrappers<SnexCallableObjectNode>::handleModulation;
	externalDataFunc = prototypes::static_wrappers<SnexCallableObjectNode>::setExternalData;
	initFunc = prototypes::static_wrappers<SnexCallableObjectNode>::initialise;
	
	mnPtr = node;

	using CallbackId = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	ParameterDataList pList;

	node->createParameters(pList);

	struct ReorderEntry
	{
		String id;
		int16 oldIndex;
	};

	std::vector<ReorderEntry> reorderModMap;

	if (mp.getNumUsed(INT_MAX) != 0)
	{
		int listIndex = 0;

		for (auto& p : pList)
		{
			auto indexIsPosition = p.info.index == listIndex;

			if (!indexIsPosition && mp.getParameterMode(p.info.index) != modulation::ParameterMode::Disabled)
			{
				reorderModMap.push_back({ p.info.getId(), (int16)p.info.index });
			}

			listIndex++;
		}
	}

	fillParameterList(pList);

	for (const auto& ro : reorderModMap)
	{
		for (auto& p : pList)
		{
			if (p.info.getId() == ro.id)
			{
				auto newIndex = p.info.index;
				mp.swapParameterIndexes(ro.oldIndex, newIndex);
			}
		}
	}
}

const OpaqueNode::ModulationProperties& OpaqueNode::getModulationProperties() const
{
	return mp;
}

void OpaqueNode::allocateObjectSize(int numBytes)
{
	object.setSize(numBytes);
	resolvedObjectPtr = this->object.getObjectPtr();
}

void OpaqueNode::initialise(ObjectWithValueTree* n)
{
	if (initFunc)
		initFunc(this->getObjectPtr(), n);
}

void OpaqueNode::prepare(PrepareSpecs ps)
{
	if (prepareFunc)
	{
		ScopedErrorDetector detector(ps);
		prepareFunc(getObjectPtr(), &ps);
		if (detector.isOk())
			resetFunc(getObjectPtr());
	}
}

void OpaqueNode::process(ProcessDataDyn& data)
{
	processFunc(getObjectPtr(), &data);
}

void OpaqueNode::processFrame(MonoFrame& d)
{
	monoFrame(getObjectPtr(), &d);
}

void OpaqueNode::processFrame(StereoFrame& d)
{
	stereoFrame(getObjectPtr(), &d);
}

void OpaqueNode::reset()
{
	resetFunc(getObjectPtr());
}

void OpaqueNode::handleHiseEvent(HiseEvent& e)
{
	eventFunc(getObjectPtr(), &e);
}

void OpaqueNode::setExternalData(const ExternalData& b, int index)
{
	if(externalDataFunc != nullptr)
		externalDataFunc(getObjectPtr(), &b, index);
}

void OpaqueNode::connectToRuntimeTarget(bool add, const runtime_target::connection& c)
{
    if(connectRuntimeFunc)
        connectRuntimeFunc(getObjectPtr(), add, c);
}

void OpaqueNode::createParameters(ParameterDataList& l)
{
	for (const auto& p : ParameterIterator(*this))
		l.add(p.withClonedParameters());
}

void OpaqueNode::initExternalData(ExternalDataHolder* externalDataHolder)
{
	if (externalDataHolder == nullptr)
		return;

	ExternalData::forEachType([&](ExternalData::DataType type)
	{
		const auto count = externalDataHolder->getNumDataObjects(type);
		for (int i = 0; i < count; ++i)
		{
			if (auto source = externalDataHolder->getComplexBaseType(type, i))
			{
				SimpleReadWriteLock::ScopedWriteLock sl(source->getDataLock());
				SimpleRingBuffer::ScopedPropertyCreator propertyCreator(source);
				setExternalData(ExternalData(source, i), i);
			}
		}
	});
}


void OpaqueNode::callDestructor()
{
	if (destructFunc != nullptr && getObjectPtr() != nullptr)
	{
		destructFunc(getObjectPtr());
		object.free();
		destructFunc = nullptr;
	}

	properties = {};
	isPolyPossible = false;
	numParameters = 0;
	parameters.clear();
	mp.reset();
	mnPtr = nullptr;
	description = {};
	resolvedObjectPtr = nullptr;
}

bool OpaqueNode::handleModulation(double& d)
{
	return modFunc(getObjectPtr(), &d) > 0;
}

void* OpaqueNode::getObjectPtr() const
{
	jassert(resolvedObjectPtr != nullptr);
	return resolvedObjectPtr;
}

bool OpaqueNode::hasComplexData() const
{
	int numData = 0;

	for (int i = 0; i < (int)ExternalData::DataType::numDataTypes; i++)
		numData += getNumDataSlots((ExternalData::DataType)i);

	return numData > 0;
}

int OpaqueNode::getNumDataSlots(ExternalData::DataType dt) const
{
	return properties.externalDataSlots[(int)dt];
}

bool OpaqueNode::isSupportingChannelCount(int numRequestedChannels) const
{
	return properties.isSupportingChannelCount(numRequestedChannels);
}

void OpaqueNode::setCanBePolyphonic() { isPolyPossible = true; }
bool OpaqueNode::canBePolyphonic() const { return isPolyPossible; }

void OpaqueNode::fillParameterList(ParameterDataList& pList)
{
	struct
	{
		static int compareElements(const parameter::data& first, const parameter::data& second)
		{
			jassert(first.info.index != -1);

			if (first.info.index < second.info.index)
				return -1;
			if (first.info.index > second.info.index)
				return 1;

			// must never happen...
			return first.info.getId().compare(second.info.getId());
		}
	} sorter;

	pList.sort(sorter);

	int listIndex = 0;

	// enforce dense parameter index mappings
	for (auto& p : pList)
		p.info.index = listIndex++;

	numParameters = pList.size();
	parameters.clear();
	parameters.ensureStorageAllocated(numParameters);	
	parameters.addArray(pList);
}

namespace dll
{

String StaticLibraryHostFactory::getId(int index) const
{
	return items[index].id;
}

int StaticLibraryHostFactory::getNumNodes() const
{
	return items.size();
}

int StaticLibraryHostFactory::getWrapperType(int index) const
{
	return items[index].isModNode ? 1 : 0;
}

bool StaticLibraryHostFactory::initOpaqueNode(scriptnode::OpaqueNode* n, int index, bool polyphonicIfPossible)
{
	if (polyphonicIfPossible && items[index].pf)
		items[index].pf(n);
    else if (items[index].f)
		items[index].f(n);
    else
    {
        return false;
    }

	if (items[index].pf)
		n->setCanBePolyphonic();

	memcpy(n->properties.externalDataSlots.data(), items[index].numDataObjects, sizeof(int) * (int)ExternalData::DataType::numDataTypes);
	return true;
}

int StaticLibraryHostFactory::getNumDataObjects(int index, int dataTypeAsInt) const
{
	return items[index].numDataObjects[dataTypeAsInt];
}

Error StaticLibraryHostFactory::getError() const
{
#if THROW_SCRIPTNODE_ERRORS
	// must never happen - a static library factory either
	// resides in the dynamic library and thus THROW_SCRIPTNODE_ERRORS==0
	// or it will be in the compiled project and never ask this question
	jassertfalse;
	return {};
#else
	return DynamicLibraryErrorStorage::currentError;
#endif
}

void StaticLibraryHostFactory::clearError() const
{
#if THROW_SCRIPTNODE_ERRORS
	jassertfalse;
#else
	DynamicLibraryErrorStorage::currentError = {};
#endif
}

#if USE_BACKEND
ProjectNodeFactory::ProjectNodeFactory(ProjectDll::Ptr dll_, SnobCollection::Ptr snobs, SnobCollection::Ptr local) :
	projectDll(dll_), collection(snobs), localCollection(local), numDllNodes(dll_ != nullptr ? dll_->getNumNodes() : 0)
{
	if (localCollection == nullptr && (collection == nullptr || collection->entries.empty()))
		return;

	StringArray ids;
	for (int i = 0; i < numDllNodes; ++i)
		ids.add(projectDll->getNodeId(i));

	// Keep DLL indices stable. Local imports shadow disk artifacts only in this factory.
	StringArray localIds;
	if (localCollection != nullptr)
	{
		for (const auto& entry : localCollection->entries)
		{
			if (ids.contains(entry.id))
			{
				initError = "Local SNOB conflicts with DLL node: " + entry.id;
				return;
			}
			snobNodes.add(&entry);
			localIds.add(entry.id);
		}
	}
	if (collection == nullptr) return;
	for (const auto& entry : collection->entries)
	{
		if (localIds.contains(entry.id)) continue;
		if (ids.contains(entry.id))
		{
			Logger::writeToLog("Ignoring duplicate project node: " + entry.id + ".snob");
			continue;
		}
		snobNodes.add(&entry);
		ids.add(entry.id);
	}
}

const SnobCollection::Entry* ProjectNodeFactory::getSnob(int index) const
{
	if (index < numDllNodes || index >= getNumNodes())
		return nullptr;

	return snobNodes[index - numDllNodes];
}

int ProjectNodeFactory::getNumNodes() const
{
	return numDllNodes + snobNodes.size();
}

String ProjectNodeFactory::getId(int index) const
{
	if (auto entry = getSnob(index))
		return entry->id;

	return isPositiveAndBelow(index, numDllNodes) ? projectDll->getNodeId(index) : String();
}

bool ProjectNodeFactory::initOpaqueNode(OpaqueNode* n, int index, bool polyphonicIfPossible)
{
	initError.clear();
	if (auto entry = getSnob(index))
	{
		auto result = entry->create(*n, polyphonicIfPossible);
		if (result.failed())
		{
			initError = entry->id + ".snob: " + result.getErrorMessage();
			return false;
		}
		if (entry->properties.isPolyphonic)
			n->setCanBePolyphonic();
	}
	else if (!isPositiveAndBelow(index, numDllNodes) || !projectDll->initOpaqueNode(n, index, polyphonicIfPossible))
		return false;

	if (n->canBePolyphonic())
		cppgen::CustomNodeProperties::addNodeIdManually(Identifier(getId(index)), PropertyIds::IsPolyphonic);

	return true;
}

int ProjectNodeFactory::getNumDataObjects(int index, int dataTypeAsInt) const
{
	if (!isPositiveAndBelow(dataTypeAsInt, (int)ExternalData::DataType::numDataTypes))
		return 0;

	if (auto entry = getSnob(index))
		return entry->properties.externalDataSlots[dataTypeAsInt];

	if (isPositiveAndBelow(index, numDllNodes))
		return projectDll->getNumDataObjects(index, dataTypeAsInt);

	return 0;
}

int ProjectNodeFactory::getWrapperType(int index) const
{
	if (auto entry = getSnob(index))
		return entry->properties.isModNode ? 1 : 0;

	if (isPositiveAndBelow(index, numDllNodes))
		return projectDll->getWrapperType(index);

	return 0;
}

bool ProjectNodeFactory::isThirdPartyNode(int index) const
{
	return isPositiveAndBelow(index, numDllNodes) && projectDll->isThirdPartyNode(index);
}

void ProjectNodeFactory::clearError() const
{
	initError.clear();
	if (projectDll != nullptr)
		projectDll->clearError();
}

Error ProjectNodeFactory::getError() const
{
	if (initError.isNotEmpty())
	{
		Error e;
		e.error = Error::InitialisationError;
		return e;
	}

	if (projectDll != nullptr)
		return projectDll->getError();

	return {};
}

void ProjectNodeFactory::deinitOpaqueNode(scriptnode::OpaqueNode* n)
{
	// Never send a host-allocated wrapper across the project DLL heap boundary.
	if (n->ownsSnexNode())
		n->callDestructor();
	else if (projectDll != nullptr)
		projectDll->deInitOpaqueNode(n);
}

int ProjectNodeFactory::getHash(int index) const
{
	if (auto entry = getSnob(index))
		return entry->hash;

	if (isPositiveAndBelow(index, numDllNodes))
		return projectDll->getHash(index);

	return -1;
}
#endif

String ProjectDll::getFuncName(ExportedFunction f)
{
	switch (f)
	{
	case ExportedFunction::GetHash:				 return "getHash";
	case ExportedFunction::GetWrapperType:		 return "getWrapperType";
	case ExportedFunction::GetNumNodes:			 return "getNumNodes";
	case ExportedFunction::GetNodeId:			 return "getNodeId";
	case ExportedFunction::InitOpaqueNode:		 return "initOpaqueNode";
	case ExportedFunction::DeInitOpaqueNode:	 return "deInitOpaqueNode";
	case ExportedFunction::GetNumDataObjects:	 return "getNumDataObjects";
	case ExportedFunction::GetError:			 return "getError";
	case ExportedFunction::ClearError:			 return "clearError";
	case ExportedFunction::IsThirdPartyNode:	 return "isThirdPartyNode";
	case ExportedFunction::GetDLLVersionCounter: return "getDllVersionCounter";
	case ExportedFunction::GetNumNeuralModels: return "getNumNeuralModels";
	case ExportedFunction::GetNeuralModelId: return "getNeuralModelId";
	case ExportedFunction::GetNeuralModelQualityId: return "getNeuralModelQualityId";
	case ExportedFunction::GetNeuralModelNumInputs: return "getNeuralModelNumInputs";
	case ExportedFunction::GetNeuralModelNumOutputs: return "getNeuralModelNumOutputs";
	case ExportedFunction::GetNeuralModelMetadata: return "getNeuralModelMetadata";
	case ExportedFunction::CreateNeuralModel: return "createNeuralModel";
	case ExportedFunction::CloneNeuralModel: return "cloneNeuralModel";
	case ExportedFunction::DestroyNeuralModel: return "destroyNeuralModel";
	case ExportedFunction::ResetNeuralModel: return "resetNeuralModel";
	case ExportedFunction::ProcessNeuralModel: return "processNeuralModel";
	default: jassertfalse; return "";
	}
}

#define DLL_FUNCTION(x) ((x)functions[(int)ExportedFunction::x])

int ProjectDll::getWrapperType(int i) const
{
	if (*this)
		return DLL_FUNCTION(GetWrapperType)(i);
    
    return 0;
}

int ProjectDll::getNumNodes() const
{
	if (*this)
		return DLL_FUNCTION(GetNumNodes)();

	return 0;
}

int ProjectDll::getNumDataObjects(int nodeIndex, int dataTypeAsInt) const
{
	if (*this)
		return DLL_FUNCTION(GetNumDataObjects)(nodeIndex, dataTypeAsInt);

	return 0;
}

bool ProjectDll::isThirdPartyNode(int nodeIndex) const
{
	if (*this)
		return DLL_FUNCTION(IsThirdPartyNode)(nodeIndex);

	return false;
}

String ProjectDll::getNodeId(int index) const
{
	if (*this)
	{
		char buffer[256];

		auto length = DLL_FUNCTION(GetNodeId)(index, buffer);
		return String(buffer, length);
	}

	return {};
}

bool ProjectDll::initOpaqueNode(OpaqueNode* n, int index, bool polyphonicIfPossible)
{
	if (*this)
	{
		DLL_FUNCTION(InitOpaqueNode)(n, index, polyphonicIfPossible);

		for(int i = 0; i < (int)ExternalData::DataType::numDataTypes; i++)
			n->properties.externalDataSlots[i] = DLL_FUNCTION(GetNumDataObjects)(index, i);

		return true;
	}

	return false;
}


void ProjectDll::deInitOpaqueNode(OpaqueNode* n)
{
	if (*this)
		DLL_FUNCTION(DeInitOpaqueNode)(n);
}

void ProjectDll::clearError() const
{
	if (*this)
		DLL_FUNCTION(ClearError)();
}

Error ProjectDll::getError() const
{
	if (*this)
		return DLL_FUNCTION(GetError)();

	return {};
}

int ProjectDll::getHash(int index) const
{
	if (*this)
		return DLL_FUNCTION(GetHash)(index);

	jassertfalse;
	return 0;
}

int ProjectDll::getNumNeuralModels() const
{
	if(*this)
		return DLL_FUNCTION(GetNumNeuralModels)();

	return 0;
}

String ProjectDll::getNeuralModelId(int index) const
{
	if(*this)
	{
		char buffer[256];
		auto length = DLL_FUNCTION(GetNeuralModelId)(index, buffer);
		return String(buffer, length);
	}

	return {};
}

String ProjectDll::getNeuralModelQualityId(int index) const
{
	if(*this)
	{
		char buffer[256];
		auto length = DLL_FUNCTION(GetNeuralModelQualityId)(index, buffer);
		return String(buffer, length);
	}

	return {};
}

int ProjectDll::getNeuralModelNumInputs(int index) const
{
	if(*this)
		return DLL_FUNCTION(GetNeuralModelNumInputs)(index);

	return 0;
}

int ProjectDll::getNeuralModelNumOutputs(int index) const
{
	if(*this)
		return DLL_FUNCTION(GetNeuralModelNumOutputs)(index);

	return 0;
}

String ProjectDll::getNeuralModelMetadata(int index) const
{
	if(*this)
	{
		char buffer[512];
		auto length = DLL_FUNCTION(GetNeuralModelMetadata)(index, buffer);
		return String(buffer, length);
	}

	return {};
}

void* ProjectDll::createNeuralModel(int index) const
{
	if(*this)
		return DLL_FUNCTION(CreateNeuralModel)(index);

	return nullptr;
}

void* ProjectDll::cloneNeuralModel(void* model) const
{
	if(*this)
		return DLL_FUNCTION(CloneNeuralModel)(model);

	return nullptr;
}

void ProjectDll::destroyNeuralModel(void* model) const
{
	if(*this && model != nullptr)
		DLL_FUNCTION(DestroyNeuralModel)(model);
}

void ProjectDll::resetNeuralModel(void* model) const
{
	if(*this && model != nullptr)
		DLL_FUNCTION(ResetNeuralModel)(model);
}

void ProjectDll::processNeuralModel(void* model, const float* input, float* output) const
{
	if(*this && model != nullptr)
		DLL_FUNCTION(ProcessNeuralModel)(model, input, output);
}

#undef DLL_FUNCTION

ProjectDll::ProjectDll(const File& f):
	r(Result::fail("Can't find DLL file "  + f.getFullPathName())),
    loadedFile(f)
{
	dll = new DynamicLibrary();

	if (dll->open(f.getFullPathName()))
	{
		r = Result::ok();

		for (int i = 0; i < (int)ExportedFunction::numFunctions; i++)
			functions[i] = getFromDll((ExportedFunction)i, f);

		int dllVersion = -1;

		if (auto gf = (GetDllVersionCounter)functions[(int)ExportedFunction::GetDLLVersionCounter])
			dllVersion = gf();
		
		if (dllVersion != DllUpdateCounter)
		{
			r = Result::fail("DLL Version mismatch. The DLL API has changed Reexport your nodes in order to use the dll.");
		}

#if USE_BACKEND && JUCE_DEBUG
		if (r.wasOk())
			analysis_probe::start(*dll, analysisProbeBuffer);
#endif
	}
	else
	{
		clearAllFunctions();
		dll->close();
		dll = nullptr;
	}
}

ProjectDll::~ProjectDll()
{
	clearAllFunctions();
    
	if (dll != nullptr)
	{
		dll->close();
		dll = nullptr;
	}

#if USE_BACKEND && JUCE_DEBUG
	if (analysisProbeBuffer != nullptr)
		analysis_probe::finish(*analysisProbeBuffer);
#endif
}





}

}
