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
 *   which also must be licensed for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

namespace scriptnode
{
using namespace juce;
using namespace hise;


#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
// The network can be retired on the scripting thread while a delayed GUI edit is pending.
struct DspNetwork::GraphSourceSynchroniser : public ValueTree::Listener,
                                          public std::enable_shared_from_this<GraphSourceSynchroniser>
{
	GraphSourceSynchroniser(ValueTree network, ExternalScriptFile::Ptr file_, const String& code,
	                        dsl::Compiler::SourceMap bindings) :
		root(network), file(file_), map(std::move(bindings))
	{
		map.initialise(code);
		root.addListener(this);
	}

	~GraphSourceSynchroniser() override { root.removeListener(this); }

	bool isEditorChange() const
	{
		// Never schedule work from DSP or script callbacks.
		auto* mm = MessageManager::getInstanceWithoutCreating();
		return active && mm && mm->isThisTheMessageThread();
	}

	void valueTreePropertyChanged(ValueTree& tree, const Identifier& property) override
	{
		if (isEditorChange() && map.record(tree, property)) changed();
	}

	void valueTreeChildAdded(ValueTree& parent, ValueTree&) override { checkOrder(parent); }
	void valueTreeChildRemoved(ValueTree& parent, ValueTree&, int) override { checkOrder(parent); }
	void valueTreeChildOrderChanged(ValueTree& parent, int, int) override { checkOrder(parent); }

	void checkOrder(const ValueTree& parent)
	{
		if (isEditorChange() && parent.hasType(PropertyIds::Nodes) && map.recordOrder(parent)) changed();
	}

	void changed()
	{
		lastChange = Time::getMillisecondCounter();
		if (!pending) schedule(300);
	}

	void schedule(int delay)
	{
		pending = true;
		Timer::callAfterDelay(delay, [weak = weak_from_this()]
		{
			if (auto self = weak.lock())
			{
				if (!self->active) return;
				const auto elapsed = Time::getMillisecondCounter() - self->lastChange;
				if (elapsed < 300) return self->schedule(300 - (int)elapsed);
				self->pending = false;
				if (auto r = self->map.apply(self->file->getFileDocument()); r.failed())
					DBG(r.getErrorMessage());
			}
		});
	}

	ValueTree root;
	ExternalScriptFile::Ptr file;
	dsl::Compiler::SourceMap map;
	std::vector<dsl::Compiler::CableProbe> probes;
	std::atomic<bool> active { true };
	uint32 lastChange = 0;
	bool pending = false;
	bool debugInstances = false;
	std::map<String, UriLocation> declarations;
};

bool DspNetwork::Holder::readLiveCableProbes(const String& uri, std::vector<LiveCableProbe>& result, String& debugGraph)
{
	// Retirement takes the holder's write lock. Resolve even the network itself inside this scope.
	if (auto lock = SimpleReadWriteLock::ScopedTryReadLock(getNetworkLock()))
	{
		result.clear();
		debugGraph.clear();
		auto* network = getActiveNetwork();
		if (!network || !network->graphSource || !network->graphSource->isEditorChange() ||
		    !network->initialised || !network->exceptionHandler.isOk()) return true;

		if (network->isGraphDebugging()) debugGraph = network->graphSource->file->getFile().getFullPathName();
		for (const auto& entry : network->graphSource->probes)
		{
			if (entry.location.uri != uri) continue;
			auto* node = dynamic_cast<InterpretedNode*>(network->getNodeWithId(entry.nodeId));
			if (!node || !node->isActive(true)) continue;

			auto* object = node->getWrapperType().getWrappedObject().getObjectAsMotherNode();
			if (auto* probe = dynamic_cast<analyse::cable_probe*>(object))
				result.push_back({ entry.placementId, entry.location, probe->getLatestValue() });
		}
		return true;
	}
	return false;
}

bool DspNetwork::isGraphDebugging() const
{
	return graphSource && graphSource->debugInstances && graphSource->active.load();
}

void DspNetwork::stopGraph()
{
	if (graphSource) stopNetwork();
}

void DspNetwork::switchGraphBackend(NodeBase& node, snex::SnexSession& session, bool useInterpreter)
{
	// JavascriptThreadPool has suspended voices. An editor may still own a retired session.
	SimpleReadWriteLock::ScopedWriteLock sl(getConnectionLock());
	if (!isGraphDebugging() || exceptionHandler.networkStopped || !nodes.contains(&node) ||
		session.isUsingInterpreter() == useInterpreter)
		return;

	initialised = false;
	try
	{
		node.connectToRuntimeTarget(false);
		// The editor can retain these bindings even when refresh fails and destroys their storage.
		for (int i = 0; i < node.getNumParameters(); ++i)
		{
			if (auto binding = node.getParameterFromIndex(i)->getDynamicParameter())
			{
				binding->obj = nullptr;
				binding->f = nullptr;
			}
		}
		session.setUseInterpreter(useInterpreter); // Refresh callables, then synchronously rebind parameters.
		if (session.getLastResult().failed())
			exceptionHandler.addCustomError(&node, Error::CompileFail, session.getLastResult().getErrorMessage());

		if (exceptionHandler.canRetryPreparation())
			node.connectToRuntimeTarget(true); // Also supplies the existing external data to the new backend.

		if (exceptionHandler.canRetryPreparation() && currentSpecs)
		{
			prepareGraph(); // Already adjusted for the network's block size and processing rate.
			return;
		}

		if (exceptionHandler.isOk())
			exceptionHandler.addCustomError(&node, Error::InitialisationError, "Missing graph preparation specs");
	}
	catch (const Error& e)
	{
		exceptionHandler.addError(&node, e);
	}
	catch (const String& message)
	{
		exceptionHandler.addCustomError(&node, Error::InitialisationError, message);
	}
	catch (...)
	{
		exceptionHandler.addCustomError(&node, Error::InitialisationError, "Graph backend switch failed");
	}
	stopGraph();
}

void DspNetwork::prepareGraph()
{
	initialised = false;
	auto rootNode = getRootNode();
	try
	{
		if (rootNode && exceptionHandler.canRetryPreparation())
		{
			if (exceptionHandler.isOk()) runPostInitFunctions();
			if (exceptionHandler.canRetryPreparation())
				exceptionHandler.needsRootPrepare = !rootNode->prepareWithDiagnostics(currentSpecs);
			if (exceptionHandler.isOk()) runPostInitFunctions();
			if (exceptionHandler.isOk()) rootNode->reset();
			if (exceptionHandler.isOk())
			{
				initialised = true;
				return;
			}
		}
	}
	catch (const Error& e)
	{
		exceptionHandler.addError(rootNode, e);
	}
	catch (const String& message)
	{
		exceptionHandler.addCustomError(rootNode, Error::InitialisationError, message);
	}
	catch (...)
	{
		exceptionHandler.addCustomError(rootNode, Error::InitialisationError, "Graph preparation failed");
	}
	// A validation failure can recover on reprepare. Do not retire a live graph for it.
	if (!rootNode || !exceptionHandler.canRetryPreparation())
		stopGraph();
}

void DspNetwork::setGraphDebugging(bool enabled)
{
	if (!graphSource || !graphSource->active.load()) return;
	auto jp = dynamic_cast<JavascriptProcessor*>(getParentHolder());
	if (!jp) return;

	// Set the mode for the next F5 without replacing the running graph.
	auto session = jp->getFirstSnexSession(graphSource->file->getFile());
	if (!session || session->getSessionType() != snex::SnexSession::SessionType::ScriptnodeGraph) return;
	session->setUseInterpreter(enabled);
}

UriLocation DspNetwork::getProjectNodeSource(NodeBase* node)
{
	const auto path = node->getValueTree()[PropertyIds::FactoryPath].toString();
	if (!path.startsWith("project.")) return {};
	auto jp = dynamic_cast<JavascriptProcessor*>(getParentHolder());
	if (!jp) return {};

	if (graphSource)
	{
		auto it = graphSource->declarations.find(path);
		if (it != graphSource->declarations.end())
		{
			if (!isGraphDebugging()) return it->second;
			for (auto session : jp->getGraphDebugSessions())
			{
				if (session->node.get() != node) continue;
				auto location = session->getBaseLocation();
				location.charIndex = it->second.charIndex;
				return location;
			}
			return {};
		}
	}

	// A disk SNOB alone has no editable source path. Never guess a source for a DLL node.
	auto backend = dynamic_cast<BackendProcessor*>(getScriptProcessor()->getMainController_());
	auto snobs = backend ? backend->dllManager->getSnobs() : nullptr;
	if (!snobs || std::none_of(snobs->entries.begin(), snobs->entries.end(),
	                         [&](const auto& entry) { return "project." + entry.id == path; }))
		return {};

	for (int i = 0; i < jp->getNumWatchedFiles(); ++i)
	{
		auto file = jp->getWatchedFile(i);
		if (file.hasFileExtension("snex") && "project." + file.getFileNameWithoutExtension() == path)
		{
			if (auto session = jp->getFirstSnexSession(file))
			{
				if (session->getSessionType() != snex::SnexSession::SessionType::Default) continue;
				auto location = session->getBaseLocation();
				location.charIndex = 0;
				return location;
			}
		}
	}
	return {};
}
#endif

struct DspNetwork::Wrapper
{
	API_VOID_METHOD_WRAPPER_1(DspNetwork, processBlock);
	API_VOID_METHOD_WRAPPER_2(DspNetwork, prepareToPlay);
	API_METHOD_WRAPPER_2(DspNetwork, create);
	API_VOID_METHOD_WRAPPER_2(DspNetwork, clear);
	API_METHOD_WRAPPER_1(DspNetwork, get);
	API_METHOD_WRAPPER_1(DspNetwork, createTest);
	API_VOID_METHOD_WRAPPER_1(DspNetwork, setForwardControlsToParameters);
	API_METHOD_WRAPPER_1(DspNetwork, setParameterDataFromJSON);
	API_METHOD_WRAPPER_3(DspNetwork, createAndAdd);
	API_METHOD_WRAPPER_2(DspNetwork, createFromJSON);
	API_METHOD_WRAPPER_0(DspNetwork, undo);
	API_METHOD_WRAPPER_2(DspNetwork, injectAndProbe);
	//API_VOID_METHOD_WRAPPER_0(DspNetwork, disconnectAll);
	//API_VOID_METHOD_WRAPPER_3(DspNetwork, injectAfter);
};

DspNetwork::DspNetwork(hise::ProcessorWithScriptingContent* p, ValueTree data_, bool poly,
                       ExternalDataHolder* dataHolder_
#if USE_BACKEND
                       , dll::SnobCollection::Ptr local
#endif
                       ) :
	ConstScriptingObject(p, 2),
	ControlledObject(p->getMainController_()),
	data(data_),
	isPoly(poly),
	polyHandler(poly),
	faustManager(*this),
#if HISE_INCLUDE_SNEX
	codeManager(*this),
#endif
	parentHolder(dynamic_cast<Holder*>(p)),
	dynamicParameterProperties(*this) 
{
	jassert(data.getType() == PropertyIds::Network);

	auto mc = getMainController();
	tempoSyncer.ppqFunction = [mc](int ts){ return mc->getMasterClock().getPPQPos(ts); };
	tempoSyncer.publicModValue = &networkModValue;

	auto mc_ = p->getMainController_();

	addPostInitFunction([mc_, this]()
	{
		if(auto rm = dynamic_cast<scriptnode::routing::GlobalRoutingManager*>(mc_->getGlobalRoutingManager()))
		{
			tempoSyncer.additionalEventStorage = &rm->additionalEventStorage;
			tempoSyncer.uuidManager = &rm->uuidManager;
			return true;
		}
		
		return false;
	});
	
	polyHandler.setTempoSyncer(&tempoSyncer);
	getScriptProcessor()->getMainController_()->addTempoListener(&tempoSyncer);

	if(!data.hasProperty(PropertyIds::AllowCompilation))
		data.setProperty(PropertyIds::AllowCompilation, false, nullptr);

	if(!data.hasProperty(PropertyIds::AllowPolyphonic))
		data.setProperty(PropertyIds::AllowPolyphonic, isPoly, nullptr);

    if(!data.hasProperty(PropertyIds::CompileChannelAmount))
        data.setProperty(PropertyIds::CompileChannelAmount, 2, nullptr);

	if(!data.hasProperty(PropertyIds::ModulationBlockSize))
		data.setProperty(PropertyIds::ModulationBlockSize, 0, nullptr);
	
	if (!data.hasProperty(PropertyIds::HasTail))
		data.setProperty(PropertyIds::HasTail, true, nullptr);

	if(!data.hasProperty(PropertyIds::SuspendOnSilence))
		data.setProperty(PropertyIds::SuspendOnSilence, false, nullptr);

	hasTailProperty.referTo(data, PropertyIds::HasTail, &um, true);
	canBeSuspendedProperty.referTo(data, PropertyIds::SuspendOnSilence, &um, false);

	if (!data.hasProperty(ExpansionIds::Version))
	{
		data.setProperty(ExpansionIds::Version, "0.0.0", nullptr);
	}

	if (dataHolder_ != nullptr)
		setExternalDataHolder(dataHolder_);
	else
		setExternalDataHolder(dynamic_cast<ExternalDataHolder*>(p));

	ownedFactories.add(new NodeContainerFactory(this));
	ownedFactories.add(new core::Factory(this));
	ownedFactories.add(new math::Factory(this));
	ownedFactories.add(new envelope::Factory(this));
	ownedFactories.add(new routing::Factory(this));
	ownedFactories.add(new analyse::Factory(this));
	ownedFactories.add(new fx::Factory(this));
	ownedFactories.add(new control::Factory(this));
	ownedFactories.add(new dynamics::Factory(this));
	ownedFactories.add(new filters::Factory(this));
	ownedFactories.add(new jdsp::Factory(this));

#if USE_BACKEND
	localSnobs = local;
	if (auto ah = dynamic_cast<Holder*>(p))
	{
		auto mc = getScriptProcessor()->getMainController_();
		if (!mc->isFlakyThreadingAllowed())
		{
			auto backend = dynamic_cast<BackendProcessor*>(mc);
			auto snobs = backend != nullptr ? backend->dllManager->getSnobs() : nullptr;
			ownedFactories.add(new dll::BackendHostFactory(this, ah->projectDll, snobs, localSnobs));
		}
	}

	ownedFactories.add(new TemplateNodeFactory(this));

#else
	if (auto ah = dynamic_cast<Holder*>(p))
		ownedFactories.add(new hise::FrontendHostFactory(this));
#endif

	for (auto nf : ownedFactories)
		nodeFactories.add(nf);

	loader = new DspFactory::LibraryLoader(dynamic_cast<Processor*>(p));

	localCableManager = new routing::local_cable_base::Manager(this);

	setRootNode(createFromValueTree(true, data.getChild(0), true));
	networkParameterHandler.root = getRootNode();

	initialId = getId();

	idGuard.setCallback(getRootNode()->getValueTree(), { PropertyIds::ID }, valuetree::AsyncMode::Asynchronously, BIND_MEMBER_FUNCTION_2(DspNetwork::checkId));

	ADD_API_METHOD_1(processBlock);
	ADD_API_METHOD_2(prepareToPlay);
	ADD_API_METHOD_2(create);
	ADD_API_METHOD_3(createAndAdd);
	ADD_API_METHOD_1(get);
	ADD_API_METHOD_1(setForwardControlsToParameters);
	ADD_API_METHOD_1(setParameterDataFromJSON);
	ADD_API_METHOD_1(createTest);
	ADD_API_METHOD_2(clear);
	ADD_API_METHOD_2(createFromJSON);
	ADD_API_METHOD_0(undo);
	ADD_API_METHOD_2(injectAndProbe);
	//ADD_API_METHOD_0(disconnectAll);
	
	selectionUpdater = new SelectionUpdater(*this);

	setEnableUndoManager(enableUndo);

	exceptionResetter.setTypeToWatch(PropertyIds::Nodes);
	exceptionResetter.setCallback(data, valuetree::AsyncMode::Synchronously, [this](ValueTree v, bool wasAdded)
	{
		if (!wasAdded)
		{
			if (auto n = getNodeForValueTree(v))
				this->getExceptionHandler().removeError(n);
		}
	});
    
    sortListener.setTypeToWatch(PropertyIds::Nodes);
    sortListener.setCallback(data, valuetree::AsyncMode::Synchronously, [this](ValueTree v, bool )
    {
        struct Sorter
        {
            void addRecursive(NodeBase* n)
            {
                newList.add(n);
                
                if(auto c = dynamic_cast<NodeContainer*>(n))
                    newList.addArray(c->getChildNodesRecursive());
            }
            int compareElements(NodeBase* n1, NodeBase* n2) const
            {
                auto i1 = newList.indexOf(n1);
                auto i2 = newList.indexOf(n2);
                
                if(i1 == i2)
                    return 0;
                
                if(i1 < i2)
                    return -1;
                
                return 1;
            }
            
            NodeBase::List newList;
        } sorter;
        
        sorter.newList.ensureStorageAllocated(nodes.size());
        sorter.addRecursive(getRootNode());
        
        nodes.sort(sorter);
    });

	checkIfDeprecated();

	runPostInitFunctions();

	dynamicParameterProperties.init();

	rootParameterListener.setCallback(
		getRootNode()->getParameterTree(), 
		valuetree::AsyncMode::Synchronously,
		VT_BIND_CHILD_LISTENER(updateRootParameters));
}

DspNetwork::~DspNetwork()
{
	disconnectNodes();
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (graphSource) graphSource->active = false;
	graphSource.reset();
#endif
	dynamicParameterProperties.shutdown();

	stopTimer();

	lastInjector = var();
	root = nullptr;
	selectionUpdater = nullptr;
	nodes.clear();
    nodeFactories.clear();
	
	getMainController()->removeTempoListener(&tempoSyncer);
}


void DspNetwork::setNumChannels(int newNumChannels)
{
    if(newNumChannels != currentSpecs.numChannels)
    {
        currentSpecs.numChannels = newNumChannels;
        prepareToPlay(currentSpecs.sampleRate, currentSpecs.blockSize);
    }
}

#ifndef HISE_REGENERATE_SCRIPTNODE_DATABASE
#define HISE_REGENERATE_SCRIPTNODE_DATABASE 0
#endif

void DspNetwork::createAllNodesOnce()
{
	if (cppgen::CustomNodeProperties::isInitialised())
		return;

#if HISE_INCLUDE_SCRIPTNODE_DATABASE
	NodeDatabase database;

	database.setProjectDataFolder(BackendDllManager::getSubFolder(getMainController(), BackendDllManager::FolderSubType::ThirdParty));

#if HISE_REGENERATE_SCRIPTNODE_DATABASE
	auto numUncompressed = database.getNumBytesUncompressed();
#endif
	database.clear();

#endif

	for (auto f : nodeFactories)
	{
		auto isProjectFactory = f->getId() == Identifier("project");
            
		if (isProjectFactory)
			continue;

		MainController::ScopedBadBabysitter sb(getScriptProcessor()->getMainController_());

		for (auto id : f->getModuleList())
		{
			ScopedPointer<NodeBase::Holder> s = new NodeBase::Holder();

			currentNodeHolder = s;
			var n = create(id, id.fromFirstOccurrenceOf(".", false, false));

#if HISE_INCLUDE_SCRIPTNODE_DATABASE
			if(auto node = dynamic_cast<NodeBase*>(n.getObject()))
			{
				NodeDatabase::Item item(node->getValueTree());

				item.nodeTree = node->getValueTree();
				item.description = node->getNodeDescription();

				for(int i = 0; i < node->getNumParameters(); i++)
				{
					auto p = node->getParameterFromIndex(i);

					if(!p->valueNames.isEmpty())
					{
						auto vtc = ValueToTextConverter::createForOptions(p->valueNames);
						p->data.setProperty(PropertyIds::TextToValueConverter, vtc.toString(), nullptr);
					}
				}


				cppgen::CustomNodeProperties::writeAllProperties(item.nodeTree, item.properties);
				//item.properties->setProperty(PropertyIds::OutsideSignalPath, dynamic_cast<InterpretedCableNode*>(node) != nullptr);
				
				database.addItem(id, std::move(item));
			}
#endif

			exceptionHandler.removeError(nullptr);
			currentNodeHolder = nullptr;

			s = nullptr;
		}
	}

	// Project DLL exports need the in-memory properties, but must not rewrite HISE's embedded database.
#if HISE_INCLUDE_SCRIPTNODE_DATABASE && HISE_REGENERATE_SCRIPTNODE_DATABASE
	MemoryOutputStream mos;
	database.writeToStream(mos);
	mos.flush();
	
	if(mos.getDataSize() != numUncompressed)
	{
		zstd::ZDefaultCompressor comp;
		juce::MemoryBlock compressed;
		comp.compress(mos.getMemoryBlock(), compressed);

		using namespace snex::cppgen;

		
		

		auto hisePath = File(GET_HISE_SETTING(getMainController()->getMainSynthChain(), HiseSettings::Compiler::HisePath).toString());

		

		{
			auto headerFile = hisePath.getChildFile("hi_dsp_library/dsp_library/ScriptnodeDataBase.h");
			Base header(Base::OutputType::AddTabs);
			header << "#pragma once";

			Namespace nh(header, "ScriptnodeDataBase", false);
			
			String hl1;
			
			hl1 << "static constexpr int scriptnode_database_datSize = " << String(compressed.getSize()) << ";";
			String hl2;
			
			hl2 << "extern const char* scriptnode_database_dat;";

			header << hl1;
			header << hl2;

			nh.flushIfNot();

			auto hc = header.toString();
			headerFile.replaceWithText(hc);
		}

		{
			auto classname = "ScriptnodeDataBase";
			auto name = "scriptnode_database_dat";
			
			
			MemoryOutputStream cppStream;

			static int tempNum = 0;

			cppStream << "#include " << String("ScriptnodeDataBase.h").quoted() << "\r\n";

			cppStream << "static const unsigned char temp" << ++tempNum << "[] = {";

			size_t i = 0;
			const uint8* const data = (const uint8*)compressed.getData();

			while (i < compressed.getSize() - 1)
			{
				if ((i % 40) != 39)
					cppStream << (int)data[i] << ",";
				else
					cppStream << (int)data[i] << ",\r\n  ";

				++i;
			}

			cppStream << (int)data[i] << ",0,0};\r\n";

			cppStream << "const char* " << classname << "::" << name
				<< " = (const char*) temp" << tempNum << ";\r\n\r\n";

			cppStream.flush();

			auto bc = cppStream.toString();

			DBG(bc);

			auto bodyFile = hisePath.getChildFile("hi_dsp_library/dsp_library/ScriptnodeDataBase.cpp");
			bodyFile.replaceWithText(bc);
		}

	}
	
#endif


#if USE_BACKEND

	// First create all properties of the third party node from the node_properties.json file
	BackendDllManager::initialiseThirdPartyProperties(getScriptProcessor()->getMainController_());

    // Now check whether the compiled nodes should be rendered with a template
    // argument for their voice count
    auto fileList = BackendDllManager::getNetworkFiles(getScriptProcessor()->getMainController_(), true);
    
#if HISE_INCLUDE_SCRIPTNODE_DATABASE
	std::map<String, NodeDatabase::Item> projectItems;
#endif

    for(auto f: fileList)
    {
        using namespace snex::cppgen;
        
        if(auto xml = XmlDocument::parse(f))
        {
            auto v = ValueTree::fromXml(*xml);
            auto id = f.getFileNameWithoutExtension();

            auto isPoly = ValueTreeIterator::forEach(v, [](ValueTree& v)
            {
                if(v.getType() == PropertyIds::Node)
                {
                    if(CustomNodeProperties::nodeHasProperty(v, PropertyIds::IsPolyphonic))
                    {
                        return true;
                    }
                }
                
                return false;
            });

            if(isPoly)
            {
                CustomNodeProperties::addNodeIdManually(id, PropertyIds::IsPolyphonic);
            }

#if HISE_INCLUDE_SCRIPTNODE_DATABASE
			scriptnode::NodeDatabase::Item pi;
			pi.nodeTree = v;
			pi.properties = new DynamicObject();
			pi.description = "Custom node";
			cppgen::CustomNodeProperties::writeAllProperties(id, pi.properties);
			projectItems[id] = pi;		
#endif
        }
    }
    
#if HISE_INCLUDE_SCRIPTNODE_DATABASE
	{
		auto datFile = BackendDllManager::getSubFolder(getMainController(), BackendDllManager::FolderSubType::ThirdParty);
		database.writeProjectData(projectItems, datFile);
	}
#endif
	
    
#endif
    
	cppgen::CustomNodeProperties::setInitialised(true);
}

NodeBase* DspNetwork::getNodeForValueTree(const ValueTree& v, bool createIfDoesntExist)
{
	if (!v.isValid())
		return {};

	auto& nodeListToUse = currentNodeHolder != nullptr ? currentNodeHolder->nodes : nodes;

	for (auto n : nodeListToUse)
	{
		if (n->getValueTree() == v)
			return n;
	}

	if (currentNodeHolder != nullptr && createIfDoesntExist)
		return createFromValueTree(isPolyphonic(), v, true);

	return nullptr;
}

NodeBase::List DspNetwork::getListOfUnconnectedNodes() const
{
	NodeBase::List unconnectedNodes;
	unconnectedNodes.ensureStorageAllocated(nodes.size());

	for (auto n : nodes)
	{
		if (!n->isActive(false))
			unconnectedNodes.add(n);
	}

	return unconnectedNodes;
}


juce::ValueTree DspNetwork::getListOfAvailableModulesAsTree() const
{
	ValueTree v(PropertyIds::Nodes);

	for (auto nf : nodeFactories)
	{
		auto list = nf->getModuleList();

		ValueTree f("Factory");
		f.setProperty(PropertyIds::ID, nf->getId().toString(), nullptr);

		for (auto l : list)
		{
			ValueTree n(PropertyIds::Node);
			n.setProperty(PropertyIds::FactoryPath, f[PropertyIds::ID].toString(), nullptr);
			n.setProperty(PropertyIds::ID, l, nullptr);
			f.addChild(n, -1, nullptr);
		}

		v.addChild(f, -1, nullptr);
	}

	return v;
}

juce::StringArray DspNetwork::getListOfAllAvailableModuleIds() const
{
	StringArray sa;

	for (auto nf : nodeFactories)
	{
		nf->setNetworkToUse(const_cast<DspNetwork*>(this));
		sa.addArray(nf->getModuleList());
	}

	return sa;
}


juce::StringArray DspNetwork::getListOfUsedNodeIds() const
{
	StringArray sa;

	for (auto n : nodes)
	{
		if (isInSignalPath(n))
			sa.add(n->getId());
	}

	return sa;
}

juce::StringArray DspNetwork::getListOfLocalCableIds() const
{
	return routing::local_cable_base::Helpers::getListOfLocalVariableNames(getValueTree());
}

juce::StringArray DspNetwork::getListOfUnusedNodeIds() const
{
	auto list = getListOfUnconnectedNodes();

	StringArray sa;

	for (auto l : list)
		sa.add(l->getId());

	return sa;
}

juce::StringArray DspNetwork::getFactoryList() const
{
	StringArray sa;

	for (auto nf : nodeFactories)
	{
		if (nf->getModuleList().isEmpty())
			continue;

		sa.add(nf->getId().toString());
	}
		

	return sa;
}

var DspNetwork::getAssignedValue(int index) const
{
	return var(nodes[index].get());
}

int DspNetwork::getCachedIndex(const var& indexExpression) const
{
	if (indexExpression.isString())
	{
		for (int i = 0; i < nodes.size(); i++)
		{
			if (nodes[i]->getId() == indexExpression.toString())
				return i;
		}
	}

	return (int)indexExpression;
}


scriptnode::NodeBase::Holder* DspNetwork::getCurrentHolder() const
{
	if (currentNodeHolder != nullptr)
		return currentNodeHolder.get();


	return const_cast<DspNetwork*>(this);
}

void DspNetwork::registerOwnedFactory(NodeFactory* ownedFactory)
{
	ownedFactories.add(ownedFactory);
	nodeFactories.addIfNotAlreadyThere(ownedFactory);
}

void DspNetwork::onDllReload(const std::pair<dll::ProjectDll*, dll::ProjectDll*>& update)
{
#if USE_BACKEND
	SimpleReadWriteLock::ScopedWriteLock sl(getConnectionLock());

	// Keep the previous factory alive if a newly loaded DLL would replace an embedded node.
	if (localSnobs != nullptr)
	{
		auto error = dll::ProjectNodeFactory(update.second, nullptr, localSnobs).getInitError();
		if (error.isNotEmpty())
		{
			getScriptProcessor()->getMainController_()->writeToConsole(error, 1, nullptr);
			return;
		}
	}

	ScopedPointer<NodeFactory> toBeDeleted;

	for(auto f: ownedFactories)
	{
		if(dynamic_cast<dll::BackendHostFactory*>(f) != nullptr)
		{
			toBeDeleted = f;
			ownedFactories.removeObject(f, false);
			break;
		}
	}

	if (toBeDeleted == nullptr)
		return;

	nodeFactories.removeAllInstancesOf(toBeDeleted.get());
	auto backend = dynamic_cast<BackendProcessor*>(getScriptProcessor()->getMainController_());
	auto snobs = backend != nullptr ? backend->dllManager->getSnobs() : nullptr;
	auto replacement = new dll::BackendHostFactory(this, update.second, snobs, localSnobs);
	ownedFactories.add(replacement);
	nodeFactories.add(replacement);

	for (auto n : nodes)
	{
		if (auto nwfc = dynamic_cast<NodeWithFactoryConnection*>(n))
			nwfc->reloadFromDll(&replacement->projectFactory);
	}

	toBeDeleted = nullptr;
#endif
}

NodeBase::List DspNetwork::getListOfNodesWithPath(const NamespacedIdentifier& id, bool includeUnusedNodes)
{
	NodeBase::List list;

	for (auto n : nodes)
	{
		auto path = n->getPath();

		if ((includeUnusedNodes || isInSignalPath(n)) && path == id)
			list.add(n);
	}

	return list;
}

void DspNetwork::disconnectNodes()
{
	for (auto node : nodes)
		node->connectToRuntimeTarget(false);
}

void DspNetwork::stopNetwork()
{
	exceptionHandler.networkStopped = true;
	initialised = false;
	disconnectNodes();
}

void DspNetwork::reset()
{
	SimpleReadWriteLock::ScopedWriteLock sl(getConnectionLock());
	if (!exceptionHandler.isOk()) return;

	if (auto rn = getRootNode())
		rn->reset();
}

void DspNetwork::handleHiseEvent(HiseEvent& e)
{
	if (!exceptionHandler.isOk()) return;
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (graphSource && !initialised) return;
#endif
	getRootNode()->handleHiseEvent(e);
}

void DspNetwork::process(AudioSampleBuffer& b, HiseEventBuffer* e)
{
	ProcessDataDyn d(b.getArrayOfWritePointers(), b.getNumSamples(), b.getNumChannels());
	d.setEventBuffer(*e);
	process(d);
}

void DspNetwork::process(ProcessDataDyn& data)
{
    TRACE_DSP();
    
    if(!isInitialised())
        return;

	if (auto s = SimpleReadWriteLock::ScopedTryReadLock(getConnectionLock()))
	{
		if (exceptionHandler.isOk())
			getRootNode()->process(data);
	}
}

bool DspNetwork::hasTail() const
{
	return hasTailProperty.get();
}

bool DspNetwork::isSuspendedOnSilence() const
{
	return canBeSuspendedProperty.get();
}

bool DspNetwork::handleModulation(double& v)
{
	return networkModValue.getChangedValue(v);
}

juce::Identifier DspNetwork::getParameterIdentifier(int parameterIndex)
{
	return getRootNode()->getParameterFromIndex(parameterIndex)->getId();
}

void DspNetwork::setForwardControlsToParameters(bool shouldForward)
{
	checkValid();

	forwardControls = shouldForward;
}

void DspNetwork::prepareToPlay(double sampleRate, double blockSize)
{
	if (exceptionHandler.networkStopped) return;
	// A failed factory placeholder has no implementation to prepare, so it cannot recover that way.
	if (exceptionHandler.hasFailedProjectNode())
	{
		stopNetwork();
		return;
	}
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (!graphSource)
#endif
		runPostInitFunctions();

	if (sampleRate > 0.0)
	{
		SimpleReadWriteLock::ScopedWriteLock sl(getConnectionLock(), isInitialised());

		blockSize = dynamicParameterProperties.data.getBlockSize(blockSize);

		try
		{
			originalSampleRate = sampleRate;

			currentSpecs.sampleRate = sampleRate;
			currentSpecs.blockSize = (int)blockSize;

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (graphSource)
			{
				currentSpecs.voiceIndex = getPolyHandler();
				if (currentSpecs.numChannels > 0) prepareGraph();
				else initialised = false;
				return;
			}
#endif
            if(currentSpecs.numChannels == 0)
                return;
            
			if (auto rootNode = getRootNode())
			{
				currentSpecs.voiceIndex = getPolyHandler();

				exceptionHandler.needsRootPrepare = !rootNode->prepareWithDiagnostics(currentSpecs);
				if (exceptionHandler.hasFailedProjectNode())
				{
					stopNetwork();
					return;
				}
				if (!exceptionHandler.isOk())
				{
					initialised = false;
					return;
				}
				runPostInitFunctions();
				if (!exceptionHandler.isOk())
					return;
				rootNode->reset();
			}
            
            initialised = true;
		}
		catch (String& )
		{
			jassertfalse;
		}
	}
}

void DspNetwork::processBlock(var pData)
{
	if (auto ar = pData.getArray())
	{
		int numChannelsToUse = ar->size();
		int numSamplesToUse = 0;

		int index = 0;

		for (const auto& v : *ar)
		{
			if (auto bf = v.getBuffer())
			{
				int thisSamples = bf->buffer.getNumSamples();

				if (numSamplesToUse == 0)
					numSamplesToUse = thisSamples;
				else if (numSamplesToUse != thisSamples)
					reportScriptError("Buffer mismatch");

				currentData[index++] = bf->buffer.getWritePointer(0);
			}
		}

		ProcessDataDyn d(currentData, numSamplesToUse, numChannelsToUse);

		process(d);
	}
}


var DspNetwork::create(String path, String id)
{
	checkValid();

	var existing = get(id);

	if (auto existingNode = dynamic_cast<NodeBase*>(existing.getObject()))
		return var(existingNode);

	ValueTree newNodeData(PropertyIds::Node);

	if (id.isEmpty())
	{
		String nameToUse = path.contains(".") ? path.fromFirstOccurrenceOf(".", false, false) : path;
		StringArray unused;
		id = getNonExistentId(nameToUse, unused);
	}

	newNodeData.setProperty(PropertyIds::ID, id, nullptr);
	newNodeData.setProperty(PropertyIds::FactoryPath, path, nullptr);

	NodeBase::Ptr newNode = createFromValueTree(isPoly, newNodeData);

	return var(newNode);
}

juce::var DspNetwork::createAndAdd(String path, String id, var parent)
{
	if (id.isEmpty())
	{
		StringArray unused;
		id = getNonExistentId(path.fromFirstOccurrenceOf(".", false, false), unused);
	}

	auto node = create(path, id);

	if (auto n = dynamic_cast<NodeBase*>(node.getObject()))
	{
		n->setParent(parent, -1);
	}

	return node;
}

var DspNetwork::createFromJSON(var jsonData, var parent)
{
	if (auto obj = jsonData.getDynamicObject())
	{
		auto path = obj->getProperty(PropertyIds::FactoryPath).toString();
		auto id = obj->getProperty(PropertyIds::ID).toString();

		auto node = createAndAdd(path, id, parent);

		if (dynamic_cast<NodeBase*>(node.getObject()) == nullptr)
			return var();

		if (obj->hasProperty(PropertyIds::Nodes))
		{
			auto a = obj->getProperty(PropertyIds::Nodes).getArray();

			for (auto c : *a)
			{
				auto ok = createFromJSON(c, node);
				
				if (!ok.isObject())
					return var();
			}
		}

		return node;
	}

	return false;
}

var DspNetwork::get(var idOrNode) const
{
	checkValid();

	if(auto n = dynamic_cast<NodeBase*>(idOrNode.getObject()))
		return idOrNode;

	auto id = idOrNode.toString();

	if (id.isEmpty())
		return {};

	if (id == getId())
		return var(getRootNode());

	auto& listToUse = currentNodeHolder != nullptr ? currentNodeHolder->nodes : nodes;

	for (auto n : listToUse)
	{
		if (n->getId() == id)
			return var(n);
	}
	
	return {};
}

void DspNetwork::clear(bool removeNodesFromSignalChain, bool removeUnusedNodes)
{
	if (removeNodesFromSignalChain)
	{
		getRootNode()->getValueTree().getChildWithName(PropertyIds::Nodes).removeAllChildren(getUndoManager());
		getRootNode()->getParameterTree().removeAllChildren(getUndoManager());
	}
	
	if (removeUnusedNodes)
	{
		for (int i = 0; i < nodes.size(); i++)
		{
			if (!nodes[i]->isActive(true))
			{
				MessageManagerLock mm;
				deleteIfUnused(nodes[i]->getId());
				i--;
			}
		}

		// Also clear out all filter objects as they might hang on to dangling nodes.
		if(auto h = dynamic_cast<ExternalDataHolder*>(getScriptProcessor()))
		{
			h->garbageCollectFilterCoefficients();
		}
	}
}

bool DspNetwork::undo()
{
	return getUndoManager(true)->undo();
}

void DspNetwork::checkValid() const
{
	if (parentHolder == nullptr)
		reportScriptError("Parent of DSP Network is deleted");
}

bool DspNetwork::isBeingDebugged() const
{
	return parentHolder->getDebuggedNetwork() == this;
}

var DspNetwork::createTest(var testData)
{
#if USE_BACKEND
	if (auto obj = testData.getDynamicObject())
	{
		obj->setProperty(PropertyIds::NodeId, getId());
		return new ScriptNetworkTest(this, testData);
	}
#endif

	return var();
}



bool DspNetwork::deleteIfUnused(String id)
{
	for (auto n : nodes)
	{
		if (n->getId() == id)
		{
			if (!isInSignalPath(n))
			{
				n->connectToRuntimeTarget(false);
				nodes.removeObject(n);
				return true;
			}
		}
	}

	return false;
}

bool DspNetwork::setParameterDataFromJSON(var jsonData)
{
	auto ok = false;

	if (auto dyn = jsonData.getDynamicObject())
	{
		for (auto n : dyn->getProperties())
		{
			auto nId = n.name.toString().upToFirstOccurrenceOf(".", false, false);
			auto pId = n.name.toString().fromFirstOccurrenceOf(".", false, false);

			auto value = (double)n.value;

			if (nId.isNotEmpty() && pId.isNotEmpty())
			{
				if (auto node = getNodeWithId(nId))
				{
					if (auto p = node->getParameterFromName(pId))
					{
						p->data.setProperty(PropertyIds::Value, value, getUndoManager());
						p->isProbed = true;
						ok = true;
					}
				}
			}
		}
	}

	return true;
}

bool DspNetwork::injectAndProbe(const var& injectData, const var& reportCallback)
{
#if USE_BACKEND
	using IC = NodeContainer::InjectChecker;

	ReferenceCountedObjectPtr<IC> ptr, keepAlive;

	ptr = new IC(this, injectData, reportCallback);

	if (auto existing = dynamic_cast<IC*>(lastInjector.getObject()))
		keepAlive = existing;

	if (ptr->injectOk.wasOk())
		lastInjector = ptr.get();
	
	if (keepAlive != nullptr)
	{
		MessageManager::callAsync([keepAlive]()
		{
			keepAlive->cleanup();
		});
	}

	auto ok = ptr->injectOk.wasOk();

	if (!ok)
		reportScriptError(ptr->injectOk.getErrorMessage());

	return ok;
#else
	return false;
#endif
}

juce::Array<Parameter*> DspNetwork::getListOfProbedParameters()
{
	Array<Parameter*> list;

	auto l = getListOfNodesWithType<NodeBase>(false);

	for (auto node : l)
	{
		for(auto p: NodeBase::ParameterIterator(*node))
		{
			if (p->isProbed)
				list.add(p);
		}
	}

	return list;
}

NodeBase* DspNetwork::createFromValueTree(bool createPolyIfAvailable, ValueTree d, bool forceCreate)
{
	auto id = d[PropertyIds::ID].toString();

	if (!isPolyphonic())
		createPolyIfAvailable = false;

	auto existing = forceCreate ? var() : get(id);

	if (existing.isObject())
		return dynamic_cast<NodeBase*>(existing.getObject());

	auto childNodes = d.getChildWithName(PropertyIds::Nodes);

	for (auto c : childNodes)
	{
		auto n = createFromValueTree(createPolyIfAvailable, c, forceCreate);

		if (n == nullptr)
		{
			String errorMessage;
			errorMessage << "Error at node `" << id << "`:  \n> ";
			errorMessage << "Can't create node with factory path `" << d[PropertyIds::FactoryPath].toString() << "`";

			if (MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
			{
				PresetHandler::showMessageWindow("Error", errorMessage, PresetHandler::IconType::Error);
			}
		}

		if (currentNodeHolder != nullptr)
		{
			currentNodeHolder->nodes.addIfNotAlreadyThere(n);
		}
			
	}

	NodeBase::Ptr newNode;

	for (auto nf : nodeFactories)
	{
        if(nf == nullptr)
        {
            jassertfalse;
            continue;
        }
        
		nf->setNetworkToUse(this);
		newNode = nf->createNode(d, createPolyIfAvailable);

		if (newNode != nullptr)
		{
			if (originalSampleRate > 0.0)
				newNode->prepareWithDiagnostics(currentSpecs);

			if (currentNodeHolder == nullptr)
			{
				StringArray sa;
				auto newId = getNonExistentId(id, sa);
				newNode->setValueTreeProperty(PropertyIds::ID, newId);
				nodes.addIfNotAlreadyThere(newNode);
			}
			else
				currentNodeHolder->nodes.addIfNotAlreadyThere(newNode);
			
			return newNode.get();
		}
	}

	return nullptr;
}


Component* DspNetwork::createLocalCableListItem(const String& id) const
{
	return new routing::local_cable_base::ListItem(const_cast<DspNetwork*>(this), id);
}

bool DspNetwork::isInSignalPath(NodeBase* b) const
{
	if (getRootNode() == nullptr)
		return false;

	if (b == nullptr)
		return false;

	if (b == getRootNode())
		return true;

	return b->getValueTree().isAChildOf(getRootNode()->getValueTree());
}


bool DspNetwork::isForwardingControlsToParameters() const
{
	return forwardControls;
}

bool DspNetwork::checkAllowCompilationFlag(NodeBase* n, bool requiredValue)
{
	getExceptionHandler().removeError(n, Error::IllegalNoCompilation);
	getExceptionHandler().removeError(n, Error::IllegalCompilation);

	auto value = (bool)getValueTree()[PropertyIds::AllowCompilation];

	if(value != requiredValue)
	{
		Error e;
		e.error = requiredValue ? Error::IllegalNoCompilation : Error::IllegalCompilation;
		getExceptionHandler().addError(n, e);
	}

	return value == requiredValue;
}

scriptnode::NodeBase* DspNetwork::getNodeWithId(const String& id) const
{
	return dynamic_cast<NodeBase*>(get(id).getObject());
}

void DspNetwork::checkIfDeprecated()
{
#if USE_BACKEND
	using namespace cppgen;

	valuetree::Helpers::forEach(getValueTree(), [&](ValueTree v)
	{
		DeprecationChecker d(this, v);
		return d.notOk;
	});
#endif
}

Result DspNetwork::checkBeforeCompilation()
{
#if USE_BACKEND
	for (auto id : getListOfUsedNodeIds())
	{
		auto mustBeWrapped = NodeComponent::PopupHelpers::isWrappable(getNodeWithId(id)) == 2;

		if (mustBeWrapped)
			return Result::fail(id + " needs to be wrapped into a compileable DSP network.  \n> If you've already compiled the network try using a Hardcoded module instead of `" + dynamic_cast<Processor*>(getScriptProcessor())->getId() + "` to avoid the scriptnode module overhead.");
	}
#endif

	return Result::ok();
}

void DspNetwork::deselect(NodeBase* node)
{
	selection.deselect(node);
}

void DspNetwork::addToSelection(NodeBase* node, ModifierKeys mods)
{
	auto pNode = node->getParentNode();

	while (mods.isAnyModifierKeyDown() && pNode != nullptr)
	{
		if (isSelected(pNode))
			return;

		pNode = pNode->getParentNode();
	}

    if(selection.getSelectedItem(0) == node && selection.getNumSelected() == 1)
        selection.deselectAll();
    else
        selection.addToSelectionBasedOnModifiers(node, mods);
}


juce::Image DspNetwork::createScreenshot(Component* root, float scaleFactor)
{
	Image img;

#if USE_BACKEND
	jassert(MessageManager::getInstance()->isThisTheMessageThread());

	Component::callRecursive<scriptnode::DspNetworkGraph>(root, [&](scriptnode::DspNetworkGraph* ng)
	{
		img = ng->createComponentSnapshot(ng->getLocalBounds(), true, scaleFactor);
		return true;
	});
#endif

	return img;
}

void DspNetwork::zoomToSelection(Component* c)
{
    using ButtonBase = DspNetworkGraph::ActionButton;
    
    Component::callRecursive<ButtonBase>(c->getTopLevelComponent(), [](ButtonBase* b)
    {
        if(b->getName() == "foldunselected")
        {
            auto g = b->findParentComponentOfClass<WrapperWithMenuBarBase>()->canvas.getContent<DspNetworkGraph>();
            
            jassert(g != nullptr);
            
            b->actionFunction(*g);
            return true;
        }
        
        return false;
    });
}

void DspNetwork::fillSnexObjects(StringArray& indexList)
{
#if USE_BACKEND
	for (auto so : getSnexObjects())
	{
		indexList.add("SNEX Node: " + so->getId());
	}
#endif
}

bool DspNetwork::updateIdsInValueTree(ValueTree& v, StringArray& usedIds)
{
	auto oldId = v[PropertyIds::ID].toString();
	auto newId = getNonExistentId(oldId, usedIds);

	if (oldId != newId)
		v.setProperty(PropertyIds::ID, newId, getUndoManager());

	auto nodeTree = v.getChildWithName(PropertyIds::Nodes);

	for (auto n : nodeTree)
	{
		updateIdsInValueTree(n, usedIds);
	}

	return true;
}


void DspNetwork::setSignalDisplayEnabled(bool shouldBeEnabled)
{
	signalDisplayEnabled = shouldBeEnabled;
}

juce::String DspNetwork::getNonExistentId(String id, StringArray& usedIds) const
{
	if (getRootNode() == nullptr)
	{
		usedIds.add(id);
		return id;
	}

	if (!get(id).isObject())
		return id;

	int trailingIndex = id.getTrailingIntValue();

	auto idWithoutNumber = trailingIndex == 0 ? id : id.upToLastOccurrenceOf(String(trailingIndex), false, false);

	trailingIndex++;

	id = idWithoutNumber + String(trailingIndex);

	var existingNode = get(id);

	while (existingNode.isObject() || usedIds.contains(id))
	{
		trailingIndex++;
		id = idWithoutNumber + String(trailingIndex);
		existingNode = get(id);
	}

	usedIds.add(id);

	return id;
}

void DspNetwork::checkId(const Identifier& id, const var& newValue)
{
	auto newId = newValue.toString();

	auto ok = newId == initialId;

	if (ok)
		getExceptionHandler().removeError(getRootNode(), scriptnode::Error::RootIdMismatch);
	else
	{
		Error e;
		e.error = Error::RootIdMismatch;
		getExceptionHandler().addError(getRootNode(), e, "ID mismatch between DSP network file and root container.  \n> Rename the root container back to `" + initialId + "` in order to clear this error.");
	}
}

void DspNetwork::updateRootParameters(const ValueTree& v, bool wasAdded)
{
	if(getParentHolder()->getActiveNetwork() == this)
	{
		if(auto p = dynamic_cast<Processor*>(getScriptProcessor()))
			p->updateParameterSlots();
	}
}

juce::ValueTree DspNetwork::cloneValueTreeWithNewIds(const ValueTree& treeToClone, Array<IdChange>& changes, bool changeIds)
{
	auto c = treeToClone.createCopy();

	valuetree::Helpers::forEach(c, [](ValueTree& v)
	{
		if (v[PropertyIds::Automated])
			v.removeProperty(PropertyIds::Automated, nullptr);

		if (v[PropertyIds::AutomatedExternal])
			v.removeProperty(PropertyIds::AutomatedExternal, nullptr);
		

		return false;
	});

	StringArray sa;
	for (auto n : nodes)
		sa.add(n->getId());

	// Also add the new IDs from the changes
	for(const auto& c: changes)
		sa.add(c.newId);

	auto saRef = &sa;
	auto changeRef = &changes;

	auto setNewId = [changeRef, saRef, this](ValueTree& v)
	{
		if (v.hasType(PropertyIds::Node))
		{
			auto thisId = v[PropertyIds::ID].toString();

			if (this->get(thisId))
			{
				auto newId = this->getNonExistentId(thisId, *saRef);
				changeRef->add({ thisId, newId });
				v.setProperty(PropertyIds::ID, newId, nullptr);
			}
		}

		return false;
	};

	valuetree::Helpers::forEach(c, setNewId);

    if(changeIds)
    {
        for (auto& ch : changes)
            changeNodeId(c, ch.oldId, ch.newId, nullptr);
    }
	

	return c;
}

void DspNetwork::setEnableUndoManager(bool shouldBeEnabled)
{
	enableUndo = shouldBeEnabled;
	if (enableUndo)
	{
		startTimer(1500);
	}
	else
		stopTimer();
}

void DspNetwork::changeNodeId(ValueTree& c, const String& oldId, const String& newId, UndoManager* undoManager)
{
	auto updateConnection = [oldId, newId, undoManager](ValueTree& v)
	{
		if (v.hasType(PropertyIds::Connection) ||
			v.hasType(PropertyIds::ModulationTarget) ||
			v.hasType(PropertyIds::SwitchTarget))
		{
			auto nId = v[PropertyIds::NodeId].toString();

			if (nId == oldId)
			{
				v.setProperty(PropertyIds::NodeId, newId, undoManager);
			}
		}

		return false;
	};

	valuetree::Helpers::forEach(c, updateConnection);

	auto updateSendConnection = [oldId, newId, undoManager](ValueTree& v)
	{
		if (v.hasType(PropertyIds::Property) &&
			v[PropertyIds::ID].toString() == PropertyIds::Connection.toString())
		{
			auto oldValue = v[PropertyIds::Value].toString();

			if (oldValue == oldId)
			{
				v.setProperty(PropertyIds::Value, newId, undoManager);
			}
		}

		return false;
	};

	valuetree::Helpers::forEach(c, updateSendConnection);
}

UndoManager* DspNetwork::getUndoManager(bool returnIfPending)
{ 
	if (!enableUndo)
		return nullptr;

	if (!returnIfPending && um.isPerformingUndoRedo())
		return nullptr;
	else
		return &um;
}


hise::ScriptParameterHandler* DspNetwork::getCurrentParameterHandler()
{
	return &networkParameterHandler;
}

PolyHandler* DspNetwork::getPolyHandler()
{
	return &polyHandler;
}

const PolyHandler* DspNetwork::getPolyHandler() const
{
	return &polyHandler;
}

void DspNetwork::runPostInitFunctions()
{
	for (int i = 0; i < postInitFunctions.size(); i++)
	{
		if (postInitFunctions[i]())
			postInitFunctions.remove(i--);
	}
}

void DspNetwork::initKeyPresses(Component* root)
{
	using namespace ScriptnodeShortcuts;
	String cat = "Scriptnode";

	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_deselect_all, "Deselect all nodes", KeyPress(KeyPress::escapeKey));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_duplicate, "Duplicate nodes", KeyPress('d', ModifierKeys::commandModifier, 'd'));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_new_node, "Create Node", KeyPress('n'));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_fold, "Fold selected nodes", KeyPress('f'));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_add_bookmark, "Add selection bookmark", KeyPress(KeyPress::F11Key, ModifierKeys::commandModifier, 0));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_zoom_reset, "Show all nodes", KeyPress(KeyPress::F11Key, ModifierKeys::shiftModifier, 0));

	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_zoom_fit, "Fold unselected nodes", KeyPress(KeyPress::F11Key));

	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_edit_property, "Edit Node properties", KeyPress('p'));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_toggle_bypass, "Toggle Bypass", KeyPress('q'));
	TopLevelWindowWithKeyMappings::addShortcut(root, cat, sn_toggle_cables, "Show cables", KeyPress('c'));
}

