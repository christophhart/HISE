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

namespace hise { using namespace juce;

GlobalModulator::GlobalModulator(MainController *mc):
	LookupTableProcessor(mc, 1),
	originalModulator(nullptr),
	connectedContainer(nullptr),
	useTable(false)
{
    referenceShared(ExternalData::DataType::Table, 0);
	

	ModulatorSynthChain *chain = mc->getMainSynthChain();

	Processor::Iterator<GlobalModulatorContainer> iter(chain, false);

	while (auto c = iter.getNextProcessor())
	{
		c->gainChain->getHandler()->addListener(this);
		watchedContainers.add(c);
	}
}

GlobalModulator::~GlobalModulator()
{
	for (auto c : watchedContainers)
	{
		if (c != nullptr)
		{
			c->gainChain->getHandler()->removeListener(this);
		}
	}

	table = nullptr;

	disconnect();

	

	
}

Modulator * GlobalModulator::getOriginalModulator()
{
	return originalModulator.get();
}

const Modulator * GlobalModulator::getOriginalModulator() const
{
	return originalModulator.get();
}

GlobalModulatorContainer * GlobalModulator::getConnectedContainer()
{
	return static_cast<GlobalModulatorContainer*>(connectedContainer.get());
}

const GlobalModulatorContainer * GlobalModulator::getConnectedContainer() const
{
	return static_cast<const GlobalModulatorContainer*>(connectedContainer.get());
}

void GlobalModulator::connectIfPending()
{
    if(pendingConnection.isNotEmpty())
    {
        auto ok = connectToGlobalModulator(pendingConnection);
        
        if(ok)
            pendingConnection = {};
    }
}

void GlobalModulator::processorChanged(EventType /*t*/, Processor* /*p*/)
{
	// Just send a regular update message to update the GUI
	dynamic_cast<Processor*>(this)->sendOtherChangeMessage(dispatch::library::ProcessorChangeEvent::Any);
}

bool isParent(Processor* p, Processor* possibleParent)
{
    if(p == nullptr)
        return false;
    
    if(p == possibleParent)
        return true;
    
    return isParent(p->getParentProcessor(false), possibleParent);
}

StringArray GlobalModulator::getListOfAllModulatorsWithType()
{
	StringArray list;

	ModulatorSynthChain *rootChain = dynamic_cast<Modulator*>(this)->getMainController()->getMainSynthChain();

	Processor::Iterator<Processor> iter(rootChain, true);

	Processor *p;

    auto masterEffectChain = rootChain->getChildProcessor(ModulatorSynth::EffectChain);
    auto masterGainChain = rootChain->getChildProcessor(ModulatorSynth::GainModulation);
    
    
	while ((p = iter.getNextProcessor()) != nullptr)
	{
        DBG(p->getId());
        
        // Don't search beyond the GlobalModulator itself...
		if (p == dynamic_cast<Processor*>(this))
        {
            // But only if it's not in the root FX / gain mod chain
            auto isParentOfRootFX = isParent(p, masterEffectChain);
            auto isParentOfRootGainMod = isParent(p, masterGainChain);
            
            if(!isParentOfRootFX && !isParentOfRootGainMod)
                return list;
        }
            

		GlobalModulatorContainer *c = dynamic_cast<GlobalModulatorContainer*>(p);

		if (c == nullptr) continue;

		ModulatorChain *chain = dynamic_cast<ModulatorChain*>(c->getChildProcessor(ModulatorSynth::GainModulation));

		for (int i = 0; i < chain->getHandler()->getNumProcessors(); i++)
		{
			bool matches = false;

			switch (getModulatorType())
			{
			case VoiceStart: matches = dynamic_cast<VoiceStartModulator*>(chain->getHandler()->getProcessor(i)) != nullptr; break;
			case TimeVariant: matches = dynamic_cast<TimeVariantModulator*>(chain->getHandler()->getProcessor(i)) != nullptr; break;
			case StaticTimeVariant: matches = dynamic_cast<TimeVariantModulator*>(chain->getHandler()->getProcessor(i)) != nullptr; break;
			case Envelope: matches = dynamic_cast<EnvelopeModulator*>(chain->getHandler()->getProcessor(i)) != nullptr; break;
            case numTypes: jassertfalse; break;
			}

			if (matches)
			{
				list.add(getItemEntryFor(c, chain->getHandler()->getProcessor(i)));
			}
		}
	}

	return list;
}

void GlobalModulator::disconnect()
{
	if (auto oltp = dynamic_cast<LookupTableProcessor*>(getOriginalModulator()))
	{
		WeakReference<Processor> target = getOriginalModulator();

		if (target->getMainController()->isBeingDeleted())
			return;

		auto f = [target]()
		{
			if (auto ltp = dynamic_cast<LookupTableProcessor*>(target.get()))
			{
				ltp->refreshYConvertersAfterRemoval();
			}
		};

		new DelayedFunctionCaller(f, 300);
	}

	originalModulator = nullptr;
	connectedContainer = nullptr;
    
#if USE_BACKEND
    if(auto asP = dynamic_cast<Processor*>(this))
    {
#if USE_OLD_PROCESSOR_DISPATCH
    asP->getMainController()->getProcessorChangeHandler().sendProcessorChangeMessage(asP, MainController::ProcessorChangeHandler::EventType::ProcessorColourChange, false);
#endif
#if USE_NEW_PROCESSOR_DISPATCH
	asP->dispatcher.setColour(Colours::black);
#endif
    }
#endif
}

bool GlobalModulator::connectToGlobalModulator(const String &itemEntry)
{
	if (itemEntry.isNotEmpty())
	{
		StringArray ids = StringArray::fromTokens(itemEntry, ":", "");

		jassert(ids.size() == 2);

		String containerId = ids[0];
		String modulatorId = ids[1];

		Processor::Iterator<GlobalModulatorContainer> iter(dynamic_cast<Processor*>(this)->getMainController()->getMainSynthChain());

		GlobalModulatorContainer *c;

		while ((c = iter.getNextProcessor()) != nullptr)
		{
			if (c->getId() == containerId)
			{
				connectedContainer = c;

				originalModulator = dynamic_cast<Modulator*>(ProcessorHelpers::getFirstProcessorWithName(c, modulatorId));

				if (auto ltp = dynamic_cast<LookupTableProcessor*>(originalModulator.get()))
				{
					ltp->addYValueConverter(defaultYConverter, dynamic_cast<Processor*>(this));
				}
			}
		}

#if USE_BACKEND
        auto asP = dynamic_cast<Processor*>(this);
		ignoreUnused(asP);
#if USE_OLD_PROCESSOR_DISPATCH
	    asP->getMainController()->getProcessorChangeHandler().sendProcessorChangeMessage(asP, MainController::ProcessorChangeHandler::EventType::ProcessorColourChange, false);
#endif
#if USE_NEW_PROCESSOR_DISPATCH
		asP->dispatcher.setColour(Colours::black);
#endif

        
#endif
        
        // return false if the connection can't be established (yet)
        return isConnected();
	}
    
    return true;
}

String GlobalModulator::getItemEntryFor(const GlobalModulatorContainer *c, const Processor *p)
{
	if (c == nullptr || p == nullptr) return String();

	return c->getId() + ":" + p->getId();
}

void GlobalModulator::saveToValueTree(ValueTree &v) const
{
	v.setProperty("UseTable", useTable, nullptr);
	v.setProperty("Inverted", inverted, nullptr);

	saveTable(table, "TableData");

	v.setProperty("Connection", getItemEntryFor(getConnectedContainer(), getOriginalModulator()), nullptr);

}

void GlobalModulator::loadFromValueTree(const ValueTree &v)
{
	useTable = v.getProperty("UseTable");
	inverted = v.getProperty("Inverted");

	loadTable(table, "TableData");

    auto id = v.getProperty("Connection").toString();
    
	if(!connectToGlobalModulator(id))
        pendingConnection = id;
    else
        pendingConnection = {};
}

GlobalVoiceStartModulator::GlobalVoiceStartModulator(MainController *mc, const String &id, int numVoices, Modulation::Mode m) :
VoiceStartModulator(mc, id, numVoices, m),
Modulation(m),
GlobalModulator(mc)
{
	updateParameterSlots();
}

hise::ProcessorMetadata GlobalVoiceStartModulator::createMetadata()
{
	return ProcessorMetadata(getClassType())
		.withPrettyName("Global Voice Start Modulator")
		.withDescription("Connects to a global VoiceStartModulator in a GlobalModulatorContainer, allowing voice-start modulation to be shared across multiple targets.")
		.withType<hise::VoiceStartModulator>()
		.withComplexDataInterface(ExternalData::DataType::Table)
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::UseTable)
			.withId("UseTable")
			.withDescription("Enables a lookup table to transform the incoming modulation value")
			.asToggle()
			.withDefault(0.0f))
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::Inverted)
			.withId("Inverted")
			.withDescription("Inverts the modulation signal (1 - value)")
			.asToggle()
			.withDefault(0.0f));
}

