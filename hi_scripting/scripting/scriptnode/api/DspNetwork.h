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

#pragma once

namespace hise
{
#if !USE_BACKEND
	struct FrontendHostFactory;
#endif
}

namespace scriptnode
{
using namespace juce;
using namespace hise;

struct DspNetworkPathFactory : public PathFactory
{
	String getId() const override { return "Scriptnode Toolbar"; }

	Path createPath(const String& url) const override;
	Array<Description> getDescription() const override;

};

struct NodeComponentFactory : public PathFactory
{
	static Component* createComponent(NodeBase* node);

	String getId() const;;

	Array<Description> getDescription() const override;

	Path createPath(const String& id) const override;
};

struct NodeFactory;

struct DeprecationChecker
{
	enum class DeprecationId
	{
		OK,
		OpTypeNonSet,
		ConverterNotIdentity,
		numDeprecationIds
	};

	DeprecationChecker(DspNetwork* n_, ValueTree v_);

	static String getErrorMessage(int id);

	DspNetwork* n;
	ValueTree v;
	bool notOk = false;

	void throwIf(DeprecationId id);

	bool check(DeprecationId id);
};



class ScriptnodeExceptionHandler
{
	struct Item
	{
		bool operator==(const Item& other) const;

		String toString() const;

		WeakReference<NodeBase> node;
		Error error;
		String customErrorMessage;
		bool preparation = false;
		
	};

public:

	static bool isInMidiProcessingContext(NodeBase* b);

	static void validateMidiProcessingContext(NodeBase* b, const PrepareSpecs& ps);

	bool isOk() const noexcept;

	void addCustomError(NodeBase* n, Error::ErrorCode c, const String& errorMessage);

	void addError(NodeBase* n, Error e, const String& errorMessage = {}, bool preparation = false);

	/** Some parameter setters synchronously reprepare their wrapped node. Include the setter itself. */
	template <typename Function> bool runPreparation(NodeBase* n, PrepareSpecs specs, Function&& prepare)
	{
		PolyHandler::ScopedPrepareError scope(specs.voiceIndex);
		PolyHandler::ScopedPrepareError::ScopedNode node(scope);
		ScopedErrorDetector detector(specs);
		try
		{
			prepare();
		}
		catch (const Error& e)
		{
			// Legacy native validators can still throw until migrated to PrepareSpecs.
			if (specs.voiceIndex != nullptr)
				specs.reportError(e.error, e.expected, e.actual);
			else
				node.first = e;
		}

		updatePrepareError(n, node.first);
		return node.first.isOk() && detector.isOk();
	}

	void removeError(NodeBase* n, Error::ErrorCode errorToRemove=Error::numErrorCodes);
	bool canBeAutofixed(NodeBase* node, Error error);

	void autofix(NodeBase* node);

	bool autofixFirstError(String& fixedNodeId, String& beforeError, String& afterError);

	static String getErrorMessage(Error e);

	String getErrorMessage(const NodeBase* n = nullptr) const;

	LambdaBroadcaster<NodeBase*, Error> errorBroadcaster;

private:

	bool autofixInternal(NodeBase* n, Error::ErrorCode code);

	friend class DspNetwork;
	// Some processors call the root directly after checking isOk(). A cleared diagnostic
	// must not make a retired or partially initialised network runnable again.
	bool networkStopped = false;
	bool needsRootPrepare = false;
	bool hasFailedProjectNode() const;