DspNetwork::Holder::Holder()
{
	JUCE_ASSERT_MESSAGE_MANAGER_EXISTS;

	SimpleRingBuffer::Ptr rb = new SimpleRingBuffer();

	rb->registerPropertyObject<scriptnode::OscillatorDisplayProvider::OscillatorDisplayObject>();
}

DspNetwork::Holder::~Holder()
{}

bool DspNetwork::Holder::isPolyphonic() const
{ return false; }

void DspNetwork::Holder::clearAllNetworks()
{
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	failedGraphIds.clear();
	if (auto jp = dynamic_cast<JavascriptProcessor*>(this))
	{
		jp->clearGraphDebugSessions();
		jp->clearGraphLibraryWatches();
	}
#endif
	ReferenceCountedArray<DspNetwork> oldNetworks;

	{
		SimpleReadWriteLock::ScopedWriteLock l(getNetworkLock());
		std::swap(networks, oldNetworks);
		for (auto* network : oldNetworks)
		{
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (network->graphSource) network->graphSource->active = false;
#endif
			// External script and editor references can keep any placement alive.
			network->stopNetwork();
		}
		activeNetwork = nullptr;
		debuggedNetwork = nullptr;
	}
}

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
void DspNetwork::Holder::stopGraphsForRetry()
{
	for (auto* network : networks)
		if (network->hasGraphSource()) network->stopGraph();
}

