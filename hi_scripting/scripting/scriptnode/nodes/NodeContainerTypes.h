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

namespace scriptnode
{
using namespace juce;
using namespace hise;

/** @node container.chain
 *  Runs children in order, feeding each child's output into the next.
 *  @callback process: Children share the same audio buffer. Bypassing the chain passes the input through unchanged.
 *  @tags container, serial, group
 *  @see container.split
 *  @see container.soft_bypass
 */
class ChainNode : public SerialNode
{
	using InternalWrapper = bypass::simple<SerialNode::DynamicSerialProcessor>;

public:

	SCRIPTNODE_FACTORY(ChainNode, "chain");

	ChainNode(DspNetwork* n, ValueTree t);

	void process(ProcessDataDyn& data) final override;
	void processFrame(FrameType& data) final override;

	void processMonoFrame(MonoFrameType& data) final override;
	void processStereoFrame(StereoFrameType& data) final override;

	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override { wrapper.reset(); }

private:

	InternalWrapper wrapper;
	valuetree::PropertyListener bypassListener;
};




/** @node container.modchain
 *  Runs modulation sources on a separate mono signal without changing the audio.
 *  @callback prepare: In block mode, reduces the sample rate and block size by the HISE event raster.
 *  @callback process: Clears the control buffer before running the children so each block starts from silence.
 *  @tags container, modulation, control rate
 *  @see container.offline
 */
class ModulationChainNode : public SerialNode
{
public:

	SCRIPTNODE_FACTORY(ModulationChainNode, "modchain");

	ModulationChainNode(DspNetwork* n, ValueTree t);;

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;

	Colour getContainerColour() const override {return JUCE_LIVE_CONSTANT_OFF(Colour(0xffbe952c)); }


	int getBlockSizeForChildNodes() const override;
	double getSampleRateForChildNodes() const override;


private:

	bool isProcessingFrame = false;

	wrap::fix<1, wrap::control_rate<SerialNode::DynamicSerialProcessor>> obj;
};

/** @node container.midichain
 *  Delivers MIDI events to a serial chain at their sample positions.
 *  @callback process: Splits the block at each non-ignored event, dispatches it, then resumes audio processing.
 *  @warning Use block processing at the original sample rate.
 *  @tags container, midi, events
 *  @see container.no_midi
 */
class MidiChainNode : public SerialNode
{
public:

	SCRIPTNODE_FACTORY(MidiChainNode, "midichain");

	MidiChainNode(DspNetwork* n, ValueTree t);

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;
	
	Colour getContainerColour() const override {
		return Colour(MIDI_PROCESSOR_COLOUR);
	}
    

private:

	wrap::event<SerialNode::DynamicSerialProcessor> obj;
};

/** @node container.no_midi
 *  Runs a serial audio chain without forwarding MIDI event callbacks to its children.
 *  @callback process: Passes the original block to the chain without splitting it at event positions.
 *  @tags container, midi, events
 *  @see container.midichain
 */
class NoMidiChainNode : public SerialNode
{
public:

	SCRIPTNODE_FACTORY(NoMidiChainNode, "no_midi");

	NoMidiChainNode(DspNetwork* n, ValueTree t);

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;


private:

	wrap::no_midi<SerialNode::DynamicSerialProcessor> obj;
};


/** @node container.soft_bypass
 *  Crossfades between the dry input and the processed chain when bypass changes.
 *  @property SmoothingTime: Duration of the bypass fade in milliseconds. Defaults to 20 ms.
 *  @tags container, bypass, smoothing, crossfade
 *  @see container.chain
 */
class SoftBypassNode : public SerialNode
{
public:

	SCRIPTNODE_FACTORY(SoftBypassNode, "soft_bypass");

	SoftBypassNode(DspNetwork* n, ValueTree t);

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;

	void setBypassed(bool shouldBeBypassed) override;


	void updateSmoothingTime(Identifier id, var newValue);

private:

	NodePropertyT<int> smoothingTime;

	using WrapperType = bypass::smoothed<-1, SerialNode::DynamicSerialProcessor>;
	
	WrapperType obj;
};

/** @node container.offline
 *  Groups controls that only need parameter changes, outside the audio and MIDI processing path.
 *  @callback prepare: Prepares the children with the network settings even though they receive no audio blocks.
 *  @tags container, offline, control
 *  @see container.modchain
 */
class OfflineChainNode : public SerialNode
{
public:

	SCRIPTNODE_FACTORY(OfflineChainNode, "offline");

	OfflineChainNode(DspNetwork* n, ValueTree t);

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;

private:

	wrap::offline<SerialNode::DynamicSerialProcessor> obj;
};

namespace wrap {
template <typename T> struct clone
{
	
};
}

/** TODO:

	- sync values? OK
	- sync parameter ranges OK
	- sync modulation connections OK
	- make toolbar: clone, delete all clones, hide clones OK
	- make spread OK
	- remove clone_holder as lambda listener somehow (enforce bug when switching to other clone container?) OK
	- fix crashes, dupli_pack OK
	- add clone-ducker OK
	- make duplicable fix mode OK
	- implement multiple target parameters OK
	- force connection to first module OK
	- disallow modulation, connections from outside OK
	- cppgen
	- rename everything from dupli to clone
	- remove all old unisono stuff
*/
/** @node container.clone
 *  Runs multiple copies of the same chain in series or sums their outputs.
 *  @param NumClones: Number of active copies, starting with the first. This does not create new copies.
 *  @param SplitSignal: Serial chains the copies. Parallel feeds them silence. Copy feeds each the original input.
 *  @callback process: Parallel adds the results to the input. Copy replaces the input with their sum.
 *  @tags container, clone, parallel, serial
 *  @see container.split
 *  @see control.clone_cable
 */
class CloneNode : public SerialNode
{
public:

	enum class Parameters
	{
		NumClones,
		SplitSignal
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(NumClones, CloneNode);
		DEF_PARAMETER(SplitSignal, CloneNode);
	}

	SN_PARAMETER_MEMBER_FUNCTION;
	SN_REGISTER_CALLBACK(CloneNode);

	SCRIPTNODE_FACTORY(CloneNode, "clone");


	virtual bool hasFixedParameters() const { return true; }

	CloneNode(DspNetwork* n, ValueTree t);

	ParameterDataList createInternalParameterList() override;

	void processFrame(FrameType& data) noexcept final override;
	void process(ProcessDataDyn& data) noexcept final override;
	void prepare(PrepareSpecs ps) override;
	void handleHiseEvent(HiseEvent& e) final override;
	void reset() final override;

	void setNumClones(double newNumVoices);

	/** Rebuilds the configured clone children to the requested total using the first child as template.
	 *  If restoreTrees is supplied, its matching child trees are used instead for exact undo restoration.
	 */
	bool setNumCloneNodes(int numClones, UndoManager* undoManager,
		const Array<ValueTree>* restoreTrees = nullptr);

	void setSplitSignal(double shouldSplit);

	static int getCloneIndex(NodeBase* n);

	void syncCloneProperty(const ValueTree& v, const Identifier& id);

	Component* createLeftTabComponent() const override;

	void updateConnections(const ValueTree& v, bool wasAdded);

	void checkValidClones(const ValueTree& v, bool wasAdded);

	ValueTree getValueTreeForPath(const ValueTree& v, Array<int>& path);

	Array<int> getPathForValueTree(const ValueTree& v);

	LambdaBroadcaster<NodeBase*> cloneChangeBroadcaster;

    struct DynamicCloneData
    {
        // This class just forwards the node methods to the weak reference
        struct NodeWrapper: public WeakReference<NodeBase>
        {
			static constexpr int NumChannels = NUM_MAX_CHANNELS;
            using WrappedObjectType = NodeBase;
            
            void reset() { if(get() != nullptr) get()->reset(); }
            void prepare(PrepareSpecs ps) { if (get() != nullptr) get()->prepareWithDiagnostics(ps); }
			template <typename PT> void process(PT& d)
			{
#if USE_BACKEND
				processWithProbe(d.template as<ProcessDataDyn>());
#else
				get()->process(d.template as<ProcessDataDyn>());
#endif
			}

#if USE_BACKEND
			void processWithProbe(ProcessDataDyn& data);
#endif
            template <typename FT> void processFrame(FT& d) { get()->processFrame(d); };
            void handleHiseEvent(HiseEvent& e) { get()->handleHiseEvent(e); }
        };
        
        using ObjectType = NodeWrapper;
        
        DynamicCloneData(wrap::clone_manager& m):
          manager(m)
        {
            static_assert(std::is_standard_layout<NodeWrapper>(), "wrapper is not a standard layout");
            static_assert(std::is_standard_layout<WeakReference<NodeBase>>(), "wrapper is not a standard layout");
        }
        
        static constexpr int getInitialCloneAmount() { return 1; }
        
        int getTotalNumClones() const { return n->nodes.size(); }
        
        template <bool AllNodes> struct Iterator
        {
            Iterator(DynamicCloneData& d):
              parent(d)
            {
                
            }
            
            NodeWrapper* begin() const
            {
                // rather ugly, but the node list is a array of weak references...
                return static_cast<NodeWrapper*>(parent.n->nodes.begin());
            }
            
            NodeWrapper* end() const
            {
                if constexpr (AllNodes)
                    return static_cast<NodeWrapper*>(parent.n->nodes.end());
                else
                    return begin() + jmin(parent.getTotalNumClones(), parent.manager.getNumClones());
            }
            
            DynamicCloneData& parent;
        };
        