	void updatePrepareError(NodeBase* n, Error error);
	void refreshNodeDiagnostic(NodeBase* n) const;
	bool canRetryPreparation() const;
	Array<Item> items;
};


class SnexSource;




/** A network of multiple DSP objects that are connected using a graph. */
class DspNetwork : public ConstScriptingObject,
				   public Timer,
				   public AssignableObject,
				   public ControlledObject,
				   public NodeBase::Holder
{
public:

	struct AnonymousNodeCloner
	{
		AnonymousNodeCloner(DspNetwork& p, NodeBase::Holder* other);

		~AnonymousNodeCloner();

		NodeBase::Ptr clone(NodeBase::Ptr p);

		DspNetwork& parent;
		WeakReference<NodeBase::Holder> prevHolder;
	};

	struct VoiceSetter
	{
		VoiceSetter(DspNetwork& p, int newVoiceIndex):
			internalSetter(*p.getPolyHandler(), newVoiceIndex)
		{}

	private:

		const snex::Types::PolyHandler::ScopedVoiceSetter internalSetter;
	};

	struct NoVoiceSetter
	{
		NoVoiceSetter(DspNetwork& p):
			internalSetter(*p.getPolyHandler())
		{}

	private:

		const snex::Types::PolyHandler::ScopedAllVoiceSetter internalSetter;
	};

    struct IdChange
    {
		bool operator==(const IdChange& other) const
		{
			return oldId == other.oldId && newId == other.newId;
		}

        String oldId;
        String newId;
    };
    
	class Holder: public RuntimeTargetHolder
	{
	public:

		Holder();

		virtual ~Holder();;

		DspNetwork* getOrCreate(const ValueTree& v);

        void unload();
        
		DspNetwork* getOrCreate(const String& id);
		StringArray getIdList();
		void saveNetworks(ValueTree& d) const;
		void restoreNetworks(const ValueTree& d);

		ProcessorMetadata withDynamicParametersFromNetwork(const ProcessorMetadata& pn, int numMods, int offset) const;

		virtual bool isPolyphonic() const;;

		void clearAllNetworks();

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
		/** Rebuild the processor's SNEX-backed networks on F5 under voice suspension. */
		hise::UriError recompileGraphs();
		/** Stop processing without losing the source or active selection needed by F5. */
		void stopGraphsForRetry();

		struct LiveCableProbe
		{
			String placementId;
			hise::UriLocation location;
			double value;
		};

		/** Message-thread snapshot. Returns false if the active network is being replaced. */
		bool readLiveCableProbes(const String& uri, std::vector<LiveCableProbe>& result, String& debugGraph);
#endif

		void setActiveNetwork(DspNetwork* n);

		ScriptParameterHandler* getCurrentNetworkParameterHandler(const ScriptParameterHandler* contentHandler) const;

		DspNetwork* getActiveOrDebuggedNetwork() const;

		DspNetwork* getActiveNetwork() const;

		void connectRuntimeTargets(Processor* p) override;
		void disconnectRuntimeTargets(Processor* p) override;

		ExternalDataHolder* getExternalDataHolder();

		void setExternalDataHolderToUse(ExternalDataHolder* newHolder);

		void setVoiceKillerToUse(snex::Types::VoiceResetter* vk_);

		virtual ModulatorChain::ExtraModulatorRuntimeTargetSource* getExtraModulationHandler() { return nullptr; }

		SimpleReadWriteLock& getNetworkLock();

		DspNetwork* getDebuggedNetwork();;
		const DspNetwork* getDebuggedNetwork() const;;

		void toggleDebug();

		void initialiseProjectDll(MainController* mc);

		static void onDllReload(Holder& h, const std::pair<dll::ProjectDll*, dll::ProjectDll*>& update);

		dll::ProjectDll::Ptr projectDll;

		LambdaBroadcaster<Holder*> dllRebuildBroadcaster;

	protected:

		SimpleReadWriteLock connectLock;

		WeakReference<snex::Types::VoiceResetter> vk;

		ExternalDataHolder* dataHolder = nullptr;

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
		StringArray failedGraphIds; // Retry failed dropdown graphs on F5 without retaining stale DSP.
#endif
		WeakReference<DspNetwork> debuggedNetwork;
		WeakReference<DspNetwork> activeNetwork;

		ReferenceCountedArray<DspNetwork> networks;

		JUCE_DECLARE_WEAK_REFERENCEABLE(Holder);
	};

	DspNetwork(ProcessorWithScriptingContent* p, ValueTree data, bool isPolyphonic,
	           ExternalDataHolder* dataHolder = nullptr
#if USE_BACKEND
	           , dll::SnobCollection::Ptr local = nullptr
#endif
	);
	~DspNetwork();

	

	/** The faust manager will handle the IDE editing features by sending out compilation and selection messages to its registered listeners. */
    struct FaustManager
    {
        struct FaustListener
        {
            virtual ~FaustListener() {};
            
            /** This message will be sent out synchronously when the faust file is selected for editing. */
            virtual void faustFileSelected(const File& f) = 0;
            
			/** This message will be sent out synchronously before compileFaustCode and can be overriden to indicate a pending compilation. */
			virtual void preCompileFaustCode(const File& f) {};

            /** This message is sent out on the sample loading thread when the faust code needs to be recompiled. */
            virtual Result compileFaustCode(const File& f) = 0;
            
            /** This message will be sent out on the message thread after the faust code was recompiled. */
            virtual void faustCodeCompiled(const File& f, const Result& compileResult) = 0;
            
            JUCE_DECLARE_WEAK_REFERENCEABLE(FaustListener);
        };
        
        /** Adds a listener and calls all messages with the current state. */
        void addFaustListener(FaustListener* l);
        
        /** Removes a listener. */
        void removeFaustListener(FaustListener* l);
        
        /** Call this function when you want to set a FAUST file to be selected for editing.
            There is only a single edited file per faust_manager instance and the listeners
            will receive a message that the edited file changed.
        */
        void setSelectedFaustFile(Component* c, const File& f, NotificationType n);
        
        /** Send a message that this file is about to be compiled.
            The listeners will be called with `compileFaustCode()` which can be override
            to implement the actual compilation.
         
            After the compilation the `faustCodeCompiled()` function will be called with the
            file and the compile result.
        */
        void sendCompileMessage(const File& f, NotificationType n);
        
        FaustManager(DspNetwork& n);;
        
        virtual ~FaustManager() {};
        
    private:
        
		hise::SimpleReadWriteLock listenerLock;

		void sendPostCompileMessage();

        Result lastCompileResult;
        File currentFile;
        File lastCompiledFile;
        
		WeakReference<Processor> processor;

        Array<WeakReference<FaustListener>> listeners;
        
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FaustManager);
		JUCE_DECLARE_WEAK_REFERENCEABLE(FaustManager);
    } faustManager;
    
#if HISE_INCLUDE_SNEX
	struct CodeManager
	{
		CodeManager(DspNetwork& p);