hise::UriError DspNetwork::Holder::recompileGraphs()
{
	auto status = UriError::ok();
	auto* jp = dynamic_cast<JavascriptProcessor*>(this);
	if (jp == nullptr || (networks.isEmpty() && failedGraphIds.isEmpty())) return status;

	const auto sources = BackendDllManager::getNetworkSources(dynamic_cast<Processor*>(this)->getMainController());
	StringArray ids;
	ids.swapWith(failedGraphIds);
	auto* active = getActiveNetwork();
	auto* debugged = getDebuggedNetwork();
	// Keep the failed active graph first so a retry cannot select an unrelated sibling.
	String activeId;
	if (active != nullptr) activeId = active->getId();
	else if (debugged == nullptr && !ids.isEmpty()) activeId = ids[0];
	const auto debuggedId = debugged != nullptr ? debugged->getId() : String();

	// File discovery alone never invalidates an embedded or XML network.
	ReferenceCountedArray<DspNetwork> retired;
	for (auto* network : networks)
	{
		if (!network->hasGraphSource()) continue;
		const auto source = sources.find(network->getId());
		if (source == sources.end() || source->second.snex == File()) continue;
		ids.addIfNotAlreadyThere(network->getId());
		retired.add(network);
	}
	if (ids.isEmpty()) return status;

	for (auto* session : jp->getGraphDebugSessions())
		if (auto node = session->node.get())
			if (retired.contains(node->getRootNetwork())) jp->removeGraphDebugSession(session);

	{
		SimpleReadWriteLock::ScopedWriteLock sl(getNetworkLock());
		for (auto* network : retired)
		{
			if (network == active) activeNetwork = nullptr;
			if (network == debugged) debuggedNetwork = nullptr;
			network->graphSource->active = false;
			network->stopNetwork();
			networks.removeObject(network);
		}
	}

	// getOrCreate selects its result. Restore the original selection before running onInit.
	for (const auto& id : ids)
	{
		const auto source = sources.find(id);
		if (source == sources.end() || source->second.snex == File())
		{
			failedGraphIds.addIfNotAlreadyThere(id);
			if (status.wasOk()) status = UriError::fail("Missing SNEX graph: " + id);
			continue;
		}

		auto* graph = getOrCreate(id);
		if (status.failed() || (graph && graph->getExceptionHandler().isOk())) continue;
		// A dropdown graph can fail without an onInit call to propagate its diagnostic.
		status = UriError::fail("Cannot compile SNEX graph: " + id);
		status.uri = source->second.snex.getFullPathName();
		if (auto session = jp->getFirstSnexSession(source->second.snex))
		{
			for (const auto& issue : session->errorProvider.getErrorList(UriError::Compilation))
			{
				if (issue.first.errorType != UriError::Error) continue;
				status = issue.first;
				break;
			}
		}
	}
	if (failedGraphIds.contains(activeId))
	{
		failedGraphIds.removeString(activeId);
		failedGraphIds.insert(0, activeId);
	}
	if (activeId.isNotEmpty() || debuggedId.isNotEmpty())
	{
		DspNetwork* selected = nullptr;
		for (auto* network : networks)
		{
			if (network->getId() == activeId) selected = network;
			if (network->getId() == debuggedId) debuggedNetwork = network;
		}
		setActiveNetwork(selected);
	}
	return status;
}
#endif