GlobalVoiceStartModulator::~GlobalVoiceStartModulator()
{
	
}

void GlobalVoiceStartModulator::restoreFromValueTree(const ValueTree &v)
{
	VoiceStartModulator::restoreFromValueTree(v);
	loadFromValueTree(v);
}

ValueTree GlobalVoiceStartModulator::exportAsValueTree() const
{
	ValueTree v = VoiceStartModulator::exportAsValueTree();
	saveToValueTree(v);
	return v;
}

ProcessorEditorBody * GlobalVoiceStartModulator::createEditor(ProcessorEditor *parentEditor)
{
#if USE_BACKEND
	return new GlobalModulatorEditor(parentEditor);
#else
	ignoreUnused(parentEditor);
	jassertfalse;
	return nullptr;
#endif
}

void GlobalVoiceStartModulator::setInternalAttribute(int parameterIndex, float newValue)
{
	switch (parameterIndex)
	{
	case UseTable:			useTable = (newValue != 0.0f); break;
	case Inverted:			inverted = (newValue > 0.5f); break;
	default:				jassertfalse; break;
	}
}

float GlobalVoiceStartModulator::getAttribute(int parameterIndex) const
{
	switch (parameterIndex)
	{
	case UseTable:			return useTable ? 1.0f : 0.0f;
	case Inverted:			return inverted ? 1.0f : 0.0f;
	default:				jassertfalse; return -1.0f;
	}
}