		struct SnexSourceCompileHandler : public snex::ui::WorkbenchData::CompileHandler,
		                                  public ControlledObject,
		                                  public Thread
		{
			using TestBase = snex::ui::WorkbenchData::TestRunnerBase;
			
			struct SnexCompileListener
			{
				virtual ~SnexCompileListener();;

				/** This is called directly after the compilation (if it was OK) and can 
				    be used to run the test and update the UI display. */
				virtual void postCompileSync() = 0;

				JUCE_DECLARE_WEAK_REFERENCEABLE(SnexCompileListener);
			};

			SnexSourceCompileHandler(snex::ui::WorkbenchData* d, ProcessorWithScriptingContent* sp_);;

            ~SnexSourceCompileHandler();

			void processTestParameterEvent(int parameterIndex, double value) final override;;
            Result prepareTest(PrepareSpecs ps, const Array<snex::ui::WorkbenchData::TestData::ParameterEvent>& initialParameters) final override;
			;
			void processTest(ProcessDataDyn& data) final override;;

			void run() override;

			void postCompile(ui::WorkbenchData::CompileResult& lastResult) override;

			bool triggerCompilation() override;
			
			/** This returns the mutex used for synchronising the compilation. 
			
				Any access to a JIT compiled function must be locked using a read lock.

				The write lock will be held for a short period before compiling (where you need to reset 
				the state) and then after the compilation where you need to setup the object.
			*/
			SimpleReadWriteLock& getCompileLock();

			void addCompileListener(SnexCompileListener* l);

			void removeCompileListener(SnexCompileListener* l);

			void setTestBase(TestBase* ownedTest);

		private:

			std::atomic<bool> runTestNext = false;

			ScopedPointer<TestBase> test;

			ProcessorWithScriptingContent* sp;

			hise::SimpleReadWriteLock compileLock;

			Array<WeakReference<SnexCompileListener>> compileListeners;
		};

		snex::ui::WorkbenchData::Ptr getOrCreate(const Identifier& typeId, const Identifier& classId);

		ValueTree getParameterTree(const Identifier& typeId, const Identifier& classId);

		StringArray getClassList(const Identifier& id, const String& fileExtension = "*.h");

	private:

		struct Entry
		{
			Entry(const Identifier& t, const File& targetFile, ProcessorWithScriptingContent* sp);

			Entry(const Identifier& t, const ExternalScriptFile::Ptr& embeddedFile, ProcessorWithScriptingContent* sp);

			const Identifier type;
			const File parameterFile;

			ScopedPointer<snex::ui::WorkbenchData::CodeProvider> cp;

			snex::ui::WorkbenchData::Ptr wb;

			void parameterAddedOrRemoved(ValueTree, bool);

			void propertyChanged(ValueTree, Identifier);

			ValueTree parameterTree;
			
		private:

			ExternalScriptFile::ResourceType resourceType;

			void init(snex::ui::WorkbenchData::CodeProvider* codeProvider, const ValueTree& pTree, ProcessorWithScriptingContent* sp);

			void updateFile();

			ExternalScriptFile::Ptr parameterExternalFile;

			valuetree::ChildListener pListener;
			valuetree::RecursivePropertyListener propListener;
		};

		OwnedArray<Entry> entries;

		File getCodeFolder() const;

		DspNetwork& parent;
	} codeManager;
#endif

	void setNumChannels(int newNumChannels);

	void createAllNodesOnce();

	Identifier getObjectName() const override { return "DspNetwork"; };

	String getDebugName() const override { return "DspNetwork"; }
	String getDebugValue() const override { return getId(); }
	
	NodeBase* getNodeForValueTree(const ValueTree& v, bool createIfDoesntExist=true);
	NodeBase::List getListOfUnconnectedNodes() const;

	ValueTree getListOfAvailableModulesAsTree() const;

	StringArray getListOfAllAvailableModuleIds() const;
	StringArray getListOfUsedNodeIds() const;
	StringArray getListOfUnusedNodeIds() const;
	StringArray getListOfLocalCableIds() const;
	StringArray getFactoryList() const;

	void assign(const int, var newValue) override { reportScriptError("Can't assign to this expression"); };

	var getAssignedValue(int index) const override;