void DspNetwork::Holder::setActiveNetwork(DspNetwork* n)
{
	SimpleReadWriteLock::ScopedWriteLock l(getNetworkLock());
	activeNetwork = n;

	if(auto p = dynamic_cast<Processor*>(this))
		p->updateParameterSlots();
}

ScriptParameterHandler* DspNetwork::Holder::getCurrentNetworkParameterHandler(
	const ScriptParameterHandler* contentHandler) const
{
	if (auto n = getActiveOrDebuggedNetwork())
	{
		if (n->isForwardingControlsToParameters())
			return const_cast<ScriptParameterHandler*>(static_cast<const ScriptParameterHandler*>(&n->networkParameterHandler));
	}

	return const_cast<ScriptParameterHandler*>(contentHandler);
}

DspNetwork* DspNetwork::Holder::getActiveOrDebuggedNetwork() const
{
	if(activeNetwork.get() != nullptr)
		return activeNetwork;
            
	if(debuggedNetwork != nullptr)
		return debuggedNetwork;
            
	return nullptr;
}

DspNetwork* DspNetwork::Holder::getActiveNetwork() const
{
	return activeNetwork.get();
}



void DspNetwork::Holder::connectRuntimeTargets(Processor*)
{
	if(auto n = getActiveNetwork())
	{
		if (!n->getExceptionHandler().isOk()) return;
		for(auto node: n->nodes)
		{
			node->connectToRuntimeTarget(true);
		}
	}
}

void DspNetwork::Holder::disconnectRuntimeTargets(Processor*)
{
	for (auto network : networks)
		network->disconnectNodes();
}

ExternalDataHolder* DspNetwork::Holder::getExternalDataHolder()
{
	return dataHolder;
}

void DspNetwork::Holder::setExternalDataHolderToUse(ExternalDataHolder* newHolder)
{
	dataHolder = newHolder;
}

void DspNetwork::Holder::setVoiceKillerToUse(snex::Types::VoiceResetter* vk_)
{
	if (isPolyphonic())
	{
		vk = vk_;

		if (getActiveNetwork())
			getActiveNetwork()->setVoiceKiller(vk);
	}
}

SimpleReadWriteLock& DspNetwork::Holder::getNetworkLock()
{ return connectLock; }

DspNetwork* DspNetwork::Holder::getDebuggedNetwork()
{ return debuggedNetwork.get(); }

const DspNetwork* DspNetwork::Holder::getDebuggedNetwork() const
{ return debuggedNetwork.get(); }

void DspNetwork::Holder::toggleDebug()
{
	SimpleReadWriteLock::ScopedWriteLock l(getNetworkLock());

	std::swap(debuggedNetwork, activeNetwork);
}

void DspNetwork::Holder::initialiseProjectDll(MainController* mc)
{
#if USE_BACKEND
	auto dllManager = dynamic_cast<BackendProcessor*>(mc)->dllManager;
	dllManager->loadDll(false);
	dllManager->reloadBroadcaster.addListener(*this, onDllReload, false);
	projectDll = dllManager->projectDll;
#endif
}

void DspNetwork::Holder::onDllReload(Holder& h, const std::pair<dll::ProjectDll*, dll::ProjectDll*>& update)
{
	h.projectDll = update.second;

	for(auto n: h.networks)
	{
		n->onDllReload(update);
	}

	h.dllRebuildBroadcaster.sendMessage(sendNotificationAsync, &h);
}

void DspNetwork::Holder::unload()
{
#if USE_BACKEND
    auto& manager = dynamic_cast<BackendProcessor*>(dynamic_cast<ControlledObject*>(this)->getMainController())->workbenches;
    manager.setCurrentWorkbench(nullptr, false);
    clearAllNetworks();
    setActiveNetwork(nullptr);

	if(auto extra = dynamic_cast<JavascriptProcessor*>(this)->getExtraModulationHandler())
	{
		extra->updateModulationProperties({}, {});
		extra->updateModulationChainIdAndColour(dynamic_cast<Processor*>(this), {}, [](int) { return String(); });
	}

#endif
}

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
// Match the channel counts passed to setNumChannels() by the owning script processors.
static int getGraphChannelCount(JavascriptProcessor* processor)
{
	if (auto fx = dynamic_cast<JavascriptMasterEffect*>(processor)) return fx->getNumRoutedChannels();
	if (auto synth = dynamic_cast<JavascriptSynthesiser*>(processor)) return synth->getMatrix().getNumSourceChannels();
	if (auto poly = dynamic_cast<JavascriptPolyphonicEffect*>(processor))
		if (auto parent = dynamic_cast<RoutableProcessor*>(poly->getParentProcessor(true, false)))
			return parent->getMatrix().getNumSourceChannels();
	if (dynamic_cast<JavascriptTimeVariantModulator*>(processor) || dynamic_cast<JavascriptEnvelopeModulator*>(processor))
		return 1;
	return 0;
}