float GlobalVoiceStartModulator::calculateVoiceStartValue(const HiseEvent &m)
{
	if (isConnected())
	{
		jassert(m.isNoteOn());

		const int noteNumber = m.getNoteNumber();

		float globalValue = getConnectedContainer()->getConstantVoiceValue(getOriginalModulator(), noteNumber);

		if (useTable)
		{
			globalValue = table->getInterpolatedValue((double)globalValue, sendNotificationAsync);
		}

		return inverted ? 1.0f - globalValue : globalValue;
	}

	return 1.0f;
}

GlobalStaticTimeVariantModulator::GlobalStaticTimeVariantModulator(MainController *mc, const String &id, int numVoices, Modulation::Mode m):
	VoiceStartModulator(mc, id, numVoices, m),
	Modulation(m),
	GlobalModulator(mc)
{
	updateParameterSlots();
}

hise::ProcessorMetadata GlobalStaticTimeVariantModulator::createMetadata()
{
	return ProcessorMetadata(getClassType())
		.withPrettyName("Global Static Time Variant Modulator")
		.withDescription("Captures the current value of a global TimeVariantModulator at voice start, creating a constant per-voice modulation based on the LFO/envelope state at note-on.")
		.withType<hise::VoiceStartModulator>()
		.withComplexDataInterface(ExternalData::DataType::Table)
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::UseTable)
			.withId("UseTable")
			.withDescription("Enables a lookup table to transform the incoming modulation value")
			.asToggle()
			.withDefault(0.0f))
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::Inverted)
			.withId("Inverted")
			.withDescription("Inverts the modulation signal (1 - value)")
			.asToggle()
			.withDefault(0.0f));
}



GlobalStaticTimeVariantModulator::~GlobalStaticTimeVariantModulator()
{
}

void GlobalStaticTimeVariantModulator::restoreFromValueTree(const ValueTree &v)
{
	VoiceStartModulator::restoreFromValueTree(v);
	loadFromValueTree(v);
}

ValueTree GlobalStaticTimeVariantModulator::exportAsValueTree() const
{
	ValueTree v = VoiceStartModulator::exportAsValueTree();
	saveToValueTree(v);
	return v;
}

hise::ProcessorEditorBody * GlobalStaticTimeVariantModulator::createEditor(ProcessorEditor *parentEditor)
{
#if USE_BACKEND
	return new GlobalModulatorEditor(parentEditor);
#else
	ignoreUnused(parentEditor);
	jassertfalse;
	return nullptr;
#endif

}

void GlobalStaticTimeVariantModulator::setInternalAttribute(int parameterIndex, float newValue)
{
	switch (parameterIndex)
	{
	case UseTable:			useTable = (newValue > 0.5f); break;
	case Inverted:			inverted = (newValue > 0.5f); break;
	default:				jassertfalse; break;
	}
}