        void setCloneNode(CloneNode* n_)
        {
            n = n_;
        }
        
        wrap::clone_manager& manager;
        CloneNode* n = nullptr;
    };
    
    wrap::clone_base<DynamicCloneData, CloneProcessType::Dynamic> obj;

private:
#if USE_BACKEND
	struct CloneProbeContext
	{
		ContainerInjector::ScopedProcessor& processor;
		int numProcessed = 0;
	};

	// Only set during obj.process(); keep NodeWrapper layout identical to WeakReference<NodeBase>.
	CloneProbeContext* activeCloneProbe = nullptr;
#endif

public:
    
	struct CloneIterator
	{
		CloneIterator(CloneNode& n, const ValueTree& v, bool skipOriginal);

		ValueTree* begin() { return cloneSiblings.begin(); }
		ValueTree* end() { return cloneSiblings.end(); }

		const ValueTree* begin() const { return cloneSiblings.begin(); }
		const ValueTree* end() const { return cloneSiblings.end(); }

		int getCloneIndex() const { return path[0]; }

		Parameter* getParameterForValueTree(const ValueTree& pTree, NodeBase::Ptr root=nullptr) const;

		void throwError(const String& e);

		void resetError();

	private:

		CloneNode& cn;
		ValueTree original;
		const Array<int> path;
		Array<ValueTree> cloneSiblings;
	};

	bool shouldCloneBeDisplayed(int index) const;

    Colour getContainerColour() const override
    {
        return Colour(0xFF949494);
    }
    
    
    
private:

    void updateDisplayedClones(const Identifier&, const var& v);

	BigInteger displayedCloneState;

	static bool sameNodes(const ValueTree& n1, const ValueTree& n2);

	auto begin() const
	{
		return nodes.begin();
	}

	auto end() const
	{
		return nodes.begin() + jmin(nodes.size(), obj.getNumClones());
	}

	CachedValue<bool> showClones;

	valuetree::ChildListener numVoicesListener;

	valuetree::RecursivePropertyListener valueSyncer;
	
	valuetree::RecursivePropertyListener uiSyncer;

	valuetree::RecursiveTypedChildListener cloneWatcher;

    Array<Identifier> currentlySyncedIds;
    
	bool connectionRecursion = false;
	valuetree::RecursiveTypedChildListener connectionListener;

	valuetree::PropertyListener displayCloneRangeListener;
    