	int getCachedIndex(const var &indexExpression) const override;

	NodeBase::Holder* getCurrentHolder() const;

	void registerOwnedFactory(NodeFactory* ownedFactory);

	void onDllReload(const std::pair<dll::ProjectDll*, dll::ProjectDll*>& update);

	NodeBase::List getListOfNodesWithPath(const NamespacedIdentifier& id, bool includeUnusedNodes);

	template <class T> NodeBase::List getListOfNodesWithType(bool includeUsedNodes)
	{
		NodeBase::List list;

		for (auto n : nodes)
		{
			if ((includeUsedNodes || isInSignalPath(n)) && dynamic_cast<T*>(n) != nullptr)
				list.add(n);
		}

		return list;
	}

	void reset();

	void handleHiseEvent(HiseEvent& e);

	void process(ProcessDataDyn& data);

	void process(AudioSampleBuffer& b, HiseEventBuffer* e);

	bool isPolyphonic() const { return isPoly; }
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	bool hasGraphSource() const { return graphSource != nullptr; }
	bool isGraphDebugging() const;
	void setGraphDebugging(bool enabled);
	void switchGraphBackend(NodeBase& node, snex::SnexSession& session, bool useInterpreter);
	void stopGraph();
	UriLocation getProjectNodeSource(NodeBase* node);
#endif

	bool hasTail() const;

	bool isSuspendedOnSilence() const;

	bool handleModulation(double& v);

	Identifier getParameterIdentifier(int parameterIndex);

	// ===============================================================================

	/** Defines whether the UI controls of this script control the parameters or regular script callbacks. */
	void setForwardControlsToParameters(bool shouldForward);

	/** Initialise processing of all nodes. */
	void prepareToPlay(double sampleRate, double blockSize);

	/** Process the given channel array with the node network. */
	void processBlock(var data);

	/** Creates and returns a node with the given path (`factory.node`). If a node with the id already exists, it returns this node. */
	var create(String path, String id);

	/** Creates a node, names it automatically and adds it at the end of the given parent. */
	var createAndAdd(String path, String id, var parent);

	/** Creates multiple nodes from the given JSON object. */
	var createFromJSON(var jsonData, var parent);

	/** Returns a reference to the node with the given id. */
	var get(var id) const;

	/** Removes all nodes. */
	void clear(bool removeNodesFromSignalChain, bool removeUnusedNodes);

	/** Undo the last action. */
	bool undo();

	void checkValid() const;

	bool isBeingDebugged() const;

	/** Creates a test object for this network. */
	var createTest(var testData);

	/** Deletes the node if it is not in a signal path. */
	bool deleteIfUnused(String id);

	/** Sets the parameters of this node according to the JSON data. */
	bool setParameterDataFromJSON(var jsonData);

	/** Injects a test signal to the given container and executes a callback when the next buffer was processed. */
	bool injectAndProbe(const var& injectData, const var& reportCallback);

	Array<Parameter*> getListOfProbedParameters();

	String getId() const { return data[PropertyIds::ID].toString(); }

	ValueTree getValueTree() const { return data; };

	SimpleReadWriteLock& getConnectionLock() { return parentHolder->getNetworkLock(); }
	bool updateIdsInValueTree(ValueTree& v, StringArray& usedIds);
	NodeBase* createFromValueTree(bool createPolyIfAvailable, ValueTree d, bool forceCreate=false);
	bool isInSignalPath(NodeBase* b) const;

	ReferenceCountedObject* getLocalCableManager() const { return localCableManager.getObject(); }

	Component* createLocalCableListItem(const String& id) const;
	
	bool isCurrentlyRenderingVoice() const noexcept { return isPolyphonic() && getPolyHandler()->getVoiceIndex() != -1; }

	bool isRenderingFirstVoice() const noexcept { return !isPolyphonic() || getPolyHandler()->getVoiceIndex() == 0; }

    bool isInitialised() const noexcept { return initialised; };

	bool isForwardingControlsToParameters() const;

	bool checkAllowCompilationFlag(NodeBase* n, bool requiredValue);

	PrepareSpecs getCurrentSpecs() const { return currentSpecs; }

	NodeBase* getNodeWithId(const String& id) const;

	void checkIfDeprecated();

	Result checkBeforeCompilation();

	struct SelectionListener
	{
		virtual ~SelectionListener() {};
		virtual void selectionChanged(const NodeBase::List& selection) = 0;

		JUCE_DECLARE_WEAK_REFERENCEABLE(SelectionListener);
	};

	void addSelectionListener(SelectionListener* l) { if(selectionUpdater != nullptr) selectionUpdater->listeners.addIfNotAlreadyThere(l); }
	void removeSelectionListener(SelectionListener* l) { if(selectionUpdater != nullptr) selectionUpdater->listeners.removeAllInstancesOf(l); }