float GlobalStaticTimeVariantModulator::getAttribute(int parameterIndex) const
{
	switch (parameterIndex)
	{
	case UseTable:			return useTable ? 1.0f : 0.0f;
	case Inverted:			return inverted ? 1.0f : 0.0f;
	default:				jassertfalse; return -1.0f;
	}
}

float GlobalStaticTimeVariantModulator::calculateVoiceStartValue(const HiseEvent&)
{
	if (isConnected())
	{
		float globalValue = static_cast<TimeVariantModulator*>(getOriginalModulator())->getLastConstantValue();

		if (useTable)
		{
			globalValue = table->getInterpolatedValue((double)globalValue, sendNotificationAsync);
		}

		return inverted ? 1.0f - globalValue : globalValue;
	}

	return 1.0f;
}

GlobalTimeVariantModulator::GlobalTimeVariantModulator(MainController *mc, const String &id, Modulation::Mode m) :
TimeVariantModulator(mc, id, m),
Modulation(m),
GlobalModulator(mc),
inputValue(1.0f),
currentValue(1.0f)
{
	updateParameterSlots();
}

hise::ProcessorMetadata GlobalTimeVariantModulator::createMetadata()
{
	return ProcessorMetadata(getClassType())
		.withPrettyName("Global Time Variant Modulator")
		.withDescription("Shares a global TimeVariantModulator signal across multiple targets, allowing real-time continuous modulation from a single source.")
		.withType<hise::TimeVariantModulator>()
		.withComplexDataInterface(ExternalData::DataType::Table)
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::UseTable)
			.withId("UseTable")
			.withDescription("Enables a lookup table to transform the incoming modulation value")
			.asToggle()
			.withDefault(0.0f))
		.withParameter(ProcessorMetadata::ParameterMetadata(GlobalModulator::Parameters::Inverted)
			.withId("Inverted")
			.withDescription("Inverts the modulation signal (1 - value)")
			.asToggle()
			.withDefault(0.0f));
}

void GlobalTimeVariantModulator::restoreFromValueTree(const ValueTree &v)
{
	TimeVariantModulator::restoreFromValueTree(v);
	loadFromValueTree(v);
}

ValueTree GlobalTimeVariantModulator::exportAsValueTree() const
{
	ValueTree v = TimeVariantModulator::exportAsValueTree();

	saveToValueTree(v);

	return v;
}

ProcessorEditorBody * GlobalTimeVariantModulator::createEditor(ProcessorEditor *parentEditor)
{
#if USE_BACKEND
	return new GlobalModulatorEditor(parentEditor);
#else
	ignoreUnused(parentEditor);
	jassertfalse;
	return nullptr;
#endif
}

void GlobalTimeVariantModulator::setInternalAttribute(int parameterIndex, float newValue)
{
	switch (parameterIndex)
	{
	case UseTable:			useTable = (newValue != 0.0f); break;
	case Inverted:			inverted = (newValue > 0.5f); break;
	default:				jassertfalse; break;
	}
}

float GlobalTimeVariantModulator::getAttribute(int parameterIndex) const
{
	switch (parameterIndex)
	{
	case UseTable:			return useTable ? 1.0f : 0.0f;
	case Inverted:			return inverted ? 1.0f : 0.0f;
	default:				jassertfalse; return -1.0f;
	}
}

void GlobalTimeVariantModulator::calculateBlock(int startSample, int numSamples)
{
	if (isConnected())
	{
		if (useTable)
		{
			const float *data = getConnectedContainer()->getModulationValuesForModulator(getOriginalModulator(), startSample);

            if(data != nullptr)
            {
                const float thisInputValue = data[0];
                
                int i = 0;
                
                const int startIndex = startSample;
                const int numToInvert = numSamples;
                
                while (--numSamples >= 0)
                {
                    internalBuffer.setSample(0, startSample++, table->getInterpolatedValue(data[i++], dontSendNotification));
                }
                
				if(numToInvert > 0)
					invertBuffer(startIndex, numToInvert);
                
                
				table->setNormalisedIndexSync(thisInputValue);
                setOutputValue(internalBuffer.getSample(0, startIndex));
                
                return;
            }
		}
		else
		{
            if(auto src = getConnectedContainer()->getModulationValuesForModulator(getOriginalModulator(), startSample))
            {
                FloatVectorOperations::copy(internalBuffer.getWritePointer(0, startSample), src, numSamples);
                invertBuffer(startSample, numSamples);
                
                setOutputValue(internalBuffer.getSample(0, startSample));
                
                return;
            }
		}
	}
	
    FloatVectorOperations::fill(internalBuffer.getWritePointer(0, startSample), 1.0f, numSamples);
    setOutputValue(1.0f);
}