#if HISE_INCLUDE_SNOB && SNEX_INTERPRETER_BACKEND
struct GraphDebugNode final : public SnexCallableObjectNode, public snex::SnexSession::BackendSelectionListener
{
	using Session = JavascriptProcessor::GraphDebugSession;
	using SessionPtr = ReferenceCountedObjectPtr<Session>;

	GraphDebugNode(Session* s, OpaqueNode& target) : session(s), opaque(target)
	{
		setObject(s);
		session->addBackendSelectionListener(this);
	}

	~GraphDebugNode() override
	{
		session->removeBackendSelectionListener(this);
		if (auto jp = dynamic_cast<JavascriptProcessor*>(session->getParent()))
			jp->removeGraphDebugSession(session);
	}

	void onBackendSelection(bool) override
	{
		// Synchronous inside JavascriptThreadPool::toggleBackend's killVoicesAndCall.
		// refreshCallables replaced the parameter storage. Keep the existing modulation targets.
		if (auto n = session->node.get())
		{
			if (session->getLastResult().failed()) return;
			ParameterDataList parameters;
			createParameters(parameters);
			if (parameters.size() != n->getNumParameters())
				throw String("Graph parameter count changed during backend switch");
			opaque.fillParameterList(parameters);
			for (auto& p : parameters)
			{
				auto parameter = n->getParameterFromName(p.info.getId());
				if (!parameter || !parameter->getDynamicParameter() || !p.callback.getFunction())
					throw String("Cannot rebind graph parameter ") + p.info.getId();

				auto binding = parameter->getDynamicParameter();
				binding->obj = p.callback.getObjectPtr();
				binding->f = p.callback.getFunction();
				binding->call(parameter->getValue());
			}
		}
	}

	static UriError addEntry(snex::SnexCallableObjectBase::CreateData data, const String& source,
	                         const metadata::Node& descriptor, std::vector<dll::SnobCollection::Entry>& entries)
	{
		snex::cppgen::SnexCppConverter::prepareGraphNode(data, descriptor);
		const bool poly = data.isPolyphonic();
		data.polyHandler = nullptr; // The compiler's temporary voice handler cannot outlive this call.
		auto compile = [data, source, poly]() -> SessionPtr
		{
			// The URI is only an editor/debug identity. The real node ID arrives in initialise().
			auto uri = data.getUri() + "/" + Uuid().toString() + ".snex";
			SessionPtr s = new Session(data.withUri(uri), source, std::make_shared<PolyHandler>(poly));
			s->compile(source);
			return s;
		};

		// Compile the first instance now to obtain the factory metadata and report source errors
		// before constructing the network. Subsequent placements must not share DSP state.
		auto first = compile();
		if (first->getLastResult().failed()) return first->getLastCompileError();
		auto create = [first, compile](OpaqueNode& node, bool) mutable
		{
			auto s = first != nullptr ? std::exchange(first, SessionPtr()) : compile();
			if (s->getLastResult().failed()) return s->getLastResult();
			std::unique_ptr<SnexCallableObjectNode> wrapper = std::make_unique<GraphDebugNode>(s.get(), node);
			node.create(std::move(wrapper));
			return Result::ok();
		};
		entries.push_back({ data.getInstanceId(), first->properties(), source.hashCode(), std::move(create) });
		return UriError::ok();
	}

	Session* session; // Owned by CallWrapper::obj.
	OpaqueNode& opaque;
};
#endif

static UriError compileGraphImports(const dsl::Compiler::Model& model, const snex::jit::Preprocessor& pp,
                                    const snex::SnexCallableObjectBase::CreateData& cd, DspNetwork::Holder& holder,
                                    bool debugInstances, dll::SnobCollection::Ptr& local)
{
#if HISE_INCLUDE_SNOB
	const auto localSource = pp.sourceWithoutGraphs();
	std::vector<dll::SnobCollection::Entry> entries;
	PolyHandler voices(holder.isPolyphonic());
	for (const auto& name : model.instantiated)
	{
		const auto& source = model.wrappedSources.count(name) ? model.wrappedSources.at(name) : localSource;
		auto node = cd.withInstanceId(name).withPolyHandler(&voices);
		if (auto lines = model.wrappedSourceLines.find(name); lines != model.wrappedSourceLines.end())
			node.sourceLines = lines->second;
		if (debugInstances)
		{
#if SNEX_INTERPRETER_BACKEND
			auto result = GraphDebugNode::addEntry(node, source, model.imports.at(name), entries);
			if (!result.wasOk()) return result;
			continue;
#else
			return UriError::fail("SNEX interpreter backend unavailable");
#endif
		}
		auto [result, bytes] = snex::cppgen::SnexCppConverter::createGraphSnob(node, source, model.imports.at(name));
		if (!result.wasOk()) return result;
		auto added = BackendDllManager::addProjectSnob(name, cd.getUri(), std::move(bytes), entries);
		if (added.failed()) return UriError::fail(name + ": " + added.getErrorMessage());
	}

	local = new dll::SnobCollection(std::move(entries));
	auto error = dll::ProjectNodeFactory(holder.projectDll, nullptr, local).getInitError();
	return error.isEmpty() ? UriError::ok() : UriError::fail(error);
#else
	return UriError::fail("Graph imports require HISE_INCLUDE_SNOB");
#endif
}
#endif

DspNetwork* DspNetwork::Holder::getOrCreate(const String& id)
{
	auto asScriptProcessor = dynamic_cast<ProcessorWithScriptingContent*>(this);

	for (auto n : networks)
	{
		if (n->getId() == id)
		{
			setActiveNetwork(n);
			return n;
		}
	}

#if USE_BACKEND
	auto mc = asScriptProcessor->getMainController_();
	const auto files = BackendDllManager::getNetworkSources(mc)[id];
	if (files.overridesGraph())
	{
		debugToConsole(dynamic_cast<Processor*>(this),
		               id + ": XML overrides the graph definition. Discard XML to resume DSL editing.");
	}
#endif

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (auto jp = dynamic_cast<JavascriptProcessor*>(this))
	{
		if (files.usesGraph())
		{
			// Keep the target even when the first dropdown selection fails before a network exists.
			failedGraphIds.addIfNotAlreadyThere(id);
			setActiveNetwork(nullptr);
			const auto& f = files.snex;
			auto factory = jp->getSnexFactoryReference();

			snex::SnexCallableObjectBase::CreateData cd;
			cd.owner = jp;
			auto instanceId = snex::Types::Helpers::getValidCppVariableName(id);
			UriLocation baseLocation;
			baseLocation.uri = f.getFullPathName();

			auto networkFolder = BackendDllManager::getSubFolder(mc, BackendDllManager::FolderSubType::Networks);

			cd.rootDirectory = networkFolder;

			baseLocation.processorId = jp->getUriProcessorId();
			baseLocation = baseLocation.withSubId(instanceId);

			cd.url = { instanceId, baseLocation };
			const int channels = getGraphChannelCount(jp);
			if (channels > 0) cd.numChannels = channels;

			// The factory reuses the editor session and restores its watcher after shadow parsing.
			auto object = factory->create(cd);
			auto* session = dynamic_cast<snex::SnexSession*>(object.get());
			if (session == nullptr) return nullptr;
			session->setSessionType(snex::SnexSession::SessionType::ScriptnodeGraph);

			auto ef = mc->getExternalScriptFile(f, true);
			session->errorProvider.clearUriErrors(UriError::Compilation);
			auto report = [&](UriError issue)
			{
				const int offset = jmax(0, issue.charIndex);
				if (issue.uri.isEmpty()) issue.fillLocation(baseLocation);
				if (issue.uri == baseLocation.uri)
					issue.fillLocation(CodeDocument::Position(ef->getFileDocument(), offset));
				issue.sourceType = UriError::SourceType::None;
				session->errorProvider.logUriError(UriError::Compilation, issue);
			};

			auto code = ef->getFileDocument().getAllContent();

			snex::jit::GlobalScope scope;
			snex::jit::Preprocessor pp(code);
			pp.setCurrentFileName(f.getFullPathName());
			pp.addDefinitionsFromScope(scope.getPreprocessorDefinitions());
			pp.setIncludableLibraryNamespaces(snex::Types::SnexObjectDatabase::getAvailableLibraryList());

			String processed;
			snex::jit::Diagnostics::Source graphDocument { code, baseLocation, cd.numChannels };
			JavascriptProcessor::LibraryCompilation graphLibraries(*jp, id);
			graphDocument.sourceLibraries = session->getSourceLibraries();
			auto analysis = snex::jit::Diagnostics::prepare(graphDocument, pp, processed);
			bool failed = !analysis->rootScope;
			for (const auto& issue : analysis->blockIssues)
			{
				report(issue);
				failed |= issue.errorType == UriError::Error;
			}
			if (failed) return nullptr;

			for (const auto& block : pp.blocksFound)
			{
				if (block.parameters || block.library)
					continue;

				auto graphId = block.name.isEmpty() ? f.getFileNameWithoutExtension() : block.name;

				if (graphId == id)
				{
					using C = scriptnode::dsl::Compiler;
					C::Input input;
					input.graphId = graphId;
					input.source = block.source;
					input.origin = cd.url.second;
					input.originalIndices = block.originalIndices;
					input.enableCableProbes = true;

					input.available = &analysis->embeddedNodes;

					scriptnode::metadata::Catalogue cat;
					if (auto r = scriptnode::metadata::Catalogue::createBuiltin(cat); r.failed())
					{
						report(UriError::fail(r.getErrorMessage()));
						return nullptr;
					}

					auto output = snex::jit::SourceLibraries::processGraph(graphDocument.sourceLibraries, input, cat,
					                                                      false, &pp);
					for (const auto& error : output.errors) report(error);
					if (!output.errors.isEmpty()) return nullptr;

					dll::SnobCollection::Ptr local;
					if (!output.model.instantiated.isEmpty())
					{
						if (channels <= 0 || mc->isFlakyThreadingAllowed())
						{
							report(UriError::fail(channels <= 0 ? "Graph imports require connected channels"
							                                   : "Project node factory unavailable"));
							return nullptr;
						}
						auto result = compileGraphImports(output.model, pp, cd, *this, session->isUsingInterpreter(), local);
						if (!result.wasOk())
						{
							report(result);
							return nullptr;
						}
					}

					auto newNetwork = new DspNetwork(asScriptProcessor, output.network, isPolyphonic(), nullptr, local);

					if (vk != nullptr)
						newNetwork->setVoiceKiller(vk);

					newNetwork->graphSource = std::make_shared<GraphSourceSynchroniser>(
						newNetwork->getValueTree(), ef, code, std::move(output.sourceMap));
					auto& source = *newNetwork->graphSource;
					source.probes = std::move(output.probes);
					source.debugInstances = session->isUsingInterpreter();
					for (auto child : *analysis->rootScope)
					{
						const auto name = child->id.toString();
						if (child->category != Identifier("struct") || !output.model.instantiated.contains(name))
							continue;
						auto location = baseLocation;
						location.charIndex = child->charIndex;
						source.declarations.emplace("project." + name, location);
					}
					// A failed factory may have installed a placeholder alongside live sibling nodes.
					graphLibraries.succeeded = newNetwork->getExceptionHandler().isOk();
					if (!graphLibraries.succeeded) newNetwork->stopGraph();
					networks.add(newNetwork);
					failedGraphIds.removeString(id);
					setActiveNetwork(newNetwork);

					return newNetwork;
				}
			}

			report(UriError::fail("Missing #graph for " + id));
			return nullptr;
		}
	}

#endif

	ValueTree v(scriptnode::PropertyIds::Network);
	v.setProperty(scriptnode::PropertyIds::ID, id, nullptr);

	ValueTree s(scriptnode::PropertyIds::Node);
	s.setProperty(scriptnode::PropertyIds::FactoryPath, "container.chain", nullptr);
	s.setProperty(scriptnode::PropertyIds::ID, id, nullptr);

	v.addChild(s, -1, nullptr);

#if USE_BACKEND
	if (files.xml != File())
	{
		auto xml = XmlDocument::parse(files.xml);
		if (xml == nullptr)
		{
			setActiveNetwork(nullptr);
			debugToConsole(dynamic_cast<Processor*>(this), "Cannot parse network " + files.xml.getFileName());
			return nullptr;
		}
		if (xml->getTagName() != "empty")
			v = ValueTree::fromXml(*xml);
	}
#endif

	auto newNetwork = new DspNetwork(asScriptProcessor, v, isPolyphonic());

	if (vk != nullptr)
		newNetwork->setVoiceKiller(vk);

	networks.add(newNetwork);

	setActiveNetwork(newNetwork);

	return newNetwork;
}


scriptnode::DspNetwork* DspNetwork::Holder::getOrCreate(const ValueTree& v)
{
	jassert(v.getType() == PropertyIds::Network);

	auto id = v[PropertyIds::ID].toString();

	for (auto n : networks)
	{
		if (n->getId() == id)
			return n;
	}

	auto newNetwork = new DspNetwork(dynamic_cast<ProcessorWithScriptingContent*>(this), v, isPolyphonic());

	if (vk != nullptr)
		newNetwork->setVoiceKiller(vk);


	networks.add(newNetwork);
	setActiveNetwork(newNetwork);
	return newNetwork;
}

juce::StringArray DspNetwork::Holder::getIdList()
{
	StringArray sa;

	for (auto n : networks)
		sa.add(n->getId());

	return sa;
}