	bool isSelected(NodeBase* node) const { return selection.isSelected(node); }

	void deselect(NodeBase* node);

	void deselectAll() { selection.deselectAll(); }

	void addToSelection(NodeBase* node, ModifierKeys mods);

	SelectedItemSet<NodeBase::Ptr>& getRawSelection() { return selection; };

	NodeBase::List getSelection() const { return selection.getItemArray(); }

	static Image createScreenshot(Component* root, float scaleFactor);

	static bool gotoUriLocation(UriLocation::Owner* owner, Component* c, const UriLocation& l);

    void zoomToSelection(Component* c);

	void fillSnexObjects(StringArray& indexList);

	static scriptnode::dll::FactoryBase* createStaticFactory();

#if HISE_INCLUDE_RT_NEURAL
	static void registerStaticNeuralNetworks(hise::NeuralNetwork::Factory* f);
#endif

	struct NetworkParameterHandler : public hise::ScriptParameterHandler
	{
		int getNumParameters() const final override { return root->getNumParameters(); }
		Identifier getParameterId(int index) const final override
		{
			return Identifier(root->getParameterFromIndex(index)->getId());
		}

		int getParameterIndexForIdentifier(const Identifier& id) const final override
		{
			for(int i = 0; i < root->getNumParameters(); i++)
			{
				if (root->getId() == id.toString())
					return i;
			}

			return -1;
		}

		float getParameter(int index) const final override
		{
			if(isPositiveAndBelow(index, getNumParameters()))
				return (float)root->getParameterFromIndex(index)->getValue();

			return 0.0f;
		}

		void setParameter(int index, float newValue) final override
		{
			if(isPositiveAndBelow(index, getNumParameters()))
				root->getParameterFromIndex(index)->setValueAsync((double)newValue);
		}

		NodeBase::Ptr root;
	} networkParameterHandler;

	ValueTree cloneValueTreeWithNewIds(const ValueTree& treeToClone, Array<IdChange>& idChanges, bool changeIds);

	/** Resizes a container.clone without exposing its implementation type outside this module. */
	Result setNumCloneNodes(const String& nodeId, int numClones, bool& changed,
		UndoManager* undoManager, const Array<ValueTree>* restoreTrees = nullptr);

	void setEnableUndoManager(bool shouldBeEnabled);

	ScriptnodeExceptionHandler& getExceptionHandler()
	{
		return exceptionHandler;
	}

	const ScriptnodeExceptionHandler& getExceptionHandler() const
	{
		return exceptionHandler;
	}

	//int* getVoiceIndexPtr() { return &voiceIndex; }

	void timerCallback() override
	{
		um.beginNewTransaction();
	}

	

	void changeNodeId(ValueTree& c, const String& oldId, const String& newId, UndoManager* um);

	UndoManager* getUndoManager(bool returnIfPending=false);

	double getOriginalSampleRate() const noexcept { return originalSampleRate; }

	Array<WeakReference<SnexSource>>& getSnexObjects() 
	{
		return snexObjects;
	}

	ExternalDataHolder* getExternalDataHolder() { return dataHolder; }

	

	void setExternalDataHolder(ExternalDataHolder* newHolder)
	{
		dataHolder = newHolder;
	}

	bool& getCpuProfileFlag() { return enableCpuProfiling; };

	void setVoiceKiller(VoiceResetter* newVoiceKiller)
	{
		if (isPolyphonic())
			getPolyHandler()->setVoiceResetter(newVoiceKiller);	
	}

	ScriptParameterHandler* getCurrentParameterHandler();

	Holder* getParentHolder() { return parentHolder; }

	PolyHandler* getPolyHandler();

	const PolyHandler* getPolyHandler() const;

	ModValue& getNetworkModValue() { return networkModValue; }

	void addPostInitFunction(const std::function<bool(void)>& f)
	{
		postInitFunctions.add(f);
	}

	void runPostInitFunctions();

	static void initKeyPresses(Component* root);

	

    bool isSignalDisplayEnabled() const { return signalDisplayEnabled; }
    
    void setSignalDisplayEnabled(bool shouldBeEnabled);

	String getNonExistentId(String id, StringArray& usedIds) const;

	const modulation::ParameterProperties& getParameterProperties() const noexcept { return dynamicParameterProperties.data; }

private:

	var lastInjector;

	struct DynamicParameterModulationProperties
	{
		DynamicParameterModulationProperties(DspNetwork& parent_):
		  parent(parent_)
		{}

		void shutdown()
		{
			shutdownCalled = true;
			data.reset();
			propertyListener.shutdown();
			blockSizeListener.shutdown();
			connectionListener.shutdown();
		}

		void init();

		void refreshIdAndColours();

		void refreshConnections();

		void refreshProcessSpecs();