void GlobalTimeVariantModulator::invertBuffer(int startSample, int numSamples)
{
	if (inverted)
	{
		float* d = internalBuffer.getWritePointer(0, startSample);
		FloatVectorOperations::multiply(d, -1.0f, numSamples);
		FloatVectorOperations::add(d, 1.0f, numSamples);
	}
}

GlobalEnvelopeModulator::GlobalEnvelopeModulator(MainController *mc, const String &id, Modulation::Mode m, int numVoices) :
	EnvelopeModulator(mc, id, numVoices, m),
	Modulation(m),
	GlobalModulator(mc)
{
	updateParameterSlots();
}

hise::ProcessorMetadata GlobalEnvelopeModulator::createMetadata()
{
	return EnvelopeModulator::createBaseMetadata()
		.withId(getClassType())
		.withPrettyName("Global Envelope Modulator")
		.withDescription("Connects to a global EnvelopeModulator in a GlobalModulatorContainer, allowing envelope modulation to be shared across multiple targets.")
		.withType<hise::EnvelopeModulator>()
		.withComplexDataInterface(ExternalData::DataType::Table)
		.withParameter(ProcessorMetadata::ParameterMetadata(EnvelopeModulator::Parameters::numParameters + GlobalModulator::Parameters::UseTable)
			.withId("UseTable")
			.withDescription("Enables a lookup table to transform the incoming modulation value")
			.asToggle()
			.withDefault(0.0f))
		.withParameter(ProcessorMetadata::ParameterMetadata(EnvelopeModulator::Parameters::numParameters + GlobalModulator::Parameters::Inverted)
			.withId("Inverted")
			.withDescription("Inverts the modulation signal (1 - value)")
			.asToggle()
			.withDefault(0.0f));
}

void GlobalEnvelopeModulator::restoreFromValueTree(const ValueTree &v)
{
	EnvelopeModulator::restoreFromValueTree(v);
	loadFromValueTree(v);
}

juce::ValueTree GlobalEnvelopeModulator::exportAsValueTree() const
{
	ValueTree v = EnvelopeModulator::exportAsValueTree();
	saveToValueTree(v);
	return v;
}

hise::ProcessorEditorBody * GlobalEnvelopeModulator::createEditor(ProcessorEditor *parentEditor)
{
#if USE_BACKEND
	return new GlobalModulatorEditor(parentEditor);
#else
	ignoreUnused(parentEditor);
	jassertfalse;
	return nullptr;
#endif
}

void GlobalEnvelopeModulator::setInternalAttribute(int parameterIndex, float newValue)
{
	if(parameterIndex < EnvelopeModulator::Parameters::numParameters)
	{
		EnvelopeModulator::setInternalAttribute(parameterIndex, newValue);
		return;
	}

	parameterIndex -= EnvelopeModulator::Parameters::numParameters;

	switch (parameterIndex)
	{
	case UseTable:			useTable = (newValue > 0.5f); break;
	case Inverted:			inverted = (newValue > 0.5f); break;
	default:				jassertfalse; break;
	}
}

float GlobalEnvelopeModulator::getAttribute(int parameterIndex) const
{
	if(parameterIndex < EnvelopeModulator::Parameters::numParameters)
	{
		return EnvelopeModulator::getAttribute(parameterIndex);
	}

	parameterIndex -= EnvelopeModulator::Parameters::numParameters;

	switch (parameterIndex)
	{
	case UseTable:			return useTable ? 1.0f : 0.0f;
	case Inverted:			return inverted ? 1.0f : 0.0f;
	default:				jassertfalse; return -1.0f;
	}
}

float GlobalEnvelopeModulator::startVoice(int voiceIndex)
{
	if (isConnected())
	{
		auto ownerSynth = static_cast<ModulatorSynth*>(getParentProcessor(true));
		auto ownerVoice = static_cast<ModulatorSynthVoice*>(ownerSynth->getVoice(voiceIndex));
		currentEvents[voiceIndex] = ownerVoice->getCurrentHiseEvent();

		envelopeIndex = getConnectedContainer()->getEnvelopeIndex(getOriginalModulator());

		return 0.0f;
	}
	else
	{
		active[voiceIndex] = true;
		currentEvents[voiceIndex] = HiseEvent();
		
		return getInitialValue();
	}
}