void DspNetwork::Holder::saveNetworks(ValueTree& d) const
{
	if (networks.size() > 0)
	{
		ValueTree v("Networks");

		for (auto n : networks)
		{
			auto c = n->getValueTree().createCopy();

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (n->hasGraphSource()) snex::cppgen::ValueTreeBuilder::stripCableProbes(c);
#endif
#if USE_BACKEND

			auto embedResources = dynamic_cast<const ControlledObject*>(this)->getMainController()->shouldEmbedAllResources();

			if (embedResources)
			{
				auto mc = dynamic_cast<const ControlledObject*>(this)->getMainController();
				auto snexRootFolder = BackendDllManager::getSubFolder(mc, BackendDllManager::FolderSubType::CodeLibrary);

				valuetree::Helpers::forEach(c, [snexRootFolder, mc](ValueTree& v)
				{
					if(v.getType() == PropertyIds::Node)
					{
						auto props = v.getChildWithName(PropertyIds::Properties);

						auto ct = props.getChildWithProperty(PropertyIds::ID, PropertyIds::ClassId.toString());

						if(ct.isValid())
						{
							auto fileName = ct[PropertyIds::Value].toString();
							auto rootDir = v[PropertyIds::FactoryPath].toString().fromFirstOccurrenceOf(".", false, false);

							auto extension = rootDir == "faust" ? ".dsp" : ".h";

							auto f = snexRootFolder.getChildFile(rootDir).getChildFile(fileName).withFileExtension(extension);
							jassert(f.existsAsFile());

							auto path = f.getRelativePathFrom(snexRootFolder);
							auto content = f.loadFileAsString();

							// just add it so it will be embedded into the snippet
							const_cast<MainController*>(mc)->getExternalScriptFile(f, true);

							auto pfile = f.withFileExtension(".xml");

							if(pfile.existsAsFile())
							{
								// add the parameter metadata file too...
								const_cast<MainController*>(mc)->getExternalScriptFile(pfile, true);
							}

						}
					}
					return false;
				});
			}
			else
            {
				DspNetworkListeners::PatchAutosaver::removeDanglingConnections(c);

				// look if there's a network file that we 
				// need to replace with this content
                valuetree::Helpers::forEach(c, DspNetworkListeners::PatchAutosaver::stripValueTree);

                auto f = BackendDllManager::getSubFolder(dynamic_cast<const ControlledObject*>(this)->getMainController(), BackendDllManager::FolderSubType::Networks);

                auto nf = f.getChildFile(c[PropertyIds::ID].toString()).withFileExtension("xml");

				bool saveToXml = nf.existsAsFile();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
				// An override created since the last F5 is not owned by the live source graph.
				if (n->hasGraphSource()) saveToXml = false;
#endif
				if (saveToXml)
				{
                    auto xml = c.createXml();
                    nf.replaceWithText(xml->createDocument(""));

                    debugToConsole(dynamic_cast<Processor*>(const_cast<Holder*>(this)), "Save network to " + nf.getFileName() + " from project folder");

                    c.removeAllChildren(nullptr);
                }
            }
#endif

			v.addChild(c, -1, nullptr);
		}

		d.addChild(v, -1, nullptr);
	}
}

void DspNetwork::Holder::restoreNetworks(const ValueTree& d)
{
	auto v = d.getChildWithName("Networks");

	if (v.isValid())
	{
		clearAllNetworks();

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
		std::map<String, BackendDllManager::NetworkSource> sources;
		if (dynamic_cast<JavascriptProcessor*>(this) != nullptr)
			sources = BackendDllManager::getNetworkSources(dynamic_cast<Processor*>(this)->getMainController());
#endif
		for (auto c : v)
		{
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
			const auto source = sources.find(c[PropertyIds::ID].toString());
			if (source != sources.end())
			{
				// Restore file-backed graphs without relying on an onInit script reference.
				if (source->second.snex != File())
				{
					getOrCreate(source->first);
					continue;
				}
			}
#endif
			if (c.getNumChildren() == 0)
			{
				auto nid = c[PropertyIds::ID].toString();
				auto mc = dynamic_cast<ControlledObject*>(this)->getMainController();

				auto fh = mc->getActiveFileHandler();

				c = fh->getEmbeddedNetwork(nid);
				jassert(c.isValid());

				if(!c.isValid())
					return;

			}

			auto newNetwork = new DspNetwork(dynamic_cast<ProcessorWithScriptingContent*>(this),
				c.createCopy(), isPolyphonic());

			if (vk != nullptr)
				newNetwork->setVoiceKiller(vk);

			networks.add(newNetwork);
			setActiveNetwork(newNetwork);
		}
	}
}

hise::ProcessorMetadata DspNetwork::Holder::withDynamicParametersFromNetwork(const ProcessorMetadata& pn, int numMods, int offset) const
{
	auto md = pn;

	if (auto an = getActiveNetwork())
	{
		// The root parameter listener can refresh processor slots before NodeContainer updates its live list.
		auto parameters = an->getRootNode()->getValueTree().getChildWithName(PropertyIds::Parameters);

		for (int i = 0; i < parameters.getNumChildren(); ++i)
		{
			parameter::data pd;
			pd.info = parameter::pod(parameters.getChild(i));
			md = md.withDynamicParameter(pd);
		}

		auto modProperties = an->getParameterProperties();
		md = md.withDynamicModulation(modProperties, numMods, offset);
	}
	else
	{
		md = md.withDynamicModulation({}, numMods, offset);
	}

	return md;
}

scriptnode::NodeBase* NodeFactory::createNode(ValueTree data, bool createPolyIfAvailable) const
{
	auto path = data[PropertyIds::FactoryPath].toString();
	auto className = Identifier(path.upToFirstOccurrenceOf(".", false, false));

	if (className != getId())
		return nullptr;

	auto id = Identifier(path.fromFirstOccurrenceOf(".", false, false));

	if (createPolyIfAvailable)
	{
		for (const auto& item : polyNodes)
		{
			if (item.id == id)
			{
				auto newNode = item.cb(network.get(), data);

				return newNode;
			}
		}
	}

	for (const auto& item : monoNodes)
	{
		if (item.id == id)
		{
			auto newNode = item.cb(network.get(), data);

			return newNode;
		}
	}

	return nullptr;
}

DspNetwork::SelectionUpdater::SelectionUpdater(DspNetwork& parent_) :
	parent(parent_)
{
	WeakReference<DspNetwork> weakParent = &parent;

	auto f = [weakParent, this]()
	{
		if (weakParent != nullptr)
			weakParent.get()->selection.addChangeListener(this);
	};

	MessageManager::callAsync(f);

#if 0
	deleteChecker.setCallback(parent.data, valuetree::AsyncMode::Asynchronously,
		[this](ValueTree v, bool wasAdded)
	{
		if (!wasAdded)
		{
			if (auto nodeThatWasRemoved = parent.getNodeForValueTree(v))
			{
				parent.deselect(nodeThatWasRemoved);
			}
		}
	});

	deleteChecker.setTypeToWatch(PropertyIds::Nodes);
#endif
}

DspNetwork::SelectionUpdater::~SelectionUpdater()
{
	MessageManagerLock mm;
	parent.selection.removeChangeListener(this);
}

void DspNetwork::SelectionUpdater::changeListenerCallback(ChangeBroadcaster*)
{
	auto& list = parent.selection.getItemArray();

	for (auto l : listeners)
	{
		if (l != nullptr)
			l->selectionChanged(list);
	}
}


#if HISE_INCLUDE_SNEX
juce::File DspNetwork::CodeManager::getCodeFolder() const
{
	File f = parent.getScriptProcessor()->getMainController_()->getCurrentFileHandler().getSubDirectory(FileHandlerBase::DspNetworks).getChildFile("CodeLibrary");
	f.createDirectory();
	return f;
}

DspNetwork::CodeManager::CodeManager(DspNetwork& p):
	parent(p)
{
			
}

DspNetwork::CodeManager::SnexSourceCompileHandler::SnexCompileListener::~SnexCompileListener()
{}

DspNetwork::CodeManager::SnexSourceCompileHandler::~SnexSourceCompileHandler()
{
	stopThread(1000);
}

void DspNetwork::CodeManager::SnexSourceCompileHandler::processTestParameterEvent(int parameterIndex, double value)
{}

Result DspNetwork::CodeManager::SnexSourceCompileHandler::prepareTest(PrepareSpecs ps,
	const Array<snex::ui::WorkbenchData::TestData::ParameterEvent>& initialParameters)
{ return Result::ok(); }

void DspNetwork::CodeManager::SnexSourceCompileHandler::processTest(ProcessDataDyn& data)
{}

void DspNetwork::CodeManager::SnexSourceCompileHandler::postCompile(ui::WorkbenchData::CompileResult& lastResult)
{
	auto currentThread = Thread::getCurrentThread();

	if (currentThread != this)
	{
		runTestNext.store(true);
		startThread();
		return;
	}

	if (lastResult.compiledOk() && test != nullptr && getParent()->getGlobalScope().isDebugModeEnabled())
	{
		lastResult.compileResult = test->runTest(lastResult);
	}

	runTestNext.store(false);
}

SimpleReadWriteLock& DspNetwork::CodeManager::SnexSourceCompileHandler::getCompileLock()
{ return compileLock; }

void DspNetwork::CodeManager::SnexSourceCompileHandler::addCompileListener(SnexCompileListener* l)
{
	compileListeners.addIfNotAlreadyThere(l);
}

void DspNetwork::CodeManager::SnexSourceCompileHandler::removeCompileListener(SnexCompileListener* l)
{
	compileListeners.removeAllInstancesOf(l);
}

void DspNetwork::CodeManager::SnexSourceCompileHandler::setTestBase(TestBase* ownedTest)
{
	test = ownedTest;
}

snex::ui::WorkbenchData::Ptr DspNetwork::CodeManager::getOrCreate(const Identifier& typeId, const Identifier& classId)
{
	using namespace snex::ui;

	for (auto e : entries)
	{
		if (e->wb->getInstanceId() == classId && e->type == typeId)
			return e->wb;
	}

	auto targetFile = getCodeFolder().getChildFile(typeId.toString()).getChildFile(classId.toString()).withFileExtension("h");

	auto ef = parent.getMainController()->getExternalScriptFile(targetFile, false);

	if(ef != nullptr)
		return entries.add(new Entry(typeId, ef, parent.getScriptProcessor()))->wb;
	else
		return entries.add(new Entry(typeId, targetFile, parent.getScriptProcessor()))->wb;
	
}

ValueTree DspNetwork::CodeManager::getParameterTree(const Identifier& typeId, const Identifier& classId)
{
	for (auto e : entries)
	{
		if (e->type == typeId && e->wb->getInstanceId() == classId)
			return e->parameterTree;
	}

	jassertfalse;
	return {};
}

StringArray DspNetwork::CodeManager::getClassList(const Identifier& id, const String& fileExtension)
{
	auto f = getCodeFolder();

	if (id.isValid())
		f = f.getChildFile(id.toString());

	StringArray sa;

	for (auto& l : f.findChildFiles(File::findFiles, true, fileExtension))
	{
		sa.add(l.getFileNameWithoutExtension());
	}

	return sa;
}

DspNetwork::CodeManager::Entry::Entry(const Identifier& t, const File& targetFile, ProcessorWithScriptingContent* sp):
	type(t),
	parameterFile(targetFile.withFileExtension("xml")),
	resourceType(ExternalScriptFile::ResourceType::FileBased)
{
	targetFile.create();

	ValueTree pTree;

	if (auto xml = XmlDocument::parse(parameterFile))
		pTree = ValueTree::fromXml(*xml);
	
	init(new snex::ui::WorkbenchData::DefaultCodeProvider(wb.get(), dynamic_cast<JavascriptProcessor*>(sp)->getUriProcessorId(), targetFile), pTree, sp);
}

struct EmbeddedSnippetCodeProvider: public snex::ui::WorkbenchData::CodeProvider
{
	EmbeddedSnippetCodeProvider(ExternalScriptFile::Ptr ef_, ProcessorWithScriptingContent* sp):
	  CodeProvider(nullptr),
	  ef(ef_),
	  jp(dynamic_cast<JavascriptProcessor*>(sp))
	{
		
	}

	String loadCode() const override
	{
		return ef->getFileDocument().getAllContent();
	};

	bool saveCode(const String& s) override
	{
        ef->getFileDocument().replaceAllContent(s);
		return true;
	}

	/** Override this method and return the instance id. This will be used to find the main class in nodes. */
	virtual Identifier getInstanceId() const override { return ef->getFile().getFileNameWithoutExtension(); }

	UriLocation getBaseLocation() const override
	{
		UriLocation l;
		l.processorId = jp->getUriProcessorId();
		l.uri = ef->getFile().getFullPathName();
		return l;
	}

	ExternalScriptFile::Ptr ef;
	WeakReference<JavascriptProcessor> jp;
};

DspNetwork::CodeManager::Entry::Entry(const Identifier& t, const ExternalScriptFile::Ptr& embeddedFile, 
	ProcessorWithScriptingContent* sp):
	type(t),
    resourceType(ExternalScriptFile::ResourceType::EmbeddedInSnippet)
{
	parameterExternalFile = sp->getMainController_()->getExternalScriptFile(embeddedFile->getFile().withFileExtension(".xml"), true);

	ValueTree pTree;

	if(auto xml = XmlDocument::parse(parameterExternalFile->getFileDocument().getAllContent()))
		pTree = ValueTree::fromXml(*xml);

	init(new EmbeddedSnippetCodeProvider(embeddedFile, sp), pTree, sp);
}

void DspNetwork::CodeManager::Entry::parameterAddedOrRemoved(ValueTree, bool)
{
	updateFile();
}

void DspNetwork::CodeManager::Entry::propertyChanged(ValueTree, Identifier)
{
	updateFile();
}

void DspNetwork::CodeManager::Entry::init(snex::ui::WorkbenchData::CodeProvider* codeProvider, const ValueTree& pTree,
	ProcessorWithScriptingContent* sp)
{
	cp = codeProvider;
	wb = new snex::ui::WorkbenchData();
	wb->setCodeProvider(cp, dontSendNotification);
	wb->setCompileHandler(new SnexSourceCompileHandler(wb.get(), sp));

	parameterTree = pTree;

	if(!parameterTree.isValid())
		parameterTree = ValueTree(PropertyIds::Parameters);

	pListener.setCallback(parameterTree, valuetree::AsyncMode::Asynchronously, BIND_MEMBER_FUNCTION_2(Entry::parameterAddedOrRemoved));
	propListener.setCallback(parameterTree, RangeHelpers::getRangeIds(), valuetree::AsyncMode::Asynchronously, BIND_MEMBER_FUNCTION_2(Entry::propertyChanged));
}

void DspNetwork::CodeManager::Entry::updateFile()
{
	auto xml = parameterTree.createXml();
	auto c = xml->createDocument("");

	if(resourceType == ExternalScriptFile::ResourceType::FileBased)
	{
		parameterFile.replaceWithText(c);
	}
	else
	{
		parameterExternalFile->getFileDocument().replaceAllContent(c);
	}
}

DspNetwork::CodeManager::SnexSourceCompileHandler::SnexSourceCompileHandler(snex::ui::WorkbenchData* d, ProcessorWithScriptingContent* sp_) :
	Thread("SNEX Compile Thread", HISE_DEFAULT_STACK_SIZE),
	CompileHandler(d),
	ControlledObject(sp_->getMainController_()),
	sp(sp_)
{

}

void DspNetwork::CodeManager::SnexSourceCompileHandler::run()
{
	if (runTestNext)
	{
        auto r = getParent()->getLastResult();
		postCompile(r);
		return;
	}

	getParent()->handleCompilation();
}

bool DspNetwork::CodeManager::SnexSourceCompileHandler::triggerCompilation()
{
	if (isThreadRunning())
		stopThread(3000);

	auto currentThread = getMainController()->getKillStateHandler().getCurrentThread();

	auto shouldBeSync = currentThread == MainController::KillStateHandler::TargetThread::SampleLoadingThread ||
		currentThread == MainController::KillStateHandler::TargetThread::ScriptingThread;

	if(getMainController()->isFlakyThreadingAllowed())
		shouldBeSync = true;

	if (shouldBeSync)
	{
		getParent()->handleCompilation();
		return true;
	}

	startThread();
	return false;
}
#endif

DeprecationChecker::DeprecationChecker(DspNetwork* n_, ValueTree v_) :
	n(n_),
	v(v_)
{
	v.removeProperty("LockNumChannels", nullptr);
	v.removeProperty("CommentWidth", nullptr);
	v.removeProperty("Public", nullptr);
	v.removeProperty("BypassRampTimeMs", nullptr);

	auto isConnection = v.getType() == PropertyIds::Connection ||
		v.getType() == PropertyIds::ModulationTarget;

	if (isConnection)
	{
		throwIf(DeprecationId::ConverterNotIdentity);
		throwIf(DeprecationId::OpTypeNonSet);
	}
}