		bool shutdownCalled = false;
		DspNetwork& parent;
		scriptnode::modulation::ParameterProperties data;
		valuetree::RecursivePropertyListener propertyListener;
		valuetree::PropertyListener blockSizeListener;
		valuetree::RecursiveTypedChildListener connectionListener;
	} dynamicParameterProperties;

	String initialId;

	void checkId(const Identifier& id, const var& newValue);

	void updateRootParameters(const ValueTree& v, bool wasAdded);

	valuetree::PropertyListener idGuard;

	valuetree::ChildListener rootParameterListener;

    bool signalDisplayEnabled = false;
    
	Array<std::function<bool()>> postInitFunctions;

	ModValue networkModValue;

	bool enableCpuProfiling = false;

	WeakReference<ExternalDataHolder> dataHolder;

	PrepareSpecs currentSpecs;

	Array<WeakReference<SnexSource>> snexObjects;

	double originalSampleRate = 0.0;

	ScriptnodeExceptionHandler exceptionHandler;
	void disconnectNodes();
	void stopNetwork();

#if USE_BACKEND
	bool enableUndo = true;
#else
	// disable undo on compiled plugins unless explicitely stated
	bool enableUndo = false; 
#endif

	bool forwardControls = true;

	UndoManager um;

	const bool isPoly;

	CachedValue<bool> hasTailProperty;
	CachedValue<bool> canBeSuspendedProperty;

	snex::Types::DllBoundaryTempoSyncer tempoSyncer;
	snex::Types::PolyHandler polyHandler;

	SelectedItemSet<NodeBase::Ptr> selection;

	struct SelectionUpdater : public ChangeListener
	{
		SelectionUpdater(DspNetwork& parent_);
		~SelectionUpdater();

		void changeListenerCallback(ChangeBroadcaster* ) override;

		Array<WeakReference<SelectionListener>> listeners;

		DspNetwork& parent;

		valuetree::RecursiveTypedChildListener deleteChecker;
	};

    bool initialised = false;
    
	ScopedPointer<SelectionUpdater> selectionUpdater;

	OwnedArray<NodeFactory> ownedFactories;

	Array<WeakReference<NodeFactory>> nodeFactories;

	

	valuetree::RecursiveTypedChildListener exceptionResetter;

    valuetree::RecursiveTypedChildListener sortListener;

#if USE_BACKEND
	dll::SnobCollection::Ptr localSnobs;
#endif
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	struct GraphSourceSynchroniser;
	std::shared_ptr<GraphSourceSynchroniser> graphSource;
	void prepareGraph();
#endif

	WeakReference<Holder> parentHolder;

	ValueTree data;

	float* currentData[NUM_MAX_CHANNELS];
	friend class DspNetworkGraph;

	var localCableManager;

	struct Wrapper;

	DynamicObject::Ptr loader;

	WeakReference<NodeBase::Holder> currentNodeHolder;

	bool createAnonymousNodes = false;
    
	JUCE_DECLARE_WEAK_REFERENCEABLE(DspNetwork);
};


struct HostHelpers
{
    struct NoExtraComponent
    {
        static Component* createExtraComponent(void* , PooledUIUpdater*) { return nullptr; }
    };
    
	static int getNumMaxDataObjects(const ValueTree& v, snex::ExternalData::DataType t);

	static void setNumDataObjectsFromValueTree(OpaqueNode& on, const ValueTree& v);
};

class Parameter;

struct InjectHelpers
{
	enum class State
	{
		WaitingForInjection,
		WaitingForProbe,
		WaitingForReport,
		Done
	};

	struct ParameterInjector: public ReferenceCountedObject
	{
		using Ptr = ReferenceCountedObjectPtr<ParameterInjector>;

		ParameterInjector(DspNetwork* n, const var& parameterData);

		~ParameterInjector()
		{
			cleanUp();
		}

		void cleanUp();

		bool isActive() const { return injectParameters.size() > 0 && currentState == State::WaitingForInjection; }

		void processInject(ProcessDataDyn& data);

		void processProbe(ProcessDataDyn& data);

		bool reportReady() const
		{
			jassert(MessageManager::getInstance()->isThisTheMessageThread());
			return currentState == State::WaitingForReport;
		}

		struct Report
		{
			Report(int numParameters)
			{
				for (int i = 0; i < numParameters; i++)
				{
					parameterValues.push_back({ nullptr, 0.0 });
				}
			}

			var toJSON() const;

			std::vector<std::pair<ReferenceCountedObject*, double>> parameterValues;
		};

		Parameter* getParameter(const String& path);

		WeakReference<DspNetwork> network;

		var poll(bool compact);

		std::vector<std::pair<var, double>> injectParameters;
		std::vector<var> probeParameters;
		std::vector<Report> reports;

		std::vector<std::pair<var, double>> cleanupValues;

		bool probeAll;
		Result injectOk;
		State currentState = State::WaitingForInjection;
	};

	struct InjectData
	{
		