    valuetree::RecursivePropertyListener complexDataSyncer;
};



/** @node container.oversample2x
 *  Runs the child chain at twice the input sample rate.
 *  @param FilterType: Selects Polyphase or FIR filtering for upsampling and downsampling.
 *  @callback process: Upsamples each block, runs the chain, then filters it back to the original rate.
 *  @tags container, oversampling, aliasing
 *  @see container.oversample
 */
/** @node container.oversample4x
 *  Runs the child chain at four times the input sample rate.
 *  @param FilterType: Selects Polyphase or FIR filtering for upsampling and downsampling.
 *  @callback process: Upsamples each block, runs the chain, then filters it back to the original rate.
 *  @tags container, oversampling, aliasing
 *  @see container.oversample
 */
/** @node container.oversample8x
 *  Runs the child chain at eight times the input sample rate.
 *  @param FilterType: Selects Polyphase or FIR filtering for upsampling and downsampling.
 *  @callback process: Upsamples each block, runs the chain, then filters it back to the original rate.
 *  @tags container, oversampling, aliasing
 *  @see container.oversample
 */
/** @node container.oversample16x
 *  Runs the child chain at sixteen times the input sample rate.
 *  @param FilterType: Selects Polyphase or FIR filtering for upsampling and downsampling.
 *  @callback process: Upsamples each block, runs the chain, then filters it back to the original rate.
 *  @tags container, oversampling, aliasing
 *  @see container.oversample
 */
/** @node container.oversample
 *  Runs the child chain at a selectable multiple of the input sample rate to reduce aliasing.
 *  @param Oversampling: Selects the rate by index: 0 disables oversampling, 1 to 4 select 2x, 4x, 8x and 16x.
 *  @param FilterType: Selects Polyphase or FIR filtering for upsampling and downsampling.
 *  @callback process: Upsamples each block, runs the chain, then filters it back to the original rate.
 *  @tags container, oversampling, aliasing
 *  @see container.oversample2x
 *  @see container.repitch
 */
template <int OversampleFactor> class OversampleNode : public SerialNode
{
public:

    enum Parameters
    {
        OversamplingFactor,
		FilterType
    };
    
    static String getOversampleName()
    {
        String x;
        x << "oversample";
        
        if(OversampleFactor != -1)
        {
            x << String(OversampleFactor) << "x";
        }
        
        return x;
    }
    
	SCRIPTNODE_FACTORY(OversampleNode, getOversampleName());

	OversampleNode(DspNetwork* network, ValueTree d);

    DEFINE_PARAMETERS
    {
        DEF_PARAMETER(OversamplingFactor, OversampleNode);
		DEF_PARAMETER(FilterType, OversampleNode);
    }

    SN_PARAMETER_MEMBER_FUNCTION;

    void setOversamplingFactor(double newFactor)
    {
		if (!hasFixedParameters())
			return;

		updateOversampling([&]() { obj.setOversamplingFactor(newFactor); });
    }

	void setFilterType(double filterType)
    {
		updateOversampling([&]() { obj.setFilterType((int)filterType); });
	}

	template <typename Setter> void updateOversampling(Setter setter)
	{
		if (!lastSpecs)
		{
			setter();
			return;
		}

		getRootNetwork()->getExceptionHandler().runPreparation(this, lastSpecs, [&]()
		{
			ScopedErrorDetector detector(lastSpecs);
			setter();
			// DynamicSerialProcessor::prepare does not visit the interpreted children.
			if (detector.isOk())
				prepareNodes(lastSpecs);
		});
    }
    
    bool hasFixedParameters() const final override { return true; }
    
	Component* createLeftTabComponent() const override
	{
		if (hasFixedParameters())
			return new Component();
		else
			return nullptr;
	}

	ParameterDataList createInternalParameterList() override
	{
		ParameterDataList data;

		if(OversampleFactor == -1)
		{
			auto maxExponent = wrap::oversample_base::MaxOversamplingExponent;

			parameter::data p("Oversampling");
			p.callback = parameter::inner<OversampleNode<OversampleFactor>, (int)Parameters::OversamplingFactor>(*this);
			p.setRange({ 0.0, (double)maxExponent, 1.0 });
			
			StringArray sa;
			sa.add("None");

			for (int i = 1; i < maxExponent + 1; i++)
			{
				auto os = (int)(std::pow(2.0, (double)(i)));
				String name;
				name << (int)os << "x";
				sa.add(name);
			}
			
			p.setParameterValueNames(sa);

			p.setDefaultValue(1.0);
			data.add(std::move(p));
		}

		{
			parameter::data p("FilterType");
			p.info.index = data.size();
			p.callback = parameter::inner<OversampleNode<OversampleFactor>, (int)Parameters::FilterType>(*this);

			StringArray sa("Polyphase", "FIR");
			p.setParameterValueNames(sa);
			
			data.add(std::move(p));
		}

		return data;
	}

	double getSampleRateForChildNodes() const override;

	int getBlockSizeForChildNodes() const override;

	void updateBypassState(Identifier, var)
	{
		
	}

	void setBypassed(bool shouldBeBypassed) override;


	void prepare(PrepareSpecs ps) override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) final override;
	void process(ProcessDataDyn& d) noexcept final override;
	void processFrame(FrameType& data) noexcept final override { jassertfalse; }

	wrap::oversample<OversampleFactor, SerialNode::DynamicSerialProcessor> obj;
};

/** @node container.repitch
 *  Resamples mono or stereo audio around a chain to change the pitch heard by its children.
 *  @param RepitchFactor: Higher values raise the input pitch for the children and reduce their sample count.
 *  @param Interpolation: Selects Cubic, Linear or None for both resampling passes.
 *  @callback process: Divides the block length by the factor, rounds to whole samples, then restores the input length.
 *  @tags container, pitch, resampling
 *  @see container.oversample
 */
class RepitchNode : public SerialNode
{
public:

    
    
    SCRIPTNODE_FACTORY(RepitchNode, "repitch");


    RepitchNode(DspNetwork* network, ValueTree d);

	enum Parameters
    {
        RepitchFactor,
        Interpolation,
        numParameters
    };

    DEFINE_PARAMETERS
    {
        DEF_PARAMETER(RepitchFactor, RepitchNode);
        DEF_PARAMETER(Interpolation, RepitchNode);
    }

    SN_PARAMETER_MEMBER_FUNCTION;
    
    void setRepitchFactor(double s)
    {
        obj.setParameter<0>(s);
    }
    
    void setInterpolation(double s)
    {
        obj.setParameter<1>(s);
    }
    
    void process(ProcessDataDyn& data) final;

    void processFrame(FrameType& data) noexcept final override
    {
        
    }

    void processMonoFrame(MonoFrameType& data) override;

    void processStereoFrame(StereoFrameType& data);

