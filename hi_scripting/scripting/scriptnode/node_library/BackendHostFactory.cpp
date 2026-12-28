#include "BackendHostFactory.h"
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
*   which must be separately licensed for closed source applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/




namespace hise
{
using namespace juce;

#if HISE_INCLUDE_RT_NEURAL
namespace
{
struct EmptyDllNeuralModel: public NeuralNetwork::ModelBase
{
	NeuralNetwork::ModelBase* clone() override { return new EmptyDllNeuralModel(); }
	void process(const float*, float*) override {}
	void reset() override {}
	int getNumInputs() const override { return 0; }
	int getNumOutputs() const override { return 0; }
	Result loadWeights(const String&) override { return Result::fail("network is not initialised"); }
};

struct DllCompiledNeuralModel: public NeuralNetwork::ModelBase
{
	DllCompiledNeuralModel(scriptnode::dll::ProjectDll::Ptr dll_, int modelIndex_):
		dll(dll_),
		modelIndex(modelIndex_)
	{
		if(dll != nullptr)
		{
			numInputs = dll->getNeuralModelNumInputs(modelIndex);
			numOutputs = dll->getNeuralModelNumOutputs(modelIndex);
			handle = dll->createNeuralModel(modelIndex);
		}
	}

	DllCompiledNeuralModel(scriptnode::dll::ProjectDll::Ptr dll_, int modelIndex_, void* handle_):
		dll(dll_),
		handle(handle_),
		modelIndex(modelIndex_)
	{
		if(dll != nullptr)
		{
			numInputs = dll->getNeuralModelNumInputs(modelIndex);
			numOutputs = dll->getNeuralModelNumOutputs(modelIndex);
		}
	}

	~DllCompiledNeuralModel() override
	{
		unload();
	}

	void unload() override
	{
		if(handle != nullptr && dll != nullptr)
			dll->destroyNeuralModel(handle);

		handle = nullptr;
		dll = nullptr;
	}

	bool isDllModel() const override { return true; }

	void reset() override
	{
		if(handle != nullptr && dll != nullptr)
			dll->resetNeuralModel(handle);
	}

	void process(const float* input, float* output) override
	{
		if(handle != nullptr && dll != nullptr)
			dll->processNeuralModel(handle, input, output);
		else if(output != nullptr)
			FloatVectorOperations::clear(output, numOutputs);
	}

	int getNumInputs() const override { return numInputs; }
	int getNumOutputs() const override { return numOutputs; }

	NeuralNetwork::ModelBase* clone() override
	{
		if(handle != nullptr && dll != nullptr)
		{
			auto clonedHandle = dll->cloneNeuralModel(handle);
			return new DllCompiledNeuralModel(dll, modelIndex, clonedHandle);
		}

		return new EmptyDllNeuralModel();
	}

	Result loadWeights(const String&) override
	{
		return Result::fail("Compiled neural models use baked weights");
	}

