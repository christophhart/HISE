/** Proposal:
 *  
 *  Extension of our SNEX API docs refactoring to the entire scriptnode node library!
 *  
 *  Consumers:
 *  - SNEX API docs for objects with #import <library>. Depending on the feasibility, we could even make it define a enum Parameters
 *    for the SNEX class with the actual parameter description!
 *  - Website Docs
 *  - HISE node creator popup, Tooltips when hovering the parameter sliders in the scriptnode network graph, etc...
 *  - scriptnode::DspNetwork itself - we might include this in the backend build to perform a few sanitation checks (tbd)
 *  - maybe the ValueTreeBuilder - currently we need to call createNodesOnce() or something for some static properties to be set
 *    this might be a good way of getting rid of that problem.
 *  - perform a few static analysis checks - eg. anything that advertises isProcessingHiseEvent() must have a non-empty handleHiseEvent body
 *  - project DLL metadata - basically the project DLL can reuse this to create information about third party nodes
 *  serialize it and send it over from the DLL heap where HISE can display rich metadata on what parameters are available, etc...
 *  other targets
 * 
 *  Idea: extend the sparse metadata created by the static methods getDescription() & getStaticId() to a unified
 *  metadata scheme that contains rich information about each node.
 * 
 *  We reuse the same principles as with the SNEX API rewrite:
 *  - ValidatedJSON is powering the data model
 *  - Guarded behind a preprocessor flag (and eg. the DLL compilation sets this to false)
 *  - fluent builder syntax with a helper object that wraps the actual ValidatedJSON
 *  - no dependency on an actual runtime. The only dependency I would define here is that during metadata creation
 *    a node will be constructed in order to create its parameter list. This is usually pretty lightweight and there's precedence
 *    (eg. the C++ exporter also does this to register CppProperties). If HISE carries around a embedded metadata scheme this might become
 *    unnecessary and we just need to reembed this if the node library changes).
 * 
 * 
 *  Suggestion for implementation roadmap:
 *  1. discuss this scheme to find most most lean syntax. Note that the code in here is just scratch prototyping not a real implementation effort
 *  2. Analyse the current node library body to find properties / callbacks to add. Analyse the HISE codebase to find possible consumers and competing
 *     solutions (The ScriptnodeDataBase thing being the most obvious offender).
 *  3. Analyse the current scriptnode reference documentation in tools/api_generator/scriptnode_enrichment
 *     This is a already authored pass over all nodes so eg. parameter descriptions don't need to be written from scratch and there might be a few metadata
 *     items / other things that we could actually integrate.
 *  4. Create 1-2 test balloons with one of the SNEX-registered nodes (eg. fx::reverb) and wire it through so that it actually reaches the 
 *     SNEX autocomplete so that `fx::reverb obj; obj.process()` shows the actual description of what the reverb does.
 *  5. Once this is confirmed, comb through the node library and create these scheme definitions. I'd mirror the file structure from the snex_docs
 *     to avoid mixing up DSP code with documentation strings
 */

namespace docs
{

using Metadata = ValidatedJSON::MetadataItem;
using InitList = Metadata::InitList;
    
struct Callback
{
    Callback(InitList&& c):
      p(new Metadata(std::move(c)))
    {
        properties = p->addProperty({
           { k::id, "properties"}
           { k::type, "JSON" }
        )};

        properties->addProperty({
            k::id, "isNoop",
            k::defaultValue, true
        });
        
        templateParameters = p->addProperty({
           { k::id, "properties"}
           { k::type, "JSON"},
           { k::optional, true }
        )};
    }
    
    Callback withArgument(const InitList& list) const
    {
        auto copy = *this;
        copy.args.add(new Metadata(std::move(list)));
        return copy;
    }

    
    Callback withReturnType(const InitList& list) const;
    Callback withTemplateParameter(const InitList& list) const;
    Callback asNoop() const
    {
        auto copy = *this;

        // does that even work lol???
        ValidatedJSON p(properties);
        p["isNoop"] = true;

        return copy;
    }
    
protected:

    Metadata::Ptr p;
    Metadata::Ptr properties;
    Metadata::Ptr templateParameters;
    Metadata::Ptr returnType = nullptr; // defaults to void somehow
    Metadata::List args;
};

struct Parameter
{
    Parameter(parameter& pod)
    {}