		enum class TestSignal
		{
			Silence = 0,
			Dirac,
			Noise,
			DC,
			numTestSignals
		};

		static StringArray getTestSignalNames()
		{
			return
			{
				"silence",
				"dirac",
				"noise",
				"dc"
			};
		}

		struct Report
		{
			Report()
			{
				indexOfPeak.fill(0);
				peaks.fill(Range<float>(0.0f, 0.0f));
				avg.fill(0.0f);
				silence.fill(true);
			}

			operator bool() const { return specs; }

			// Creates a DynamicObject with "specs" and "signal" fields
			var toJSON(bool processMidi) const;

			void process(ProcessDataDyn& data);

			PrepareSpecs specs;

			std::array<int, NUM_MAX_CHANNELS> indexOfPeak;
			std::array<Range<float>, NUM_MAX_CHANNELS> peaks;
			std::array<float, NUM_MAX_CHANNELS> avg;
			std::array<bool, NUM_MAX_CHANNELS> silence;
		};

		using ReportFunction = std::function<void(const Report& r)>;

		InjectData() = default;

		InjectData(const var& data);

		var toVar(NodeBase* parent) const;

		void processInject(ProcessDataDyn& data, int currentIndex);
		void processProbe(ProcessDataDyn& data, int currentIndex);

		void checkEmpty(ProcessDataDyn& data);

		bool reportReady() const;

		var poll(NodeBase* parent);

		bool isActive() const { return currentSpecs && currentState != State::Done; };

		void prepare(PrepareSpecs specs);

		void ensureStorageAllocated(int numNodes);

		void reset()
		{
			currentState = State::Done;
		}

		TestSignal signal = TestSignal::Silence;
		int injectIndex = 0;
		int probeIndex = -1;
		float gain = 1.0f;
		int64 seed = -1;
		double delayMs = 0.0;
		double predelayMs = 0.0;
		bool processMidi = false;
		bool recursive = false;

		ParameterInjector::Ptr parameterInjector;

	private:

		String errorMessage;
		PrepareSpecs currentSpecs;
		std::vector<Report> reports;
		int maxIndex = -1;

		State currentState = State::WaitingForInjection;
	};

	

	struct JSONFilter
	{
		JSONFilter(const var& filterData) :
			specs(filterData.getProperty("specs", true)),
			signal(filterData.getProperty("signal", true)),
			compact(filterData.getProperty("compact", false)),
			tree(filterData.getProperty("tree", false)),
			wildcard(filterData.getProperty("wildcard", "*").toString())
		{}

		static var createTree(const ValueTree& root);

		bool isNonStandard() const
		{
			return !specs && !signal && !compact && !tree && (wildcard != "*");
		}

		var apply(const var& fullData) const;

		const bool specs = true; // include specs (samplerate, etc)
		const bool signal = true; // include channel signals
		const bool compact = false; // reduce verbosity (channels become array of peak)
		const bool tree = true; // include dense topology tree
		const String wildcard;
	};

	struct InjectChecker : public Timer,
		public ReferenceCountedObject
	{
		InjectChecker(DspNetwork* parent_, const var& data, const var& reportCallback);

		~InjectChecker();

		void cleanup();

		void timerCallback() override;

		WeakCallbackHolder scriptCallback;
		var nativeCallback;

		Result injectOk;
		InjectData d;
		NodeBase::Ptr container;
		NodeBase::List recursiveContainers;
		NodeBase::List recursiveReadyContainers;
		DynamicObject::Ptr recursiveReportData;

		JSONFilter filter;

		ParameterInjector::Ptr paramInjector;
		var parameterData;

		WeakReference<DspNetwork> parent;
	};

	
};


#if !USE_FRONTEND

class DspNetworkGraph;

struct DuplicateHelpers
{
    static ValueTree findRoot(const ValueTree& v);

    static void removeOutsideConnections(const Array<ValueTree>& newNodes, const Array<DspNetwork::IdChange>& idChanges);

    static int getIndexInRoot(const ValueTree& v);

    // This sorts it reversed so that the index works when duplicating
    static int compareElements(const WeakReference<NodeBase>& n1, const WeakReference<NodeBase>& n2);
};

struct DspNetworkListeners
{
	struct DspNetworkGraphRootListener
	{
		virtual ~DspNetworkGraphRootListener()
		{
			
		}

		static void onChangeStatic(DspNetworkGraphRootListener& l, NodeBase* n);

		virtual void onRootChange(NodeBase* newRoot) = 0;

		JUCE_DECLARE_WEAK_REFERENCEABLE(DspNetworkGraphRootListener);
	};

	static void initRootListener(DspNetworkGraphRootListener* l);

	static WeakReference<NodeBase> getSourceNodeFromComponentDrag(Component* component);

	struct MacroParameterDragListener: public MouseListener
	{
		MacroParameterDragListener(Component* c_, const std::function<Component*(DspNetworkGraph*)>& initFunction);