	scriptnode::dll::ProjectDll::Ptr dll;
	void* handle = nullptr;
	int modelIndex = -1;
	int numInputs = 0;
	int numOutputs = 0;
};
}

void NeuralNetwork::Holder::registerDllModels(scriptnode::dll::ProjectDll* dll)
{
	if(dll == nullptr)
		return;

	scriptnode::dll::ProjectDll::Ptr dllToUse = dll;

	for(int i = 0; i < dllToUse->getNumNeuralModels(); i++)
	{
		auto idString = dllToUse->getNeuralModelId(i);
		auto qualityString = dllToUse->getNeuralModelQualityId(i);

		if(!Identifier::isValidIdentifier(idString) || !Identifier::isValidIdentifier(qualityString))
		{
			jassertfalse;
			continue;
		}

		auto id = Identifier(idString);
		auto qualityId = Identifier(qualityString);
		auto numInputs = dllToUse->getNeuralModelNumInputs(i);
		auto numOutputs = dllToUse->getNeuralModelNumOutputs(i);
		auto metadata = dllToUse->getNeuralModelMetadata(i);

		f->registerModel(id, qualityId, [dllToUse, i]() -> NeuralNetwork::ModelBase*
		{
			return new DllCompiledNeuralModel(dllToUse, i);
		}, numInputs, numOutputs, metadata);
	}
}
#endif

juce::Array<juce::File> BackendDllManager::getNetworkFiles(MainController* mc, bool includeNoCompilers)
{
	if (!mc->getCurrentFileHandler().getRootFolder().isDirectory())
		return {};

	auto networkDirectory = getSubFolder(mc, FolderSubType::Networks);

	auto files = networkDirectory.findChildFiles(File::findFiles, false, "*.xml");

	for (int i = 0; i < files.size(); i++)
	{
		if (files[i].getFileName().contains("autosave_"))
		{
			files.remove(i--);
			continue;
		}

		if (!includeNoCompilers)
		{
			if (!allowCompilation(files[i]))
				files.remove(i--);
		}
	}

	return files;
}

std::map<String, BackendDllManager::NetworkSource> BackendDllManager::getNetworkSources(MainController* mc)
{
	std::map<String, NetworkSource> sources;
	for (const auto& file : getNetworkFiles(mc))
		sources[file.getFileNameWithoutExtension()].xml = file;

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (mc->getCurrentFileHandler().getRootFolder().isDirectory())
	{
		auto folder = getSubFolder(mc, FolderSubType::Networks);
		for (const auto& file : folder.findChildFiles(File::findFiles, false, "*.snex"))
			sources[file.getFileNameWithoutExtension()].snex = file;
	}
#endif
	return sources;
}

juce::Array<juce::File> BackendDllManager::getNeuralNetworkFiles(MainController* mc)
{
	if (!mc->getCurrentFileHandler().getRootFolder().isDirectory())
		return {};

	auto neuralDirectory = getSubFolder(mc, FolderSubType::NeuralNetworks);
	auto files = neuralDirectory.findChildFiles(File::findFiles, false, "*.json");
	files.addArray(neuralDirectory.findChildFiles(File::findFiles, false, "*.nam"));

	for (int i = 0; i < files.size(); i++)
	{
		if (files[i].getFileName().contains("autosave_"))
			files.remove(i--);
	}

	return files;
}

Array<juce::File> BackendDllManager::getThirdPartyFiles(MainController* mc, bool getSrcDirectory)
{
	auto thirdPartyFolder = getSubFolder(mc, FolderSubType::ThirdParty);

	Array<File> fileList;

	if (getSrcDirectory)
	{
		auto srcFolder = thirdPartyFolder.getChildFile("src");

		if (srcFolder.isDirectory())
			fileList.add(srcFolder);
	}
	else
	{
		auto thirdPartyFiles = thirdPartyFolder.findChildFiles(File::findFilesAndDirectories, false);

		for (auto f : thirdPartyFiles)
		{
			if (f.isHidden())
				continue;

			if (f.getFileExtension() == ".h")
				fileList.add(f);
		}
	}
		
	return fileList;
}

int BackendDllManager::getDllHash(int index)
{
	loadDll(false);

	if (projectDll != nullptr)
	{
		return projectDll->getHash(index);
	}

	return 0;
}

std::pair<Array<Identifier>, int> BackendDllManager::initialiseThirdPartyProperties(MainController* mc)
{
	std::pair<Array<Identifier>, int> rv;

	rv.second = 0;

	auto propFile = BackendDllManager::getSubFolder(mc, BackendDllManager::FolderSubType::ThirdParty).getChildFile("node_properties.json");

	NamespacedIdentifier rootId("project");

	auto thirdPartyList = JSON::parse(propFile.loadFileAsString());

	if(auto obj = thirdPartyList.getDynamicObject())
	{
		for(const auto& nv: obj->getProperties())
		{
			rv.second++;
			rv.first.add(nv.name);

			if(nv.value.isArray())
			{
				for(const auto& v: *nv.value.getArray())
				{
					cppgen::CustomNodeProperties::addNodeIdManually(nv.name, v.toString());
				}
			}
		}
	}

	return rv;
}

int BackendDllManager::getHashForNetworkFile(MainController* mc, const String& id)
{
	auto fileList = getNetworkFiles(mc, false);

	for (auto f : fileList)
	{
		if (f.getFileNameWithoutExtension() == id)
		{
			if (auto xml = XmlDocument::parse(f))
			{
				auto v = ValueTree::fromXml(*xml);

				zstd::ZDefaultCompressor comp;

				MemoryBlock mb;
				comp.compress(v, mb);

				return mb.toBase64Encoding().hashCode();
			}
		}
	}

	jassertfalse;
	return 0;
}

bool BackendDllManager::unloadDll()
{
	if (projectDll != nullptr)
	{
#if HISE_INCLUDE_RT_NEURAL
		getMainController()->getNeuralNetworks().unloadCompiledModels();
		getMainController()->getNeuralNetworks().getFactory()->clearCompiledModels();
#endif
		projectDll = nullptr;
		return true;
	}

	return false;
}

#if HISE_INCLUDE_SNOB
namespace
{
struct ProjectSnobNode final : public scriptnode::SnexCallableObjectNode
{
	explicit ProjectSnobNode(bool polyphonic) : voices(polyphonic) {}
	scriptnode::PolyHandler voices;
};

Result addProjectSnob(const File& file, std::vector<scriptnode::dll::SnobCollection::Entry>& entries)
{
	MemoryBlock bytes;
	FileInputStream stream(file);
	if (!stream.openedOk())
		return stream.getStatus();
	if (auto r = snex::snob::Artifact::readStream(stream, bytes); r.failed())
		return r;

	return BackendDllManager::addProjectSnob(file.getFileNameWithoutExtension(), file.getFullPathName(),
	                                         std::move(bytes), entries);
}
}

Result BackendDllManager::addProjectSnob(const String& id, const String& path, MemoryBlock bytes,
                                         std::vector<scriptnode::dll::SnobCollection::Entry>& entries)
{
	if (!Identifier::isValidIdentifier(id))
		return Result::fail("Invalid project node ID");

	snex::snob::Artifact::Metadata metadata;
	MemoryBlock payload;
	if (auto r = snex::snob::Artifact::read(bytes, metadata, payload); r.failed())
		return r;

	if (metadata.numChannels > INT_MAX)
		return Result::fail("Invalid channel capacity");
	if (!metadata.callbacks.empty())
		return Result::fail("Standalone project nodes cannot bind " + metadata.callbacks.front().id);

	bool hasProcess = false;
	bool hasDataCallback = false;
	for (const auto& function : metadata.functions)
	{
		hasProcess |= function.id == "process";
		hasDataCallback |= function.id == "setExternalData" && function.abiSignature == "void(ExternalData*,int)";
	}
	if (!hasProcess)
		return Result::fail("Not a scriptnode artifact: missing process callback");

	for (int count : metadata.nodeProperties.externalDataSlots)
	{
		if (count < 0)
			return Result::fail("Invalid negative external data slot count");
		if (count > 0 && !hasDataCallback)
			return Result::fail("External data slots require void setExternalData(const ExternalData& ed, int index)");
	}

	const auto channels = (int)metadata.numChannels;
	const auto hash = SHA256(bytes.getData(), bytes.getSize()).toHexString().hashCode();
	const auto properties = metadata.nodeProperties;
	auto create = [bytes = std::move(bytes), id, path, channels, properties](scriptnode::OpaqueNode& node, bool poly)
	{
		using Object = snex::SnexCallableObjectBase;
		auto wrapper = std::make_unique<ProjectSnobNode>(poly && properties.isPolyphonic);
		Object::CreateData cd;
		cd.url.first = id;
		cd.url.second.uri = path;
		cd.context = Object::CreateData::Context::ScriptnodeCallbacks;
		cd.numChannels = channels;
		cd.polyHandler = &wrapper->voices;

		Object::Ptr object = new snex::snob::CallableObject(cd, bytes);
		object->finaliseRuntimeCallables();
		if (auto r = object->getLastCompileResult(); r.failed())
			return r;

		wrapper->setObject(object);
		node.create(std::move(wrapper));
		return Result::ok();
	};

	entries.push_back({ id, properties, hash, std::move(create) });
	return Result::ok();
}

void BackendDllManager::loadProjectSnobs(const File& root)
{
	if (root == snobProjectRoot)
		return;

	snobs = nullptr;
	snobProjectRoot = root;
	if (!root.isDirectory())
		return;

	auto mc = getMainController();
	auto dsp = mc->getCurrentFileHandler().getSubDirectory(FileHandlerBase::DspNetworks);
	auto files = dsp.getChildFile("SnobFiles").findChildFiles(File::findFiles, false, "*.snob");
	if (files.isEmpty())
		return;

	files.sort();
	StringArray reserved;
	for (const auto& file : getNetworkFiles(mc))
		reserved.add(file.getFileNameWithoutExtension());
	for (const auto& file : getThirdPartyFiles(mc, false))
		reserved.add(file.getFileNameWithoutExtension());

	// A project without a DLL may also have third-party placeholders registered only in JSON.
	auto json = getSubFolder(mc, FolderSubType::ThirdParty).getChildFile("node_properties.json");
	auto properties = JSON::parse(json.loadFileAsString());
	if (auto object = properties.getDynamicObject())
		for (const auto& property : object->getProperties())
			reserved.add(property.name.toString());

	std::vector<scriptnode::dll::SnobCollection::Entry> entries;
	for (const auto& file : files)
	{
		auto id = file.getFileNameWithoutExtension();
		auto r = reserved.contains(id) ? Result::fail("Duplicate project node ID") : hise::addProjectSnob(file, entries);
		if (r.failed())
			mc->writeToConsole(file.getFileName() + ": " + r.getErrorMessage(), 1, nullptr);
		else
			reserved.add(id);
	}

	snobs = new scriptnode::dll::SnobCollection(std::move(entries));
}
#endif

bool BackendDllManager::loadDll(bool forceUnload)
{
#if HISE_INCLUDE_SNOB
	// The snapshot belongs to the project, not the DLL. A DLL rebuild must not rescan it.
	loadProjectSnobs(getMainController()->getCurrentFileHandler().getRootFolder());
#endif
	scriptnode::dll::ProjectDll::Ptr oldDll = projectDll;

	if (forceUnload)
		unloadDll();

	if (!getMainController()->getCurrentFileHandler().getRootFolder().isDirectory())
		return false;

	if (!getMainController()->getCurrentFileHandler().getSubDirectory(FileHandlerBase::DspNetworks).isDirectory())
		return false;

	if (projectDll == nullptr)
	{
		auto dllFile = getBestProjectDll(DllType::Current);

		bool ok = false;

		if (dllFile.existsAsFile())
		{
			projectDll = new scriptnode::dll::ProjectDll(dllFile);

			if(*projectDll)
			{
#if HISE_INCLUDE_RT_NEURAL
				getMainController()->getNeuralNetworks().registerDllModels(projectDll.get());
				getMainController()->getNeuralNetworks().refreshCompiledModels();
#endif
			}

			if(projectDll != nullptr && (oldDll == nullptr || oldDll->getDllFile() != projectDll->getDllFile()))
			{
				reloadBroadcaster.sendMessage(sendNotificationSync, { oldDll.get(), projectDll.get() });
			}

			oldDll = nullptr;

			return *projectDll;
		}

		return ok;
	}

	return false;
}

juce::var BackendDllManager::getStatistics()
{
	DynamicObject::Ptr obj = new DynamicObject();

#if JUCE_DEBUG
	auto f = getBestProjectDll(DllType::Debug);
#else
	auto f = getBestProjectDll(DllType::Release);
#endif

	obj->setProperty("File", f.getFileName());
	obj->setProperty("Loaded", projectDll != nullptr);

	if (projectDll != nullptr)
	{
		obj->setProperty("Valid", (bool)(*(projectDll.get())));
		obj->setProperty("InitError", projectDll->getInitError());
		
		Array<var> dllNodes;

		for (int i = 0; i < projectDll->getNumNodes(); i++)
		{
			dllNodes.add(projectDll->getNodeId(i));
		}

		obj->setProperty("Nodes", dllNodes);

#if HISE_INCLUDE_RT_NEURAL
		Array<var> neuralNetworks;

		for(int i = 0; i < projectDll->getNumNeuralModels(); i++)
		{
			DynamicObject::Ptr neuralNetwork = new DynamicObject();
			neuralNetwork->setProperty("Id", projectDll->getNeuralModelId(i));
			neuralNetwork->setProperty("Configuration", projectDll->getNeuralModelQualityId(i));

			neuralNetworks.add(var(neuralNetwork.get()));
		}

		obj->setProperty("NeuralNetworks", neuralNetworks);
#endif
	}

	return var(obj.get());
}

bool BackendDllManager::shouldIncludeFaust(MainController* mc)
{
#if !HISE_INCLUDE_FAUST
	return false;
#else
	auto hasFaustFiles = getSubFolder(mc, FolderSubType::CodeLibrary).getChildFile("faust").getNumberOfChildFiles(File::findFiles) != 0;
	
	return hasFaustFiles;
#endif
}

bool BackendDllManager::allowCompilation(const File& networkFile)
{
	if (auto xml = XmlDocument::parse(networkFile))
	{
		return xml->getBoolAttribute(PropertyIds::AllowCompilation);
	}

	return false;
}

bool BackendDllManager::allowPolyphonic(const File& networkFile)
{
	if (auto xml = XmlDocument::parse(networkFile))
	{
		return xml->getBoolAttribute(PropertyIds::AllowPolyphonic);
	}

	return false;
}

juce::ValueTree BackendDllManager::exportAllNetworks(MainController* mc, bool includeCompilers)
{
	ValueTree networks("Networks");
	auto allNetworks = getNetworkFiles(mc);

	auto compilers = getNetworkFiles(mc, false);

	for (auto n : allNetworks)
	{
		if (includeCompilers || !compilers.contains(n))
		{
			if (auto networkXml = XmlDocument::parse(n))
				networks.addChild(ValueTree::fromXml(*networkXml), -1, nullptr);
		}
	}

	return networks;
}

juce::File BackendDllManager::createIfNotDirectory(const File& f)
{
	if (!f.isDirectory())
		f.createDirectory();

	return f;
}

juce::File BackendDllManager::getSubFolder(const MainController* mc, FolderSubType t)
{
	auto f = mc->getCurrentFileHandler().getSubDirectory(FileHandlerBase::DspNetworks);

	if(!mc->getCurrentFileHandler().getRootFolder().isDirectory())
		return File();

	switch (t)
	{
	case FolderSubType::Root:					return createIfNotDirectory(f);
	case FolderSubType::Networks:				return createIfNotDirectory(f.getChildFile("Networks"));
	case FolderSubType::NeuralNetworks:			return createIfNotDirectory(f.getChildFile("NeuralNetworks"));
	case FolderSubType::Tests:					return createIfNotDirectory(f.getChildFile("Tests"));
	case FolderSubType::CustomNodes:			return createIfNotDirectory(f.getChildFile("CustomNodes"));
	case FolderSubType::AdditionalCode:			return createIfNotDirectory(f.getChildFile("AdditionalCode"));
	case FolderSubType::CodeLibrary:			return createIfNotDirectory(f.getChildFile("CodeLibrary"));
	case FolderSubType::FaustCode:				return createIfNotDirectory(f.getChildFile("CodeLibrary").getChildFile("faust"));
	case FolderSubType::GlobalNodeTemplates:	return createIfNotDirectory(ProjectHandler::getAppDataDirectory(nullptr).getChildFile("node_templates"));
	case FolderSubType::ProjectNodeTemplates:   return createIfNotDirectory(f.getChildFile("CodeLibrary").getChildFile("node_templates"));
	case FolderSubType::ThirdParty:				return createIfNotDirectory(f.getChildFile("ThirdParty"));
	case FolderSubType::DllLocation:
#if JUCE_WINDOWS
		return createIfNotDirectory(f.getChildFile("Binaries").getChildFile("dll").getChildFile("Dynamic Library"));
#else
		return createIfNotDirectory(f.getChildFile("Binaries").getChildFile("dll"));
#endif
	case FolderSubType::Binaries:				return createIfNotDirectory(f.getChildFile("Binaries"));
	case FolderSubType::Layouts:				return createIfNotDirectory(f.getChildFile("Layouts"));
	case FolderSubType::ProjucerSourceFolder:	return createIfNotDirectory(f.getChildFile("Binaries").getChildFile("Source"));
	default: jassertfalse; return {};
	}
}

}