    Metadata::Ptr metadata;
}

namespace prototypes
{
Callback prepare()
{
    return Callback({
        { k::id, "prepare" },
        { k::type, "callback" }
    })
    .withArgument({
        { k::id, "specs" },
        { k::type, "PrepareSpecs" },
        { k::uri, "snex_api://PrepareSpecs/" }, // new addition to ValidatedJSON: uri property for linking between scheme objects?
                                             // Q1: is there a system for links between OpenAPI scheme objects?
        { k::description, "The processing specification." }
    });
};    
}

template <typename T> struct node
{
    Node(const String& factory):
      nodeName(T::getStaticId()),
      factoryPath(factory),
      description(T::getDescription())
    {
        callbacks.push_back(prototypes::prepare());

        normalisedNode = T::isUsingNormalisedModulation();
        
        if constexpr (check::createParameters<T>()::value)
        {
            T obj;
            ParameterDataList d;
            obj.createParameters(obj);

            for(auto pdata: list)
            {
                parameters.push_back(Parameter(pdata));
            }
        }
    }

    node asPolyphonicNode(bool canBePolyphonic) const
    {
        auto copy = *this;
        copy.canBePoly = canBePolyphonic;
        return copy;
    }

    // additional node property setters - whatever can be derived from static constexpr T::x
    // can automatically set in the constructor...
    node withFixChannels(int numFixChannelsRequired) const;
    node withProcessesHiseEventFlag(bool processesHiseEvents) const;
    node withExternalDataSlots(ExternalData::DataType type, int numSlots) const;

    // advanced type infers
    node asModulationNode() const;
    node asCableNode() const;

    // this doesn't accept a callback object but rather a initlist. rationale is that the
    // basic node class should know all callbacks anyways...
    node withCallback(const InitList& initValues)
    {
        auto copy = *this;
        
        for(auto& c: copy.callbacks)
        {
            // new function: iterates the initialiser list until it
            // finds the "id" key, then checks if the id key matches
            // and then calls parse() for the entire list to fill in
            // / override the other properties
            if(c.metadata->annotate(initValues))
                return;
        }

        return copy;
    }

    // that's the only thing we can't infer from parameter::pod. Not sure we need k::example for parameters
    // but if we do we add another withParameterExample(id, "exampleCode") method
    node withParameterDescription(const Identifier& id, const String& description)
    {
        auto copy = *this;
        
        for(auto p: copy->parameter)
        {
            if(p->metadata->id == id)
                p->metadata->description = description;
        }

        return copy;
    }
    
    ValidatedJSON toValidatedJSON()
    {
        /**

        build up a scheme that looks like this:

        {
           properties: {
             id: "fix_delay",
             factory: "core",
             canBePoly: true,
             ...
           },
           callbacks: [
             prepare: {
               {
                  returnType: ...
                  args: [...]
               }
             }
           ],
           callbacks
            
           
           
        }
            
         */
    }

private:

    bool canBePoly = false;
    String nodeName;
    String factoryPath;
    String description;
    
    std::vector<Callback> callbacks;
    std::vector<Parameter> parameters;
}

struct factory
{
    factory(const String& id_)
      id(id_)
    {};

    template <typename T> registerType()
    {
        T::createScheme(getFactoryId());
    }
    
    ValidatedJSON toValidatedJSON()

private:

    String id;
}

}


/** Example node, just copied from the actual codebase */
struct fix_delay : public HiseDspBase
{
	enum class Parameters
	{
		DelayTime,
		FadeTime
	};

#if HISE_INCLUDE_SNEX_DOCS
	static ValidatedJSON createScheme(const String& factory)
	{
	    return docs::node<fix_delay> node(factory)
			.withProcessesHiseEventFlag(false)
			.asPolyphonicNode(true)
			.withCallback({
			    { k::id, "prepare" },
				{ k::description, "initialises the buffer" },
				{ k::optional, false }, // new convention: we can use this to ensure proper setup before calling process
				{ k::defaultValue, "$empty" }
			})
			.withCallback({
			    { k::id, "handleHiseEvent" },
				{ k::defaultValue, "$empty"} // new convention: marks a empty function NOOP
			})
			.withParameterDescription("DelayTime", "The description we want")
			});
		});
	}
#endif

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(DelayTime, fix_delay);
		DEF_PARAMETER(FadeTime, fix_delay);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	SN_NODE_ID("fix_delay");
	SN_GET_SELF_AS_OBJECT(fix_delay);
	SN_DESCRIPTION("a non-interpolating delay line");

	fix_delay() {};

	fix_delay& operator=(const fix_delay& other)
	{
		delayTimeSeconds = other.delayTimeSeconds;

        for (int i = 0; i < other.delayLines.size(); i++)
			delayLines.add(new DelayLine<>());

		return *this;
	}

	SN_EMPTY_HANDLE_EVENT;

	void prepare(PrepareSpecs ps);
	void reset() noexcept;

	template <typename ProcessDataType> void process(ProcessDataType& data) noexcept
	{
		jassert(data.getNumChannels() == delayLines.size());
		int index = 0;

		for(auto c: data)
			delayLines[index++]->processBlock(c.getRawWritePointer(), data.getNumSamples());
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data) noexcept
	{
		jassert(data.size() == delayLines.size());

		int index = 0;

		for (auto& s: data)
			s = delayLines[index++]->getDelayedValue(s);
	}

	void setDelayTime(double newValue);
	void setFadeTime(double newValue);
	void createParameters(ParameterDataList& data) override;

	OwnedArray<DelayLine<>> delayLines;
	
	double delayTimeSeconds = 0.1;
};




void registerFactories(std::vector<docs::factory>& factories)
{
    docs::factory core("core");
    core.registerType<core::fix_delay>();
    core.registerType<code::oscillator<1>>(); // register the mono type, the class itself will advertise its polyphonic ability...
    factories.push_back(std::move(core));

    docs::factory fx("fx");
    fx.registerType<fx::reverb>();
    factories.push_back(std::move(core));
}