		~MacroParameterDragListener();

		void initialise();
		void mouseDrag(const MouseEvent& e) override;
		void mouseUp(const MouseEvent& e) override;
		void mouseDown(const MouseEvent& event) override;

		static Component* findModulationDragComponent(DspNetworkGraph* g, const ValueTree& nodeTree);

		static Component* findSliderComponent(DspNetworkGraph* g, int parameterIndex);

		Component::SafePointer<Component> sliderToDrag;
		Component::SafePointer<Component> c;
		std::function<Component*(DspNetworkGraph*)> initFunction;
	};

	struct Base : public valuetree::AnyListener
	{
		template <bool AllowRootParameterChange> static bool isValueProperty(const ValueTree& v, const Identifier& id)
		{
			if (v.getType() == PropertyIds::Parameter && id == PropertyIds::Value)
			{
				if (AllowRootParameterChange)
				{
					auto possibleRoot = v.getParent().getParent().getParent();

					if (possibleRoot.getType() == PropertyIds::Network)
						return false;
				}

				return !(v[PropertyIds::Automated] || v[PropertyIds::AutomatedExternal]);
			}

			return true;
		}

		Base(DspNetwork* n, bool isSync) :
			AnyListener(isSync ? valuetree::AsyncMode::Synchronously : valuetree::AsyncMode::Asynchronously),
			network(n),
			creationTime(Time::getMillisecondCounter())
		{}

		void postInit(bool sync)
		{
			if(!sync)
				setMillisecondsBetweenUpdate(1000);

			setRootValueTree(network->getValueTree());
		}

		virtual ~Base()
		{

		}

		void anythingChanged(CallbackType cb) override
		{
			auto t = Time::getMillisecondCounter();

			if ((t - creationTime) < 2000)
				return;

			changed = true;
			networkChanged();
		}

		virtual bool isChanged() const { return changed; }
		virtual void networkChanged() = 0;

	protected:

		uint32 creationTime;

		bool changed = false;
		WeakReference<DspNetwork> network;
	};

	struct LambdaAtNetworkChange : public Base
	{
		LambdaAtNetworkChange(scriptnode::DspNetwork* n) :
			Base(n, true)
		{
			setPropertyCondition(Base::isValueProperty<true>);
			postInit(true);
		}

		void networkChanged() override
		{
			if (additionalCallback)
				additionalCallback();
		}

		std::function<void()> additionalCallback;
	};

	struct PatchAutosaver : public Base
	{
		PatchAutosaver(scriptnode::DspNetwork* n, const File& directory) :
			Base(n, false)
		{
			setPropertyCondition(Base::isValueProperty<false>);
			postInit(false);

			auto id = "autosave_" + n->getRootNode()->getId();
			d = directory.getChildFile(id).withFileExtension("xml");
		}

		~PatchAutosaver()
		{
			if (d.existsAsFile())
				d.deleteFile();
		}

		bool isChanged() const override { return Base::isChanged() && d.existsAsFile(); }

		void closeAndDelete(bool forceDelete)
		{
			if (changed || forceDelete)
			{
				anythingChanged(valuetree::AnyListener::PropertyChange);

				auto ofile = d.getSiblingFile(network->getRootNode()->getId()).withFileExtension(".xml");
				auto backup = ofile.loadFileAsString();
				auto ok = ofile.deleteFile();

				if(ok)
					ok = d.moveFileTo(ofile);

				if (!ok)
					ofile.replaceWithText(backup);

				creationTime = Time::getMillisecondCounter();
			}
		}

		void networkChanged() override
		{
			auto saveCopy = network->getValueTree().createCopy();

			DspNetworkListeners::PatchAutosaver::removeDanglingConnections(saveCopy);

			valuetree::Helpers::forEach(saveCopy, stripValueTree);

			auto xml = saveCopy.createXml();

			d.replaceWithText(xml->createDocument(""));
		}

	private:

		static void removeIfDefault(ValueTree v, const Identifier& id, const var& defaultValue)
		{
			if (v[id] == defaultValue)
				v.removeProperty(id, nullptr);
		};

		static bool removePropIfDefault(ValueTree v, const Identifier& id, const var& defaultValue)
		{
			if (v[PropertyIds::ID].toString() == id.toString() &&
				v[PropertyIds::Value] == defaultValue)
			{
				return true;
			}

			return false;
		};

		static void removeIfNoChildren(ValueTree v)
		{
			if (v.isValid() && v.getNumChildren() == 0)
				v.getParent().removeChild(v, nullptr);
		}

		static void removeIfDefined(ValueTree v, const Identifier& id, const Identifier& definedId)
		{
			if (v.hasProperty(definedId))
				v.removeProperty(id, nullptr);
		}

	public:

		static void removeDanglingConnections(ValueTree& v);

		static bool stripValueTree(ValueTree& v);

		File d;
	};
};
#endif



}