String DeprecationChecker::getErrorMessage(int id)
{
	switch ((DeprecationId)id)
	{
	case DeprecationId::ConverterNotIdentity:
		return "The Converter is not identity\n(use the control.xfader instead)";
	case DeprecationId::OpTypeNonSet:
		return "The OpType is not SetValue\n(use control.pma instead)";
	default:
		break;
	}

	return {};
}

void DeprecationChecker::throwIf(DeprecationId id)
{
#if USE_BACKEND
	if (notOk)
		return;

	if (!check(id))
	{
		try
		{
			Error::throwError(Error::ErrorCode::DeprecatedNode, (int)id);
		}
		catch (Error& e)
		{
			auto nodeTree = cppgen::ValueTreeIterator::findParentWithType(v, PropertyIds::Node);
			auto nId = nodeTree[PropertyIds::ID].toString();

			if (auto node = n->getNodeWithId(nId))
			{
				n->getExceptionHandler().addError(node, e);
			}
		}
		
		notOk = true;
	}
#endif
}

bool DeprecationChecker::check(DeprecationId id)
{
	switch (id)
	{
	case DeprecationId::OpTypeNonSet:
		return !v.hasProperty("OpType") || v["OpType"] == var("SetValue");
	case DeprecationId::ConverterNotIdentity:
		return !v.hasProperty("Converter") || v["Converter"] == var("Identity");
    default: return false;
	}
}

bool ScriptnodeExceptionHandler::Item::operator==(const Item& other) const
{
	return node.get() == other.node.get();
}

String ScriptnodeExceptionHandler::Item::toString() const
{
	if (node == nullptr || error.error == Error::OK)
		return {};
	else
	{
		String s;
		s << node->getCurrentId() << " - ";
				
		if (customErrorMessage.isNotEmpty())
			s << customErrorMessage;
		else
			s << getErrorMessage(error);
		return s;
	}
}

bool ScriptnodeExceptionHandler::isOk() const noexcept
{
	return !networkStopped && !needsRootPrepare && items.isEmpty();
}

bool ScriptnodeExceptionHandler::canRetryPreparation() const
{
	for (const auto& item : items)
		if (!item.preparation)
			return false;

	return !networkStopped;
}

bool ScriptnodeExceptionHandler::hasFailedProjectNode() const
{
#if USE_BACKEND
	for (const auto& item : items)
	{
		if (item.preparation)
			continue;

		auto node = item.node.get();
		if (item.error.error == Error::InitialisationError && dynamic_cast<UncompiledNode*>(node))
			return true;
		if (auto n = dynamic_cast<InterpretedNode*>(node))
			if (n->getWrapperType().getWrappedObject().ownsSnexNode()) return true;
		if (auto n = dynamic_cast<InterpretedModNode*>(node))
			if (n->getWrapperType().getWrappedObject().ownsSnexNode()) return true;
	}
#endif
	return false;
}

void ScriptnodeExceptionHandler::addCustomError(NodeBase* n, Error::ErrorCode c, const String& errorMessage)
{
	Error e;
	e.error = c;
	addError(n, e, errorMessage);
}

void ScriptnodeExceptionHandler::updatePrepareError(NodeBase* n, Error error)
{
	// Never clear compile, routing or other independent diagnostics during a retry.
	for (int i = 0; i < items.size(); ++i)
	{
		const auto& item = items.getReference(i);
		if (item.node != n || !item.preparation)
			continue;

		if (item.error.error == error.error && item.error.expected == error.expected
			&& item.error.actual == error.actual)
			return;

		items.remove(i);
		if (error.isOk())
		{
			refreshNodeDiagnostic(n);
			auto last = items.getLast();
			errorBroadcaster.sendMessage(sendNotificationAsync, last.node, last.error);
		}
		break;
	}

	if (!error.isOk())
		addError(n, error, {}, true);
}

void ScriptnodeExceptionHandler::addError(NodeBase* n, Error e, const String& errorMessage, bool preparation)
{
	for (auto& i : items)
	{
		if (i.node == n && i.preparation == preparation)
		{
			i.error = e;
			i.customErrorMessage = errorMessage;
			refreshNodeDiagnostic(n);
			return;
		}
	}

	items.add({ n, e, errorMessage, preparation });

	refreshNodeDiagnostic(n);
	errorBroadcaster.sendMessage(sendNotificationAsync, n, e);
}

void ScriptnodeExceptionHandler::refreshNodeDiagnostic(NodeBase* n) const
{
	if (auto jp = dynamic_cast<JavascriptProcessor*>(n->getScriptProcessor()))
	{
		auto location = n->getLocation();
		for (const auto& item : items)
		{
			if (item.node != n)
				continue;

			auto message = item.customErrorMessage;
			auto ue = UriError::fail(message.isEmpty() ? getErrorMessage(item.error) : message);
			ue.fillLocation(location);
			jp->errorProvider.logUriError(UriError::SourceType::Scriptnode, ue);
			return;
		}
		jp->errorProvider.logUriError(UriError::SourceType::Scriptnode, UriError::reset(location));
	}
}

void ScriptnodeExceptionHandler::removeError(NodeBase* n, Error::ErrorCode errorToRemove)
{
	bool didSomething = false;

	for (int i = 0; i < items.size(); i++)
	{
		if(items[i].node == nullptr)
		{
			items.remove(i--);
			didSomething = true;
			continue;
		}

		auto e = items[i].error.error;

		auto isErrorCode = e == errorToRemove ||
		(errorToRemove == Error::numErrorCodes && 
			e != Error::ErrorCode::DeprecatedNode &&
			e != Error::ErrorCode::IllegalBypassConnection);

		if ((n == nullptr || (items[i].node == n)) && isErrorCode)
		{
			items.remove(i--);
			didSomething = true;
		}
	}

	if (n != nullptr)
		refreshNodeDiagnostic(n);

	auto lastItem = items.getLast();

	if(didSomething)
		errorBroadcaster.sendMessage(sendNotificationAsync, lastItem.node, lastItem.error);
}

bool ScriptnodeExceptionHandler::canBeAutofixed(NodeBase* node, Error e)
{
	return e.error == Error::IllegalNoCompilation || e.error == Error::IllegalCompilation || e.error == Error::NoMatchingParent;
}

void ScriptnodeExceptionHandler::autofix(NodeBase* node)
{
	for(int i = 0; i < items.size(); i++)
	{
		auto it = items[i];

		if(it.node == node)
		{
			if(autofixInternal(node, (Error::ErrorCode)it.error.error))
			{
				removeError(node, (Error::ErrorCode)it.error.error);
				i--;
			}
		}
	}

	auto sp = node->getRootNetwork()->getCurrentSpecs();

	node->getRootNetwork()->prepareToPlay(sp.sampleRate, sp.blockSize);
}

bool ScriptnodeExceptionHandler::autofixFirstError(String& fixedNodeId, String& beforeError, String& afterError)
{
	fixedNodeId = {};
	beforeError = {};
	afterError = {};

	for (int i = 0; i < items.size(); i++)
	{
		auto item = items[i];
		auto node = item.node.get();

		if (node == nullptr || item.error.error == Error::OK)
			continue;

		if (!canBeAutofixed(node, item.error))
			continue;

		fixedNodeId = node->getCurrentId();
		beforeError = item.toString();
		autofix(node);
		afterError = getErrorMessage(nullptr);
		return true;
	}

	return false;
}

String ScriptnodeExceptionHandler::getErrorMessage(Error e)
{
	String s;

	s << "**";

	switch (e.error)
	{
	case Error::MissingBlockCallback:
	case Error::MissingFrameCallback: return e.getCallbackMessage();
	case Error::ChannelMismatch: s << "Channel amount mismatch";  break;
	case Error::BlockSizeMismatch: s << "Blocksize mismatch"; break;
	case Error::IllegalFrameCall: s << "Can't be used in frame processing context"; return s;
	case Error::IllegalBlockSize: s << "Illegal block size: " << String(e.actual); return s;
	case Error::SampleRateMismatch: s << "Samplerate mismatch"; break;
	case Error::InitialisationError: return "Initialisation error";
	case Error::TooManyChildNodes: s << "Number of child nodes (" << e.actual << ") exceed channels (" << e.expected << ")."; return s;
	case Error::TooManyParameters: s << "Number of modulation sources (" << e.actual << ") exceed limit (" << e.expected << ")."; return s;
	case Error::NoMatchingParent:	 return "Can't find suitable parent node";
	case Error::RingBufferMultipleWriters: return "Buffer used multiple times";
	case Error::NodeDebuggerEnabled: return "Node is being debugged";
	case Error::NoGlobalManager: return "No global routing manager present.";
	case Error::DeprecatedNode:		 return DeprecationChecker::getErrorMessage(e.actual);
	case Error::IllegalPolyphony: return "Can't use this node in a polyphonic network";
	case Error::IllegalMonophony: return "Can't use this node in a monophonic network";
	case Error::OldFaustVersion:  
		s << "Your Faust version is too old (";
		s << String(e.actual / 1000000) << "." << String((e.actual % 1000000) / 1000) << "." << String(e.actual % 1000) << "). ";
		s << "Min required version: ";
		s << String(e.expected / 1000000) << "." << String((e.expected % 1000000) / 1000) << "." << String(e.expected % 1000) << ". ";
		return s;
	case Error::IllegalFaustNode: return "Faust is disabled. Enable faust and recompile HISE.";
	case Error::IllegalFaustChannelCount: 
		s << "Faust node channel mismatch. Expected channels: `" << String(e.expected) << "`";
		s << "  \nActual input channels: `" << String(e.actual / 1000) << "`";
		s << "  \nActual output channels: `" << String(e.actual % 1000) << "`";
		return s;
	case Error::IllegalBypassConnection: return "Use a `container.soft_bypass` node";
	case Error::CloneMismatch:	return "Clone container must have equal child nodes";
	case Error::IllegalNoCompilation: return "You need to compile networks with this node. Check the `AllowCompilation` flag in the network properties to remove the error.";
	case Error::IllegalCompilation: return "Can't compile networks with this node. Uncheck the `AllowCompilation` flag to remove the error.";
	case Error::CompileFail:	s << "Compilation error** at Line " << e.expected << ", Column " << e.actual; return s;
	case Error::UncompiledThirdPartyNode: s << "Uncompiled Third Party Node. Export the DLL and restart HISE to load this node."; return s;
	case Error::UnscaledModRangeMismatch: s << "Unscaled mod range mismatch.  \n> Copy range to source"; return s;
	case Error::NoNeuralNetwork: s << "No neural network found with hash `" << String(e.expected) << "`"; return s;
	case Error::NoGlobalCable: s << "No global cable found with hash `" << String(e.expected) << "`"; return s;
	default:
		break;
	}

	s << "**:  \n`" << String(e.actual) << "` (expected: `" << String(e.expected) << "`)";

	return s;
}

String ScriptnodeExceptionHandler::getErrorMessage(const NodeBase* n) const
{
	for (auto& i : items)
	{
		if (i.node == n || n == nullptr)
		{
			return i.toString();
		}
	}

	return {};
}

bool ScriptnodeExceptionHandler::autofixInternal(NodeBase* n, Error::ErrorCode code)
{
	if(code == Error::ErrorCode::IllegalCompilation)
	{
		n->getRootNetwork()->getValueTree().setProperty(PropertyIds::AllowCompilation, false, n->getUndoManager());
		return true;
	}
	if(code == Error::ErrorCode::IllegalNoCompilation)
	{
		n->getRootNetwork()->getValueTree().setProperty(PropertyIds::AllowCompilation, true, n->getUndoManager());
		return true;
	}
	if(code == Error::ErrorCode::NoMatchingParent)
	{
		NodeComponent::PopupHelpers::wrapIntoChain(n, NodeComponent::MenuActions::WrapIntoMidiChain);
		return true;
	}

	return false;
}

void DspNetwork::DynamicParameterModulationProperties::refreshProcessSpecs()
{
	if(shutdownCalled)
		return;

	auto sp = parent.getCurrentSpecs();

	if(!sp)
		return;

	auto fullBlockSize = dynamic_cast<Processor*>(parent.getScriptProcessor())->getLargestBlockSize();
	sp.blockSize = data.getBlockSize(fullBlockSize);
	parent.prepareToPlay(sp.sampleRate, sp.blockSize);
}

void DspNetwork::DynamicParameterModulationProperties::refreshConnections()
{
	if(shutdownCalled)
		return;

	auto anyWasConnected = data.isAnyConnected();

	SimpleReadWriteLock::ScopedWriteLock sl(parent.getConnectionLock(), parent.isInitialised());
	data.fromValueTree(parent.data);

	if(data.isAnyConnected() != anyWasConnected)
	{
		refreshProcessSpecs();
	}

	if(auto extra = parent.getParentHolder()->getExtraModulationHandler())
	{
		auto f = [this](int pIndex)
		{
			ModulatorChain::ExtraModulatorRuntimeTargetSource::ParameterInitData pd;

			auto pTree = parent.getRootNode()->getParameterTree().getChild(pIndex);
			pd.ir = RangeHelpers::getDoubleRange(pTree);
			pd.vtc = ValueToTextConverter::createForMode(pTree[PropertyIds::TextToValueConverter].toString());
			pd.initValue = (float)pTree[PropertyIds::Value];

			return pd;
		};

		extra->updateModulationProperties(data, f);
	}
}

void DspNetwork::DynamicParameterModulationProperties::init()
{
	propertyListener.setCallback(parent.data, { PropertyIds::ExternalModulation, PropertyIds::ID, PropertyIds::ModColour }, valuetree::AsyncMode::Synchronously, 
	[this](const ValueTree& v, const Identifier& id)
	{
		if(id == PropertyIds::ModColour || id == PropertyIds::ID)
		{
			refreshIdAndColours();
		}
		else
		{
			refreshConnections();
		}
	});

	refreshConnections();
	refreshIdAndColours();

	blockSizeListener.setCallback(parent.data, { PropertyIds::ModulationBlockSize}, valuetree::AsyncMode::Synchronously, 
		[this](const Identifier&, const var& newValue)
	{
		{
			SimpleReadWriteLock::ScopedWriteLock sl(parent.getConnectionLock(), parent.isInitialised());
			data.fromValueTree(parent.data);
		}

		refreshProcessSpecs();
	});

	connectionListener.setTypeToWatch(PropertyIds::Connections);
	connectionListener.setCallback(parent.getRootNode()->getParameterTree(), valuetree::AsyncMode::Synchronously,
	[this](const ValueTree& v, bool wasAdded)
	{
		if(v.getType() == PropertyIds::Connection)
		{
			refreshConnections();
		}
	});
}

void DspNetwork::DynamicParameterModulationProperties::refreshIdAndColours()
{
	auto parentProcessor = dynamic_cast<Processor*>(parent.getScriptProcessor());

	if (auto extra = parent.getParentHolder()->getExtraModulationHandler())
	{
		auto pTree = parent.getRootNode()->getParameterTree();

		extra->updateModulationChainIdAndColour(parentProcessor, data, [pTree](int pIndex)
		{
			return pTree.getChild(pIndex)[PropertyIds::ID].toString();
		});
	}
}

DspNetwork::AnonymousNodeCloner::AnonymousNodeCloner(DspNetwork& p, NodeBase::Holder* other):
	parent(p)
{
	if (other == &parent)
		other = nullptr;

	prevHolder = p.currentNodeHolder;
	p.currentNodeHolder = other;
}