    void prepare(PrepareSpecs ps) final;

    void reset() final;

    void handleHiseEvent(HiseEvent& e) final;

    void setBypassed(bool shouldBeBypassed) override
    {
        
    }

    virtual bool hasFixedParameters() const { return true; }
    
    ParameterDataList createInternalParameterList() override;

    wrap::repitch<DynamicSerialProcessor, wrap::interpolators::dynamic> obj;
};

/** @node container.fix8_block
 *  Runs the child chain in chunks of up to 8 samples for frequent block updates.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
/** @node container.fix16_block
 *  Runs the child chain in chunks of up to 16 samples for more frequent block updates.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
/** @node container.fix32_block
 *  Runs the child chain in chunks of up to 32 samples for more frequent block updates.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
/** @node container.fix64_block
 *  Runs the child chain in chunks of up to 64 samples.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
/** @node container.fix128_block
 *  Runs the child chain in chunks of up to 128 samples.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
/** @node container.fix256_block
 *  Runs the child chain in chunks of up to 256 samples.
 *  @callback process: Processes a shorter final chunk without padding it or waiting for the next block.
 *  @tags container, block size, modulation
 *  @see container.fix_blockx
 */
template <int B> class FixedBlockNode : public SerialNode
{
public:

	static constexpr int FixedBlockSize = B;

	SCRIPTNODE_FACTORY(FixedBlockNode<B>, "fix" + String(FixedBlockSize) + "_block");


	FixedBlockNode(DspNetwork* network, ValueTree d);

	void process(ProcessDataDyn& data) final override;

	void processFrame(FrameType& data) noexcept final override;

	void processMonoFrame(MonoFrameType& data);
	void processStereoFrame(StereoFrameType& data);

	void prepare(PrepareSpecs ps) final override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) final override;

	int getBlockSizeForChildNodes() const override
	{
		return (isBypassed() || originalBlockSize == 1) ? originalBlockSize : FixedBlockSize;
	}

	void setBypassed(bool shouldBeBypassed) override;

	wrap::fix_block<FixedBlockSize, DynamicSerialProcessor> obj;
};


/** @node container.fix_blockx
 *  Splits incoming audio into chunks with a maximum size set by a property.
 *  @property BlockSize: Selects a power of two from 8 to 512 samples. Defaults to 64.
 *  @callback process: Runs the chain once per chunk, including any shorter remainder.
 *  @tags container, block size, modulation
 *  @see container.dynamic_blocksize
 */
class FixedBlockXNode : public SerialNode
{
public:

	struct DynamicBlockProperty
	{
		DynamicBlockProperty() :
			blockSizeString(PropertyIds::BlockSize, "64")
		{};

		void initialise(ObjectWithValueTree* n)
		{
			parent = dynamic_cast<NodeBase*>(n);
			blockSizeString.initialise(n);
			blockSizeString.setAdditionalCallback(BIND_MEMBER_FUNCTION_2(DynamicBlockProperty::updateBlockSize), true);
		}

		void updateBlockSize(Identifier id, var newValue)
		{
			blockSize = newValue.toString().getIntValue();

			if (blockSize > 7 && isPowerOfTwo(blockSize))
			{
				SimpleReadWriteLock::ScopedWriteLock sl(parent->getRootNetwork()->getConnectionLock());
                
                if(originalSpecs)
                {
					if (parent->prepareWithDiagnostics(originalSpecs))
						parent->getRootNetwork()->runPostInitFunctions();
                }
			}
			else
				blockSize = 64;
		}

		void prepare(void* obj, prototypes::prepare f, const PrepareSpecs& ps)
		{
			originalSpecs = ps;
			auto ps_ = ps.withBlockSize(blockSize, true);
			f(obj, &ps_);
		}

		template <typename ProcessDataType> void process(void* obj, prototypes::process<ProcessDataType> pf, ProcessDataType& data)
		{
			switch (blockSize)
			{
			case 8:   wrap::static_functions::fix_block<8>::process(obj, pf, data); break;
			case 16:  wrap::static_functions::fix_block<16>::process(obj, pf, data); break;
			case 32:  wrap::static_functions::fix_block<32>::process(obj, pf, data); break;
			case 64:  wrap::static_functions::fix_block<64>::process(obj, pf, data); break;
			case 128: wrap::static_functions::fix_block<128>::process(obj, pf, data); break;
			case 256: wrap::static_functions::fix_block<256>::process(obj, pf, data); break;
			case 512: wrap::static_functions::fix_block<512>::process(obj, pf, data); break;
			}
		}

		NodeBase::Ptr parent;
		NodePropertyT<String> blockSizeString;
		int blockSize = 64;
		PrepareSpecs originalSpecs;
	};
		