void GlobalEnvelopeModulator::stopVoice(int voiceIndex)
{
	active[voiceIndex] = false;
}

void GlobalEnvelopeModulator::prepareToPlay(double sampleRate, int samplesPerBlock)
{
	connectIfPending();
	EnvelopeModulator::prepareToPlay(sampleRate, samplesPerBlock);
}

bool GlobalEnvelopeModulator::isPlaying(int voiceIndex) const
{
	if (isConnected())
	{
		auto currentEvent = currentEvents[voiceIndex];
		return getConnectedContainer()->isEnvelopePlaying(envelopeIndex, currentEvent);

		//return static_cast<const EnvelopeModulator*>(getOriginalModulator())->isPlaying(voiceIndex);
	}
	else
	{
		return active[voiceIndex];
	}
}

hise::EnvelopeModulator::ModulatorState * GlobalEnvelopeModulator::createSubclassedState(int voiceIndex) const
{
	return new EnvelopeModulator::ModulatorState(voiceIndex);
}

void GlobalEnvelopeModulator::calculateBlock(int startSample, int numSamples)
{
	if (isConnected())
	{
		auto voiceIndex = polyManager.getCurrentVoice();
		auto currentEvent = currentEvents[voiceIndex];


		if (static_cast<ModulatorSynth*>(getParentProcessor(true))->isInGroup())
		{
			auto unisonoAmount = (int)getParentProcessor(true)->getParentProcessor(true)->getAttribute(ModulatorSynthGroup::UnisonoVoiceAmount);

			voiceIndex /= unisonoAmount;
		}
		
		if (useTable)
		{
			const float *data = getConnectedContainer()->getEnvelopeValuesForModulator(envelopeIndex, startSample, currentEvent);

			if (data != nullptr)
			{
				const float thisInputValue = data[0];

				int i = 0;

				const int startIndex = startSample;

				while (--numSamples >= 0)
				{
					internalBuffer.setSample(0, startSample++, table->getInterpolatedValue(data[i++], dontSendNotification));
				}

#if 0
				if (numSamples > 0)
					invertBuffer(startSample, numSamples);
#endif


				table->setNormalisedIndexSync(thisInputValue);
				setOutputValue(internalBuffer.getSample(0, startIndex));

				return;
			}
			else
			{
				auto v = table->getInterpolatedValue(0.0f, dontSendNotification);

				FloatVectorOperations::fill(internalBuffer.getWritePointer(0, startSample), v, numSamples);
				setOutputValue(v);
			}
		}
		else
		{
			if (auto src = getConnectedContainer()->getEnvelopeValuesForModulator(envelopeIndex, startSample, currentEvent))
			{
				FloatVectorOperations::copy(internalBuffer.getWritePointer(0, startSample), src, numSamples);
				//invertBuffer(startSample, numSamples);

				setOutputValue(internalBuffer.getSample(0, startSample));

				return;
			}
			else
			{
				FloatVectorOperations::fill(internalBuffer.getWritePointer(0, startSample), 0.0f, numSamples);
				setOutputValue(0.0f);
			}
		}
	}
	else
	{
		auto v = Modulation::getInitialValue();
		FloatVectorOperations::fill(internalBuffer.getWritePointer(0, startSample), v, numSamples);
		setOutputValue(v);
	}

	
}

NoGlobalsConstrainer::NoGlobalsConstrainer()
{
	illegalTypes.add(GlobalEnvelopeModulator::getClassType());
	illegalTypes.add(GlobalVoiceStartModulator::getClassType());
	illegalTypes.add(GlobalTimeVariantModulator::getClassType());
	illegalTypes.add(GlobalStaticTimeVariantModulator::getClassType());
}

hise::ProcessorMetadata::WildcardFilterList NoGlobalsConstrainer::getWildcard()
{
	return {
		{
			ProcessorMetadataIds::Modulator,
			makeNegativeFilterWildcard<GlobalEnvelopeModulator,
									   GlobalVoiceStartModulator,
									   GlobalTimeVariantModulator,
									   GlobalStaticTimeVariantModulator>()
		}
	};
}

} // namespace hise