DspNetwork::AnonymousNodeCloner::~AnonymousNodeCloner()
{
	parent.currentNodeHolder = prevHolder.get();
}

scriptnode::NodeBase::Ptr DspNetwork::AnonymousNodeCloner::clone(NodeBase::Ptr p)
{
	return parent.createFromValueTree(parent.isPolyphonic(), p->getValueTree(), false);
}

int HostHelpers::getNumMaxDataObjects(const ValueTree& v, snex::ExternalData::DataType t)
{
	auto id = Identifier(snex::ExternalData::getDataTypeName(t, false));

	int numMax = 0;

#if USE_BACKEND
	valuetree::Helpers::forEach(v, [&](ValueTree& v)
	{
		if (v.getType() == id)
			numMax = jmax(numMax, (int)v[PropertyIds::Index] + 1);

		return false;
	});
#endif

	return numMax;
}

void HostHelpers::setNumDataObjectsFromValueTree(OpaqueNode& on, const ValueTree& v)
{
	snex::ExternalData::forEachType([&](snex::ExternalData::DataType dt)
	{
		auto numMaxDataObjects = getNumMaxDataObjects(v, dt);
		on.properties.externalDataSlots[(int)dt] = numMaxDataObjects;
	});
}

#if USE_BACKEND
ValueTree DuplicateHelpers::findRoot(const ValueTree& v)
{
	auto p = v.getParent();
        
	if(!p.isValid())
		return v;
        
	return findRoot(p);
}

void DuplicateHelpers::removeOutsideConnections(const Array<ValueTree>& newNodes,
                                                const Array<DspNetwork::IdChange>& idChanges)
{
	for(auto& ct: newNodes)
	{
		Array<ValueTree> connectionsToRemove;

		valuetree::Helpers::forEach(ct, [&](ValueTree& c)
		{
			if(c.getType() == PropertyIds::Connection)
			{
				auto thisTarget = c[PropertyIds::NodeId].toString();
				auto found = false;

				for(const auto& ch: idChanges)
				{
					found |= ch.newId == thisTarget;
				}

				if(!found)
					connectionsToRemove.add(c);
			}

			return false;
		});

		for(const auto& c: connectionsToRemove)
			c.getParent().removeChild(c, nullptr);
	}
}

int DuplicateHelpers::getIndexInRoot(const ValueTree& v)
{
	auto p = findRoot(v);
        
	int index = 0;
	auto iptr = &index;
        
	valuetree::Helpers::forEach(p, [&iptr, v](ValueTree& c)
	{
		*iptr = *iptr + 1;
		return c == v;
	});
        
	return index;
}

int DuplicateHelpers::compareElements(const WeakReference<NodeBase>& n1, const WeakReference<NodeBase>& n2)
{
	if(n1 == n2)
		return 0;
        
	if(n1 != nullptr && n2 != nullptr)
	{
		auto i1 = getIndexInRoot(n1->getValueTree());
		auto i2 = getIndexInRoot(n2->getValueTree());
            
		if(i1 < i2)
			return 1;
		if(i1 > i2)
			return -1;
	}
        
	jassertfalse;
	return 0;
}


void DspNetworkListeners::DspNetworkGraphRootListener::onChangeStatic(DspNetworkGraphRootListener& l, NodeBase* n)
{
	if(n != nullptr)
		l.onRootChange(n);
}
#endif


bool ScriptnodeExceptionHandler::isInMidiProcessingContext(NodeBase* b)
{
	auto isInMidiChain = false;

	if (b != nullptr)
	{
		auto pp = b;
		isInMidiChain = b->getRootNetwork()->isPolyphonic();

		while (pp != nullptr)
		{
			isInMidiChain |= pp->getValueTree()[PropertyIds::FactoryPath].toString().contains("midichain");

			if (pp->getValueTree()[PropertyIds::FactoryPath].toString().contains("no_midi"))
			{
				isInMidiChain = false;
				break;
			}

			pp = pp->getParentNode();
		}
	}

	return isInMidiChain;
}

void ScriptnodeExceptionHandler::validateMidiProcessingContext(NodeBase* b, const PrepareSpecs& ps)
{
	if (b != nullptr && !isInMidiProcessingContext(b))
		ps.reportError(Error::NoMatchingParent, 0, 0);
}



#if USE_BACKEND
	void DspNetworkListeners::initRootListener(DspNetworkGraphRootListener* l)
	{
		auto asComponent = dynamic_cast<Component*>(l);
		jassert(asComponent != nullptr);

		Component::callRecursive<DspNetworkGraph>(asComponent->getTopLevelComponent(), [l](DspNetworkGraph* g)
		{
			g->rootBroadcaster.addListener(*l, DspNetworkGraphRootListener::onChangeStatic);
			return true;
		});
	}

	WeakReference<NodeBase> DspNetworkListeners::getSourceNodeFromComponentDrag(Component* component)
	{
		if(auto nc = component->findParentComponentOfClass<NodeComponent>())
			return nc->node.get();

		if(auto bc = dynamic_cast<DspNetworkGraph::BreadcrumbButton*>(component))
			return bc->node;

		return nullptr;
	}

	DspNetworkListeners::MacroParameterDragListener::MacroParameterDragListener(Component* c_, const std::function<Component*(DspNetworkGraph*)>& initFunction_):
	c(c_),
	initFunction(initFunction_)
{
	c->addMouseListener(this, true);
	c->setMouseCursor(ModulationSourceBaseComponent::createMouseCursor());
}

DspNetworkListeners::MacroParameterDragListener::~MacroParameterDragListener()
{
	c->removeMouseListener(this);
}

void DspNetworkListeners::MacroParameterDragListener::initialise()
{
	auto tc = c->getTopLevelComponent();
	jassert(tc != nullptr);

	Component::callRecursive<DspNetworkGraph>(tc, [&](DspNetworkGraph* g)
	{
		if(initFunction)
			sliderToDrag = initFunction(g);
		
		return true;
	});
}

void DspNetworkListeners::MacroParameterDragListener::mouseDrag(const MouseEvent& e)
{
	if(sliderToDrag == nullptr)
		initialise();

	if(sliderToDrag != nullptr)
	{
		sliderToDrag->findParentComponentOfClass<DspNetworkGraph>()->externalDragComponent = sliderToDrag;
		auto e2 = e.getEventRelativeTo(sliderToDrag);
		sliderToDrag->mouseDrag(e2);
	}
}

void DspNetworkListeners::MacroParameterDragListener::mouseUp(const MouseEvent& e)
{
	if(sliderToDrag != nullptr)
	{
		sliderToDrag->findParentComponentOfClass<DspNetworkGraph>()->externalDragComponent = nullptr;
		auto e2 = e.getEventRelativeTo(sliderToDrag);
		sliderToDrag->mouseUp(e2);
	}

	if(auto hb = dynamic_cast<HiseShapeButton*>(this->c.getComponent()))
	{
		Colour offColour(Colours::white);
		hb->setColours(offColour.withMultipliedAlpha(0.5f), offColour.withMultipliedAlpha(0.8f), offColour);
		c->repaint();
	}
}

void DspNetworkListeners::MacroParameterDragListener::mouseDown(const MouseEvent& event)
{
	initialise();

	if(auto hb = dynamic_cast<HiseShapeButton*>(this->c.getComponent()))
	{
		Colour onColour(SIGNAL_COLOUR);
		hb->setColours(onColour.withAlpha(0.8f), onColour, onColour);
		c->repaint();
	}
}

Component* DspNetworkListeners::MacroParameterDragListener::findModulationDragComponent(DspNetworkGraph* g,
	const ValueTree& nodeTree)
{
	auto copy = nodeTree;

	bool wantsRebuild = false;

	valuetree::Helpers::forEachParent(copy, [&](ValueTree& v)
	{
		if(v.getType() == PropertyIds::Node)
		{
			wantsRebuild |= (bool)v[PropertyIds::Folded];
			v.setProperty(PropertyIds::Folded, false, g->network->getUndoManager());
		}

		return false;
	});

	if(wantsRebuild)
	{
		g->rebuildNodes();
	}

	ModulationSourceBaseComponent* c = nullptr;

	Component::callRecursive<ModulationSourceBaseComponent>(g, [&](ModulationSourceBaseComponent* p)
	{
		if(p->findParentComponentOfClass<NodeComponent>()->node->getValueTree() == nodeTree)
		{
			c = p;
			return true;
		}
			
		return false;
	});

	return c;
}

Component* DspNetworkListeners::MacroParameterDragListener::findSliderComponent(DspNetworkGraph* g, int parameterIndex)
{
	if(g->isShowingRootNode())
	{
		g->root->node->getValueTree().setProperty(PropertyIds::ShowParameters, true, g->network->getUndoManager());

		Array<MacroParameterSlider*> sliders;

		Component::callRecursive<MacroParameterSlider>(g, [&](MacroParameterSlider* s)
		{
			sliders.addIfNotAlreadyThere(s);
			return false;
		});

		return sliders[parameterIndex]->getDragComponent();
	}
	else
	{
		auto bc = g->breadcrumbs.getLast();

		bc->setIsDraggingParameter(parameterIndex);
		return bc;
	}

	
}


void DspNetworkListeners::PatchAutosaver::removeDanglingConnections(ValueTree& v)
{
	valuetree::Helpers::forEach(v, [v](ValueTree& c)
	{
		auto nodeExists = [v](const String& id)
		{
			return cppgen::ValueTreeIterator::forEach(v, [id](ValueTree& n)
			{
				if (n.getType() == PropertyIds::Node)
				{
					if (n[PropertyIds::ID].toString() == id)
						return true;
				}

				return false;
			}, valuetree::Helpers::IterationType::ChildrenFirst);
		};

		if (c.getType() == PropertyIds::Property && c[PropertyIds::ID].toString() == PropertyIds::Connection.toString())
		{
			// A global cable will also store its cable ID as Connection property so we need to avoid stripping this
			// vital information...
			auto isGlobalCableConnection = c.getParent().getParent()[PropertyIds::FactoryPath].toString().startsWith("routing.global");

			if (!isGlobalCableConnection)
			{
				auto idList = StringArray::fromTokens(c[PropertyIds::Value].toString(), ";", "");

				int numBefore = idList.size();

				for (int i = 0; i < idList.size(); i++)
				{
					if (!nodeExists(idList[i]))
						idList.remove(i--);
				}

				if (idList.size() != numBefore)
				{
					c.setProperty(PropertyIds::Value, idList.joinIntoString(";"), nullptr);
				}
			}
		}

		return false;
	}, valuetree::Helpers::IterationType::ChildrenFirst);
}

bool DspNetworkListeners::PatchAutosaver::stripValueTree(ValueTree& v)
{
	
	// Remove all child nodes from a project node
	// (might be a leftover from the extraction process)
	if (v.getType() == PropertyIds::Node && v[PropertyIds::FactoryPath].toString().startsWith("project"))
	{
		v.removeChild(v.getChildWithName(PropertyIds::Nodes), nullptr);

		for (auto p : v.getChildWithName(PropertyIds::Parameters))
			p.removeChild(p.getChildWithName(PropertyIds::Connections), nullptr);
	}

	auto propChild = v.getChildWithName(PropertyIds::Properties);

	// Remove all properties with the default value
	for (int i = 0; i < propChild.getNumChildren(); i++)
	{
		if (removePropIfDefault(propChild.getChild(i), PropertyIds::IsVertical, 1))
			propChild.removeChild(i--, nullptr);
	}

	removeIfNoChildren(propChild);

	for (auto id : PropertyIds::Helpers::getDefaultableIds())
		removeIfDefault(v, id, PropertyIds::Helpers::getDefaultValue(id));

	removeIfDefined(v, PropertyIds::Value, PropertyIds::Automated);
	removeIfDefined(v, PropertyIds::Value, PropertyIds::AutomatedExternal);

	if(v.hasProperty(PropertyIds::DefaultValue) && v[PropertyIds::DefaultValue] == v[PropertyIds::Value])
		v.removeProperty(PropertyIds::DefaultValue, nullptr);

	removeIfNoChildren(v.getChildWithName(PropertyIds::Bookmarks));
	removeIfNoChildren(v.getChildWithName(PropertyIds::ModulationTargets));

	return false;
}
#endif

DspNetwork::FaustManager::FaustManager(DspNetwork& n) :
	lastCompileResult(Result::ok()),
	processor(dynamic_cast<Processor*>(n.getScriptProcessor()))
{

}

void DspNetwork::FaustManager::sendPostCompileMessage()
{
	for (auto l : listeners)
	{
		if (l != nullptr)
		{
			l->faustCodeCompiled(lastCompiledFile, lastCompileResult);
		}
	}
}

void DspNetwork::FaustManager::addFaustListener(FaustListener* l)
{
	{
		hise::SimpleReadWriteLock::ScopedWriteLock sl(listenerLock);
		listeners.addIfNotAlreadyThere(l);
	}

	l->faustFileSelected(currentFile);
	l->faustCodeCompiled(lastCompiledFile, lastCompileResult);
}

void DspNetwork::FaustManager::removeFaustListener(FaustListener* l)
{
	hise::SimpleReadWriteLock::ScopedWriteLock sl(listenerLock);
	listeners.removeAllInstancesOf(l);
}

void DspNetwork::FaustManager::setSelectedFaustFile(Component* c, const File& f, NotificationType n)
{
#if USE_BACKEND
	GET_BACKEND_ROOT_WINDOW(c)->addEditorTabsOfType<FaustEditorPanel>();
#endif

	currentFile = f;

	if (n != dontSendNotification)
	{
		hise::SimpleReadWriteLock::ScopedReadLock sl(listenerLock);

		for (auto l : listeners)
		{
			if (l != nullptr)
			{
				l->faustFileSelected(currentFile);
			}
		}
	}
}

void DspNetwork::FaustManager::sendCompileMessage(const File& f, NotificationType n)
{
	WeakReference<FaustManager> safeThis(this);

	lastCompiledFile = f;
	lastCompileResult = Result::ok();

	{
		hise::SimpleReadWriteLock::ScopedReadLock sl(listenerLock);

		for (auto l : listeners)
		{
			if (l != nullptr)
				l->preCompileFaustCode(lastCompiledFile);
		}
	}
	

	auto pf = [safeThis, n](Processor* p)
	{
		if (safeThis == nullptr)
			return SafeFunctionCall::Status::nullPointerCall;

		auto file = safeThis->lastCompiledFile;

		p->getMainController()->getSampleManager().setCurrentPreloadMessage("Compile Faust file " + file.getFileNameWithoutExtension());

		{
			Array<WeakReference<FaustListener>> thisListeners;
			thisListeners.ensureStorageAllocated(safeThis->listeners.size());

			{
				hise::SimpleReadWriteLock::ScopedReadLock sl(safeThis->listenerLock);

				for (auto l : safeThis->listeners)
				{
					if (l != nullptr)
						thisListeners.add(l);
				}
			}

			for (auto l : thisListeners)
			{
				if (l != nullptr)
				{
					auto thisOk = l->compileFaustCode(file);

					if (!thisOk.wasOk())
					{
						safeThis->lastCompileResult = thisOk;
						break;
					}
				}
			}
		}
		
		if (n != dontSendNotification)
		{
			SafeAsyncCall::call<FaustManager>(*safeThis, [](FaustManager& m)
			{
				m.sendPostCompileMessage();
			});
		}

		return SafeFunctionCall::OK;
	};

	

	processor->getMainController()->getKillStateHandler().killVoicesAndCall(processor, pf, 
		MainController::KillStateHandler::TargetThread::SampleLoadingThread);
}




}