	SCRIPTNODE_FACTORY(FixedBlockXNode, "fix_blockx");


	FixedBlockXNode(DspNetwork* network, ValueTree d);

	void process(ProcessDataDyn& data) final override;

	void processFrame(FrameType& data) noexcept final override;

	void prepare(PrepareSpecs ps) final override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) final override;

	Component* createLeftTabComponent() const override;

	int getBlockSizeForChildNodes() const override
	{
		return (isBypassed() || originalBlockSize == 1) ? originalBlockSize : obj.fbClass.blockSize;
	}

	void setBypassed(bool shouldBeBypassed) override;

	wrap::fix_blockx<DynamicSerialProcessor, DynamicBlockProperty> obj;
};

/** @node container.dynamic_blocksize
 *  Switches the child chain between frame processing and adjustable block processing.
 *  @param BlockSize: Index 0 selects individual frames. Indices 1 to 7 select 8, 16, 32, 64, 128, 256 or 512 samples.
 *  @callback process: Uses the frame callback at size 1. Larger sizes split the block without padding the last chunk.
 *  @tags container, block size, frame
 *  @see container.fix_blockx
 *  @see container.framex_block
 */
class DynamicBlockSizeNode : public SerialNode
{
public:
    
    SCRIPTNODE_FACTORY(DynamicBlockSizeNode, "dynamic_blocksize");


    DynamicBlockSizeNode(DspNetwork* network, ValueTree d);

	enum Parameters
    {
        BlockSize,
        numParameters
    };

    DEFINE_PARAMETERS
    {
        DEF_PARAMETER(BlockSize, DynamicBlockSizeNode);
    }

    SN_PARAMETER_MEMBER_FUNCTION;
    
    void setBlockSize(double s);

    void process(ProcessDataDyn& data) final;
    void processFrame(FrameType& data) noexcept final;
    void processMonoFrame(MonoFrameType& data) override;
    void processStereoFrame(StereoFrameType& data) override;

    int getBlockSizeForChildNodes() const override
	{
		return (isBypassed() || originalBlockSize == 1) ? originalBlockSize : obj.getBlockSize();
	}

    void prepare(PrepareSpecs ps) final;
    void reset() final;
    void handleHiseEvent(HiseEvent& e) final;
    void setBypassed(bool shouldBeBypassed) override {}
    bool hasFixedParameters() const override { return true; }
    
    ParameterDataList createInternalParameterList() override;

private:

    int blockSize = 64;
	wrap::dynamic_blocksize<DynamicSerialProcessor> obj;
};

/** @node container.split
 *  Sends the same input to every child and sums their outputs.
 *  @callback process: Preserves the original input for each path. The sum is not divided by the number of paths.
 *  @warning Two identical dry paths double the signal level.
 *  @tags container, parallel, mix
 *  @see container.multi
 *  @see container.branch
 */
class SplitNode : public ParallelNode
{
public:

	SplitNode(DspNetwork* root, ValueTree data);;

	SCRIPTNODE_FACTORY(SplitNode, "split");


	void prepare(PrepareSpecs ps) override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) final override;
	void process(ProcessDataDyn& data) final override;

	void processFrame(FrameType& data) final override
	{
		if (data.size() == 1) processFrameInternal<1>(MonoFrameType::as(data.begin()));
		else if (data.size() == 2) processFrameInternal<2>(StereoFrameType::as(data.begin()));
	}

	template <int C> void processFrameInternal(snex::Types::span<float, C>& data)
	{
		using ThisFrameType = snex::Types::span<float, C>;

#if USE_BACKEND
		if (!injector.hasPendingProbe())
		{
			if (isBypassed())
			{
				float* channels[C];

				for (int i = 0; i < C; i++)
					channels[i] = data.begin() + i;

				ProcessDataDyn pd(channels, 1, C);
				processInjectedBypass(pd);
				return;
			}

			ThisFrameType original;
			data.copyTo(original);

			bool isFirst = true;

			for (auto n : nodes)
			{
				if (isFirst)
				{
					if (C == 1)
						n->processMonoFrame(MonoFrameType::as(data.begin()));
					if (C == 2)
						n->processStereoFrame(StereoFrameType::as(data.begin()));

					isFirst = false;
				}
				else
				{
					ThisFrameType wb;
					original.copyTo(wb);

					if (C == 1)
						n->processMonoFrame(MonoFrameType::as(wb.begin()));
					if (C == 2)
						n->processStereoFrame(StereoFrameType::as(wb.begin()));

					wb.addTo(data);
				}
			}

			return;
		}

		float* channels[C];

		for (int i = 0; i < C; i++)
			channels[i] = data.begin() + i;

		ProcessDataDyn pd(channels, 1, C);

		if (isBypassed())
		{
			processInjectedBypass(pd);
			return;
		}

		ContainerInjector::ScopedProcessor sp(injector, pd);
#else
		if (isBypassed())
			return;
#endif

		ThisFrameType original;
		data.copyTo(original);

		bool isFirst = true;

		for (auto n : nodes)
		{
			if (isFirst)
			{
#if USE_BACKEND
				NodeBase::FrameType fd(data.begin(), C);
				sp.processFrame(fd, [&]()
				{
#endif
					if (C == 1)
						n->processMonoFrame(MonoFrameType::as(data.begin()));
					if (C == 2)
						n->processStereoFrame(StereoFrameType::as(data.begin()));
#if USE_BACKEND
				});
#endif
				isFirst = false;
			}
			else
			{
				ThisFrameType wb;
				original.copyTo(wb);
#if USE_BACKEND
				NodeBase::FrameType fd(wb.begin(), C);
				sp.processFrame(fd, [&]()
				{
#endif
					if (C == 1)
						n->processMonoFrame(MonoFrameType::as(wb.begin()));
					if (C == 2)
						n->processStereoFrame(StereoFrameType::as(wb.begin()));
#if USE_BACKEND
				});
#endif
				wb.addTo(data);
			}
		}
	}

	void processMonoFrame(MonoFrameType& data) final override;
	void processStereoFrame(StereoFrameType& data) final override;

	heap<float> original, workBuffer;
	
};


/** @node container.multi
 *  Assigns each child a separate group of consecutive audio channels.
 *  @callback process: Each child modifies only its own channels in place. The outputs are not summed.
 *  @tags container, channels, routing
 *  @see container.split
 *  @see container.sidechain
 */
class MultiChannelNode : public ParallelNode
{
public:

	MultiChannelNode(DspNetwork* root, ValueTree data);;

	SCRIPTNODE_FACTORY(MultiChannelNode, "multi");


	void prepare(PrepareSpecs ps) final override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) override;
	void processFrame(FrameType& data) final override;
	void process(ProcessDataDyn& d) final override;

	void channelLayoutChanged(NodeBase* nodeThatCausedLayoutChange) override;

	float* currentChannelData[NUM_MAX_CHANNELS];
	Range<int> channelRanges[NUM_MAX_CHANNELS];
};

/** @node container.branch
 *  Routes audio and events to one child at a time.
 *  @param Index: Selects the child by position, starting at zero. Fractional values round to the nearest index.
 *  @callback process: Only the selected child advances. Switching paths does not crossfade their outputs.
 *  @callback handleHiseEvent: Sends each event to the child selected when the event arrives.
 *  @tags container, branch, switch, routing
 *  @see container.split
 */
class BranchNode : public ParallelNode
{
public:

	BranchNode(DspNetwork* root, ValueTree data);;

	SCRIPTNODE_FACTORY(BranchNode, "branch");

	void updateIndexLimit(ValueTree, bool wasAdded);


	enum Parameters
    {
        Index,
		numParameters
    };

    DEFINE_PARAMETERS
    {
        DEF_PARAMETER(Index, BranchNode);
    }

    SN_PARAMETER_MEMBER_FUNCTION;
    
    void setIndex(double s);

	void prepare(PrepareSpecs ps) final override;
	void reset() final override;
	void handleHiseEvent(HiseEvent& e) override;
	void processFrame(FrameType& data) final override;
	void process(ProcessDataDyn& d) final override;

	virtual bool hasFixedParameters() const override { return true; }
    
    ParameterDataList createInternalParameterList() override;

	valuetree::ChildListener indexRangeUpdater;

	int currentIndex = 0;
};

/** @node container.framex_block
 *  Runs the chain one sample at a time using the surrounding network's channel count.
 *  @callback process: Groups simultaneous channel samples into a frame and runs all children before the next frame.
 *  @tags container, frame, sample
 *  @see container.frame1_block
 *  @see container.frame2_block
 */
class SingleSampleBlockX : public SerialNode
{
public:

	SingleSampleBlockX(DspNetwork* n, ValueTree d);

	SCRIPTNODE_FACTORY(SingleSampleBlockX, "framex_block");


	void setBypassed(bool shouldBeBypassed) override;

	void prepare(PrepareSpecs ps) final override;
	void reset() final override;
	void process(ProcessDataDyn& data) final override;
	void processFrame(FrameType& data) final override;
	int getBlockSizeForChildNodes() const override;;
	void handleHiseEvent(HiseEvent& e) override;

	wrap::frame_x<SerialNode::DynamicSerialProcessor> obj;
	AudioSampleBuffer leftoverBuffer;
};

/** @node container.sidechain
 *  Adds a second bank of silent channels for sidechain routing inside the chain.
 *  @callback prepare: Doubles the channel count seen by the children.
 *  @callback process: Clears the extra channels before each block. Only the original channels leave the container.
 *  @tags container, sidechain, channels, routing
 *  @see container.multi
 */
class SidechainNode : public SerialNode
{
public:

    SidechainNode(DspNetwork* n, ValueTree d);

    SCRIPTNODE_FACTORY(SidechainNode, "sidechain");


    void prepare(PrepareSpecs ps) final override;
    void reset() final override;
    void process(ProcessDataDyn& data) final override;
    void processFrame(FrameType& data) final override;
    int getBlockSizeForChildNodes() const override;;
    int getNumChannelsToDisplay() const override { return lastSpecs.numChannels * 2; };
    void handleHiseEvent(HiseEvent& e) override;

    wrap::sidechain<SerialNode::DynamicSerialProcessor> obj;
};

/** @node container.frame1_block
 *  Runs a mono chain one sample at a time.
 *  @callback process: Runs all children on the current sample before advancing to the next one.
 *  @tags container, frame, mono
 *  @see container.framex_block
 */
/** @node container.frame2_block
 *  Runs a stereo chain one sample pair at a time.
 *  @callback process: Passes left and right together to every child before advancing to the next pair.
 *  @tags container, frame, stereo
 *  @see container.framex_block
 */
template <int NumChannels> class SingleSampleBlock : public SerialNode
{
public:

	using FixProcessType = snex::Types::ProcessData<NumChannels>;
	using FixFrameType = snex::Types::span<float, NumChannels>;


	SingleSampleBlock(DspNetwork* n, ValueTree d) :
		SerialNode(n, d)
	{
		initListeners();
		obj.getObject().initialise(this);
	};

	SCRIPTNODE_FACTORY(SingleSampleBlock<NumChannels>, "frame" + String(NumChannels) + "_block");

	void reset() final override
	{
		obj.reset();
	}

	void prepare(PrepareSpecs ps) final override
	{
		NodeBase::prepare(ps);
		prepareNodes(ps);

		auto numLeftOverChannels = NumChannels - ps.numChannels;

		if (numLeftOverChannels <= 0)
			leftoverBuffer = {};
		else
			leftoverBuffer.setSize(numLeftOverChannels, ps.blockSize);
	}

	void process(ProcessDataDyn& data) final override
	{
        TRACE_DSP();
        
		if (isBypassed())
		{
			NodeProfiler np(this, data.getNumSamples());
			ProcessDataPeakChecker pd(this, data);
			obj.getObject().process(data.as<FixProcessType>());
		}
			
		else
		{
			NodeProfiler np(this, 1);
			ProcessDataPeakChecker pd(this, data);
			float* channels[NumChannels];
			int numChannels = jmin(NumChannels, data.getNumChannels());
			memcpy(channels, data.getRawDataPointers(), numChannels * sizeof(float*));
			int numLeftOverChannels = NumChannels - data.getNumChannels();

			if (numLeftOverChannels > 0)
			{
				// fix channel mismatch
				jassert(leftoverBuffer.getNumChannels() == numLeftOverChannels);

				leftoverBuffer.clear();

				for (int i = 0; i < numLeftOverChannels; i++)
					channels[data.getNumChannels() + i] = leftoverBuffer.getWritePointer(i);
			}

			auto& cd = FixProcessType::ChannelDataType::as(channels);
			FixProcessType copy(cd.begin(), data.getNumSamples());
			copy.copyNonAudioDataFrom(data);
			obj.process(copy);
		}
	}

	void processFrame(FrameType& d) final override
	{
		jassert(d.size() == NumChannels);
		FrameDataPeakChecker fd(this, d.begin(), d.size());

		auto& s = FixFrameType::as(d.begin());
		obj.processFrame(s);
	}

	void setBypassed(bool shouldBeBypassed) override
	{
		SerialNode::setBypassed(shouldBeBypassed);

		if (originalBlockSize == 0)
			return;

		PrepareSpecs ps;
		ps.blockSize = originalBlockSize;
		ps.sampleRate = originalSampleRate;
		ps.numChannels = getCurrentChannelAmount();
		ps.voiceIndex = lastVoiceIndex;

		if (prepareWithDiagnostics(ps))
			getRootNetwork()->runPostInitFunctions();
	}

	int getBlockSizeForChildNodes() const override
	{
		return isBypassed() ? originalBlockSize : 1;
	};

	void handleHiseEvent(HiseEvent& e) override
	{
		obj.handleHiseEvent(e);
	}

	wrap::frame<NumChannels, SerialNode::DynamicSerialProcessor> obj;

	AudioSampleBuffer leftoverBuffer;
};




}
