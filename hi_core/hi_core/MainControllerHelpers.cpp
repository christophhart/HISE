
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


MidiControllerAutomationHandler::MidiControllerAutomationHandler(MainController *mc_) :
anyUsed(false),
mpeData(mc_),
mc(mc_),
ccName("MIDI CC"),
externalSaver(*this)
{
	filterChannels = HISE_GET_PREPROCESSOR(mc, HISE_USE_MIDI_CHANNELS_FOR_AUTOMATION);

	tempBuffer.ensureSize(2048);
	clear(sendNotification);
}

void MidiControllerAutomationHandler::addMidiControlledParameter(Processor *interfaceProcessor, int attributeIndex, NormalisableRange<double> parameterRange, const ValueToTextConverter& converter, int macroIndex)
{
	ScopedLock sl(mc->getLock());

	unlearnedData.processor = interfaceProcessor;
	unlearnedData.attribute = attributeIndex;
	unlearnedData.parameterRange = parameterRange;
	unlearnedData.fullRange = parameterRange;
	unlearnedData.macroIndex = macroIndex;
	unlearnedData.textConverter = converter;
	unlearnedData.used = true;
}

bool MidiControllerAutomationHandler::isLearningActive() const
{
	return unlearnedData.used;
}

bool MidiControllerAutomationHandler::isLearningActive(Processor *interfaceProcessor, int attributeIndex) const
{
	return unlearnedData.processor == interfaceProcessor && unlearnedData.attribute == attributeIndex;
}

void MidiControllerAutomationHandler::deactivateMidiLearning()
{
	ScopedLock sl(mc->getLock());

	unlearnedData = AutomationData();
}

void MidiControllerAutomationHandler::setUnlearndedMidiControlNumber(Key k, NotificationType notifyListeners)
{
	jassert(isLearningActive());

	if (!shouldAddControllerToPopup(k.ccNumber))
	{
		return;
	}

	ScopedLock sl(mc->getLock());

	auto iter = createIterator();
	AutomationData a;

	while (iter.next(&a))
	{
		if (a.processor == unlearnedData.processor && a.attribute == unlearnedData.attribute)
			iter.eraseCurrentElement();
	}

	unlearnedData.k = k;

	if (exclusiveMode)
	{
		if(filterChannels)
		{
			createIterator().removeMatches(k);
		}
		else
		{
			automationData[k].clear();
		}

		automationData[k].push_back(unlearnedData);
	}
	else
		automationData[k].push_back(unlearnedData);

	unlearnedData = AutomationData();

	anyUsed = true;

	if (notifyListeners)
		sendChangeMessage();
}

MidiControllerAutomationHandler::Key MidiControllerAutomationHandler::getMidiControllerNumber(Processor *interfaceProcessor, int attributeIndex) const
{
	if(!anyUsed)
		return {};

	auto iter = createIterator();

	AutomationData a;

	while(iter.next(&a))
	{
		if(a.processor == interfaceProcessor && a.attribute == attributeIndex)
			return iter.getCurrentKey();
	}

	return {};
}

void MidiControllerAutomationHandler::refreshAnyUsedState()
{
	AudioThreadGuard::Suspender suspender;
	LockHelpers::SafeLock sl(mc, LockHelpers::Type::AudioLock);

	ignoreUnused(suspender);

	anyUsed = false;
	auto iter = createIterator();
	AutomationData a;

	while(iter.next(&a))
	{
		if(a.used)
		{
			anyUsed = true;
			return;
		}
	}
}

void MidiControllerAutomationHandler::clear(NotificationType notifyListeners)
{
	filterChannels = HISE_GET_PREPROCESSOR(mc, HISE_USE_MIDI_CHANNELS_FOR_AUTOMATION);

	automationData.clear();
	unlearnedData = {};

	anyUsed = false;
	
	if (notifyListeners == sendNotification)
		sendChangeMessage();
}

void MidiControllerAutomationHandler::removeMidiControlledParameter(Processor *interfaceProcessor, int attributeIndex, NotificationType notifyListeners)
{
	{
		AudioThreadGuard audioGuard(&(mc->getKillStateHandler()));
		LockHelpers::SafeLock sl(mc, LockHelpers::Type::AudioLock);

		auto iter = createIterator();
		AutomationData a;

		while(iter.next(&a))
		{
			if(a.processor == interfaceProcessor && a.attribute == attributeIndex)
				iter.eraseCurrentElement();
		}
	}

	refreshAnyUsedState();

	if (notifyListeners == sendNotification)
		sendChangeMessage();
}

MidiControllerAutomationHandler::AutomationData::AutomationData() :
processor(nullptr),
attribute(-1),
parameterRange(NormalisableRange<double>()),
fullRange(NormalisableRange<double>()),
macroIndex(-1),
used(false),
inverted(false),
textConverter({})
{

}

void MidiControllerAutomationHandler::AutomationData::clear()
{
	processor = nullptr;
	attribute = -1;
	parameterRange = NormalisableRange<double>();
	fullRange = NormalisableRange<double>();
	macroIndex = -1;
	k = {};
	inverted = false;
	used = false;
	textConverter = {};
}


bool MidiControllerAutomationHandler::AutomationData::operator==(const AutomationData& other) const
{
	return other.processor == processor && other.attribute == attribute;
}

void MidiControllerAutomationHandler::AutomationData::restoreFromValueTree(const ValueTree &v)
{
	auto ch = (int)v.getProperty("Channel", -1);

	// it's stored as based-one channel for consistency so we have to subtract that.
	if(ch != -1)
		ch -= 1;

	auto ccNumber = v.getProperty("Controller", 1);;

	k = { ch, ccNumber };

	processor = ProcessorHelpers::getFirstProcessorWithName(mc->getMainSynthChain(), v.getProperty("Processor"));
	macroIndex = v.getProperty("MacroIndex");

	auto attributeString = v.getProperty("Attribute", attribute).toString();

	const bool isParameterId = attributeString.containsAnyOf("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");

	// The parameter was stored correctly as ID
	if (isParameterId && processor.get() != nullptr)
	{
		auto numCustomAutomationSlots = processor->getMainController()->getUserPresetHandler().getNumCustomAutomationData();

		if (numCustomAutomationSlots != 0)
		{
			for (int j = 0; j < numCustomAutomationSlots; j++)
			{
				if (auto ah = processor->getMainController()->getUserPresetHandler().getCustomAutomationData(j))
				{
					if (ah->id == attributeString)
					{
						attribute = j;
						break;
					}
				}
			}
		}
		else
		{
			const Identifier pId(attributeString);

			for (int j = 0; j < processor->getNumParameters(); j++)
			{
				if (processor->getIdentifierForParameterIndex(j) == pId)
				{
					attribute = j;
					break;
				}
			}
		}
	}
	else
	{
		// This tries to obtain the correct id.
		auto presetVersion = v.getRoot().getProperty("Version").toString();

		const Identifier pId = UserPresetHelpers::getAutomationIndexFromOldVersion(presetVersion, attributeString.getIntValue());

		if (pId.isNull())
		{
			attribute = attributeString.getIntValue();
		}
		else
		{
			for (int j = 0; j < processor->getNumParameters(); j++)
			{
				if (processor->getIdentifierForParameterIndex(j) == pId)
				{
					attribute = j;
					break;
				}
			}
		}
	}

	double start = v.getProperty("Start");
	double end = v.getProperty("End");
	double skew = v.getProperty("Skew", parameterRange.skew);
	double interval = v.getProperty("Interval", parameterRange.interval);

	textConverter = ValueToTextConverter::fromString(v.getProperty("Converter", ""));

	auto fullStart = v.getProperty("FullStart", start);
	auto fullEnd = v.getProperty("FullEnd", end);

	parameterRange = NormalisableRange<double>(start, end, interval, skew);
	fullRange = NormalisableRange<double>(fullStart, fullEnd, interval, skew);

	used = true;
	inverted = v.getProperty("Inverted", false);
}

juce::ValueTree MidiControllerAutomationHandler::AutomationData::exportAsValueTree() const
{
	ValueTree cc("Controller");

	cc.setProperty("Controller", (int)k.ccNumber, nullptr);
	cc.setProperty("Channel", (int)k.getMidiChannelBasedOne(), nullptr);
	cc.setProperty("Processor", processor->getId(), nullptr);
	cc.setProperty("MacroIndex", macroIndex, nullptr);
	cc.setProperty("Start", parameterRange.start, nullptr);
	cc.setProperty("End", parameterRange.end, nullptr);
	cc.setProperty("FullStart", fullRange.start, nullptr);
	cc.setProperty("FullEnd", fullRange.end, nullptr);
	cc.setProperty("Skew", parameterRange.skew, nullptr);
	cc.setProperty("Interval", parameterRange.interval, nullptr);
	cc.setProperty("Converter", textConverter.toString(), nullptr);

	if (auto ap = processor->getMainController()->getUserPresetHandler().getCustomAutomationData(attribute))
	{
		cc.setProperty("Attribute", ap->id, nullptr);
	}
	else
	{
		cc.setProperty("Attribute", processor->getIdentifierForParameterIndex(attribute).toString(), nullptr);
	}

	cc.setProperty("Inverted", inverted, nullptr);

	return cc;
}


struct MidiControllerAutomationHandler::MPEData::Data: public Processor::DeleteListener
{
	Data(MPEData& parent_) :
		Processor::DeleteListener(),
		parent(parent_)
	{};

	void add(MPEModulator* m)
	{
		m->addDeleteListener(this);
		connections.addIfNotAlreadyThere(m);
	}

	void remove(MPEModulator* m)
	{
		m->removeDeleteListener(this);
		connections.removeAllInstancesOf(m);
	}

	void processorDeleted(Processor* deletedProcessor) override
	{
		if (auto m = dynamic_cast<MPEModulator*>(deletedProcessor))
		{
			connections.removeAllInstancesOf(m);

            parent.sendAsyncNotificationMessage(m, EventType::MPEModConnectionRemoved);
		}
		else
			jassertfalse;
	}

	void clear()
	{
		for (auto c : connections)
		{
			if (c)
			{
				c->removeDeleteListener(this);
				c->setBypassed(true);
				c->sendOtherChangeMessage(dispatch::library::ProcessorChangeEvent::Custom);
			}
			else
				jassertfalse;
		}

		connections.clear();
	}

	void updateChildEditorList(bool /*forceUpdate*/) override {};

	MPEData& parent;
	Array<WeakReference<MPEModulator>> connections;
};

MidiControllerAutomationHandler::MPEData::MPEData(MainController* mc) :
	ControlledObject(mc),
	data(new Data(*this)),
	asyncRestorer(*this)
{

}

MidiControllerAutomationHandler::MPEData::~MPEData()
{
	jassert(listeners.size() == 0);
	data = nullptr;
}

void MidiControllerAutomationHandler::MPEData::AsyncRestorer::timerCallback()
{

}

void MidiControllerAutomationHandler::MPEData::restoreFromValueTree(const ValueTree &v)
{
	pendingData = v;

	auto f = [this](Processor* p)
	{
		LockHelpers::noMessageThreadBeyondInitialisation(p->getMainController());

		clear();

		static const Identifier id("ID");

		setMpeMode(pendingData.getProperty("Enabled", false));

		for (auto d : pendingData)
		{
			jassert(d.hasType("Processor"));

			d.setProperty("Type", "MPEModulator", nullptr);
			d.setProperty("Intensity", 1.0f, nullptr);

			ValueTree dummyChild("ChildProcessors");

			d.addChild(dummyChild, -1, nullptr);
			String id_ = d.getProperty(id).toString();

			if (auto mod = findMPEModulator(id_))
			{
				mod->restoreFromValueTree(d);
				addConnection(mod, dontSendNotification);
			}
		}

		

        sendAsyncNotificationMessage(nullptr, EventType::MPEDataReloaded);
        
        return SafeFunctionCall::OK;
	};

	getMainController()->getKillStateHandler().killVoicesAndCall(getMainController()->getMainSynthChain(), f, MainController::KillStateHandler::TargetThread::SampleLoadingThread);

	asyncRestorer.restore(v);
}

juce::ValueTree MidiControllerAutomationHandler::MPEData::exportAsValueTree() const
{
	ValueTree connectionData("MPEData");

	connectionData.setProperty("Enabled", mpeEnabled, nullptr);

	static const Identifier t("Type");
	static const Identifier i_("Intensity");
	

	for (auto mod : data->connections)
	{
		if (mod.get() != nullptr)
		{
			auto child = mod->exportAsValueTree();
			child.removeChild(0, nullptr);
			child.removeChild(0, nullptr);
			jassert(child.getNumChildren() == 0);
			child.removeProperty(t, nullptr);
			child.removeProperty(i_, nullptr);
			
			
			connectionData.addChild(child, -1, nullptr);
		}
	}

	return connectionData;
}

void MidiControllerAutomationHandler::MPEData::sendAsyncNotificationMessage(MPEModulator* mod, EventType type)
{
    WeakReference<MPEModulator> ref(mod);
    
	auto saveToExternal = matchesStateTarget(UserPresetStateManager::StateTarget::External);

    auto f = [ref, type, saveToExternal](Dispatchable* obj)
    {
		auto d = static_cast<MPEData*>(obj);

		if (saveToExternal)
			d->getMainController()->getUserPresetHandler().saveExternalPresetData();

		if(ref.get() == nullptr && (type == EventType::MPEModConnectionAdded || type == MPEModConnectionRemoved))
            return Dispatchable::Status::OK;
        
        jassert_message_thread;
        
        ScopedLock sl(d->listeners.getLock());
        
        for (auto l : d->listeners)
        {
            if (l == ref.get())
                continue;
            
            if (l)
            {
                switch(type)
                {
                    case EventType::MPEModConnectionAdded:   l->mpeModulatorAssigned(ref, true); break;
                    case EventType::MPEModConnectionRemoved: l->mpeModulatorAssigned(ref, false); break;
                    case EventType::MPEModeChanged:          l->mpeModeChanged(d->mpeEnabled); break;
                    case EventType::MPEDataReloaded:         l->mpeDataReloaded(); break;
                    default:                                 jassertfalse; break;
                }
            }
        }
        
        return Dispatchable::Status::OK;
    };
    
    getMainController()->getLockFreeDispatcher().callOnMessageThreadAfterSuspension(this, f);

}
    
void MidiControllerAutomationHandler::MPEData::addConnection(MPEModulator* mod, NotificationType notifyListeners/*=sendNotification*/)
{
    jassert(mod->isOnAir());
    
    jassert(LockHelpers::noMessageThreadBeyondInitialisation(mod->getMainController()));
    
	if (!data->connections.contains(mod))
	{
		data->add(mod);

        mod->mpeModulatorAssigned(mod, true);
        
		if (notifyListeners == sendNotification)
            sendAsyncNotificationMessage(mod, EventType::MPEModConnectionAdded);
	}
}

void MidiControllerAutomationHandler::MPEData::removeConnection(MPEModulator* mod, NotificationType notifyListeners/*=sendNotification*/)
{
    if(mod->isOnAir())
    {
        jassert(LockHelpers::noMessageThreadBeyondInitialisation(mod->getMainController()));
    }
    
	if (data->connections.contains(mod))
	{
		data->remove(mod);

        if(mod->isOnAir())
            mod->mpeModulatorAssigned(mod, false);

		if (notifyListeners == sendNotification)
            sendAsyncNotificationMessage(mod, EventType::MPEModConnectionRemoved);
	}
	else if (mod != nullptr)
	{
		sendAmountChangeMessage();
	}
}

MPEModulator* MidiControllerAutomationHandler::MPEData::getModulator(int index) const
{
	return data->connections[index].get();
}

MPEModulator* MidiControllerAutomationHandler::MPEData::findMPEModulator(const String& modName) const
{
	return dynamic_cast<MPEModulator*>(ProcessorHelpers::getFirstProcessorWithName(getMainController()->getMainSynthChain(), modName));
}

juce::StringArray MidiControllerAutomationHandler::MPEData::getListOfUnconnectedModulators(bool prettyName) const
{
	Processor::Iterator<MPEModulator> iter(getMainController()->getMainSynthChain(), false);

	StringArray sa;

	while (auto m = iter.getNextProcessor())
	{
		if (!data->connections.contains(m))
			sa.add(m->getId());
	}

	if (prettyName)
	{
		for (auto& s : sa)
		{
			s = getPrettyName(s);
		}
	}

	return sa;
}

juce::String MidiControllerAutomationHandler::MPEData::getPrettyName(const String& id)
{
	auto n = id.replace("MPE", "");
	String pretty;
	auto ptr = n.getCharPointer();
	bool lastWasUppercase = true;

	while (!ptr.isEmpty())
	{
		if (ptr.isUpperCase() && !lastWasUppercase)
			pretty << " ";

		lastWasUppercase = ptr.isUpperCase();
		pretty << ptr.getAddress()[0];
		ptr++;
	}

	return pretty;
}

void MidiControllerAutomationHandler::MPEData::clear()
{
	data->clear();

	Processor::Iterator<MPEModulator> iter(getMainController()->getMainSynthChain());

	while (auto m = iter.getNextProcessor())
	{
		m->resetToDefault();
	}
	
}

void MidiControllerAutomationHandler::MPEData::reset()
{
	clear();
	mpeEnabled = false;

    
    sendAsyncNotificationMessage(nullptr, EventType::MPEModeChanged);
}

int MidiControllerAutomationHandler::MPEData::size() const
{
	return data->connections.size();
}

void MidiControllerAutomationHandler::MPEData::setMpeMode(bool shouldBeOn)
{
	getMainController()->getKeyboardState().injectMessage(MidiMessage::controllerEvent(1, 74, 64));
	getMainController()->getKeyboardState().injectMessage(MidiMessage::pitchWheel(1, 8192));
	getMainController()->allNotesOff();

	if (mpeEnabled != shouldBeOn)
	{
		mpeEnabled = shouldBeOn;

		// Do this synchronously
		ScopedLock sl(listeners.getLock());

		for (auto l : listeners)
		{
			if (l != nullptr)
				l->mpeModeChanged(mpeEnabled);
		}
	}
}

bool MidiControllerAutomationHandler::MPEData::contains(MPEModulator* mod) const
{
	return data->connections.contains(mod);
}



ValueTree MidiControllerAutomationHandler::exportAsValueTree() const
{
	{
		SimpleReadWriteLock::ScopedReadLock sl(unloadLock);

		if (unloadedData.isValid())
			return unloadedData.createCopy();
	}

	ValueTree v("MidiAutomation");

	auto iter = createIterator();

	AutomationData a;
	while(iter.next(&a))
	{
		if (a.used && a.processor != nullptr)
		{
			auto cc = a.exportAsValueTree();
			v.addChild(cc, -1, nullptr);
		}
	}

	return v;
}

void MidiControllerAutomationHandler::restoreFromValueTree(const ValueTree &v)
{
	if (v.getType() != Identifier("MidiAutomation")) return;

	clear(sendNotification);

	for (int i = 0; i < v.getNumChildren(); i++)
	{
		ValueTree cc = v.getChild(i);

		int controller = cc.getProperty("Controller", 1);
		int8 channel = (int)cc.getProperty("Channel", -1);

		Key k(channel, controller);

		AutomationData a;
		a.mc = mc;
		a.restoreFromValueTree(cc);

		automationData[k].push_back(std::move(a));
	}

    if(mc->getUserPresetHandler().isInternalPresetLoad())
        sendSynchronousChangeMessage();
    else
        sendChangeMessage();

	refreshAnyUsedState();
}

Identifier MidiControllerAutomationHandler::getUserPresetStateId() const
{ return UserPresetIds::MidiAutomation; }

void MidiControllerAutomationHandler::resetUserPresetState(const var& initDefaultValues)
{ 
	clear(sendNotification); 

	if (initDefaultValues.isArray())
	{
		auto vt = ValueTreeConverters::convertVarArrayToFlatValueTree(initDefaultValues, "MidiAutomation", "Controller");
		restoreFromValueTree(vt);
	}
}

MidiControllerAutomationHandler::MPEData::Listener::~Listener()
{}

void MidiControllerAutomationHandler::MPEData::Listener::mpeModulatorAmountChanged()
{}

Identifier MidiControllerAutomationHandler::MPEData::getUserPresetStateId() const
{ return UserPresetIds::MPEData; }

void MidiControllerAutomationHandler::MPEData::resetUserPresetState(const var&)
{ reset(); }

bool MidiControllerAutomationHandler::MPEData::isMpeEnabled() const
{ return mpeEnabled; }

void MidiControllerAutomationHandler::MPEData::addListener(Listener* l)
{
	listeners.addIfNotAlreadyThere(l);

	// Fire this once to setup the correct state
	l->mpeModeChanged(mpeEnabled);
}

void MidiControllerAutomationHandler::MPEData::removeListener(Listener* l)
{
	listeners.removeAllInstancesOf(l);
}

void MidiControllerAutomationHandler::MPEData::sendAmountChangeMessage()
{
	ScopedLock sl(listeners.getLock());

	for (auto l : listeners)
	{
		if (l)
			l->mpeModulatorAmountChanged();
	}
}

MidiControllerAutomationHandler::MPEData::AsyncRestorer::AsyncRestorer(MPEData& parent_):
	parent(parent_)
{}

void MidiControllerAutomationHandler::MPEData::AsyncRestorer::restore(const ValueTree& v)
{
	data = v;
	dirty = true;
	startTimer(50);
}

MidiControllerAutomationHandler::AutomationData::~AutomationData()
{ clear(); }

MidiControllerAutomationHandler::MPEData& MidiControllerAutomationHandler::getMPEData()
{ return mpeData; }

const MidiControllerAutomationHandler::MPEData& MidiControllerAutomationHandler::getMPEData() const
{ return mpeData; }

MidiControllerAutomationHandler::Container<MidiControllerAutomationHandler::AutomationData>::Iterator
MidiControllerAutomationHandler::createIterator() const
{
	auto useChannels = HISE_GET_PREPROCESSOR(mc, HISE_USE_MIDI_CHANNELS_FOR_AUTOMATION);
	return automationData.createIterator(!useChannels);
}

void MidiControllerAutomationHandler::setUnloadedData(const ValueTree& v)
{
	unloadedData = v;
}

void MidiControllerAutomationHandler::loadUnloadedData()
{
	{
		SimpleReadWriteLock::ScopedReadLock sl(unloadLock);

		if(unloadedData.isValid())
			restoreFromValueTree(unloadedData);
	}

	SimpleReadWriteLock::ScopedWriteLock sl(unloadLock);
	unloadedData = {};
}

void MidiControllerAutomationHandler::setControllerPopupNumbers(BigInteger controllerNumberToShow)
{
	controllerNumbersInPopup = controllerNumberToShow;
}

bool MidiControllerAutomationHandler::hasSelectedControllerPopupNumbers() const
{
	return !controllerNumbersInPopup.isZero();
}

bool MidiControllerAutomationHandler::shouldAddControllerToPopup(int controllerValue) const
{
	if (!hasSelectedControllerPopupNumbers())
		return true;

	return controllerNumbersInPopup[controllerValue];
}

bool MidiControllerAutomationHandler::isMappable(int controllerValue) const
{
	if (isPositiveAndBelow(controllerValue, 128))
	{
		if (!exclusiveMode)
			return shouldAddControllerToPopup(controllerValue);
		else
		{
			auto empty = true;

			for(int i = 0; i < Key::MaxChannel + 1; i++)
			{
				empty &= automationData.getChannelData(i)[controllerValue].empty();
			}

			return shouldAddControllerToPopup(controllerValue) && empty;
		}
	}
		
	return false;
}

void MidiControllerAutomationHandler::setExclusiveMode(bool shouldBeExclusive)
{
	exclusiveMode = shouldBeExclusive;
}

void MidiControllerAutomationHandler::setConsumeAutomatedControllers(bool shouldConsume)
{
	consumeEvents = shouldConsume;
}

void MidiControllerAutomationHandler::setControllerPopupNames(const StringArray& newControllerNames)
{
	controllerNames = newControllerNames;
}

String MidiControllerAutomationHandler::getControllerName(int controllerIndex)
{
	if (isPositiveAndBelow(controllerIndex, controllerNames.size()))
	{
		return controllerNames[controllerIndex];
	}
	else
	{
		String s;
		s << "CC#" << controllerIndex;
		return s;
	}
}

void MidiControllerAutomationHandler::setCCName(const String& newCCName)
{ ccName = newCCName; }

String MidiControllerAutomationHandler::getCCName() const
{ return ccName; }

void MidiControllerAutomationHandler::handleParameterData(MidiBuffer &b)
{
	const bool bufferEmpty = b.isEmpty();
	const bool noCCsUsed = !anyUsed && !unlearnedData.used;

	if (bufferEmpty || noCCsUsed) return;

	tempBuffer.clear();

	MidiBuffer::Iterator mb(b);
	MidiMessage m;

	int samplePos;

	

	while (mb.getNextEvent(m, samplePos))
	{
		bool consumed = false;

		if (m.isController())
		{
			Key k(m, !filterChannels);
			
			if (isLearningActive())
			{
				setUnlearndedMidiControlNumber(k, sendNotification);
			}

			HiseEvent he(m);
			consumed = handleControllerMessage(he);
		}

		if (!consumed) tempBuffer.addEvent(m, samplePos);
	}

	b.clear();
	b.addEvents(tempBuffer, 0, -1, 0);
}


bool MidiControllerAutomationHandler::handleControllerMessage(const HiseEvent& e)
{
	if(!anyUsed)
		return false;

	Key k(e, !filterChannels);
	
    bool thisConsumed = false;

	auto f = [&](AutomationData& a)
	{
		if (a.used && a.processor.get() != nullptr)
		{
			jassert(a.processor.get() != nullptr);

			// MIDI events should not be propagated as plugin parameter changes
			ScopedValueSetter<bool> setter(a.processor->getMainController()->getPluginParameterUpdateState(), false);
			
			auto normalizedValue = (double)e.getControllerValue() / 127.0;

			if (a.inverted) normalizedValue = 1.0 - normalizedValue;

			const double value = a.parameterRange.convertFrom0to1(normalizedValue);

			const float snappedValue = (float)a.parameterRange.snapToLegalValue(value);

			if (a.macroIndex != -1)
			{
				a.processor->getMainController()->getMacroManager().getMacroChain()->setMacroControl(a.macroIndex, (float)e.getControllerValue(), sendNotification);
			}
			else
			{
				if (a.lastValue != snappedValue)
				{
					auto& uph = a.processor->getMainController()->getUserPresetHandler();

					if (uph.isUsingCustomDataModel())
					{
						if (auto ad = uph.getCustomAutomationData(a.attribute))
							ad->call(snappedValue, dispatch::DispatchType::sendNotificationSync);
					}
					else
					{
						a.processor->setAttribute(a.attribute, snappedValue, sendNotificationSync);
					}

					a.lastValue = snappedValue;
				}
			}

			return consumeEvents;
		}

		return false;
	};

	for (auto& a : automationData[k])
		thisConsumed |= f(a);

	if(!k.isOmni()) // check the omni assignments
	{
		for(auto& a: automationData[k.asOmni()])
			thisConsumed |= f(a);
	}

	return thisConsumed;
}

hise::MidiControllerAutomationHandler::AutomationData MidiControllerAutomationHandler::getDataFromIndex(int index) const
{
	if(!anyUsed)
		return {};

	return createIterator().getDataFromIndex(index);
}

void MidiControllerAutomationHandler::ExternalSaver::changeListenerCallback(SafeChangeBroadcaster* b)
{
	if (parent.matchesStateTarget(UserPresetStateManager::StateTarget::External))
	{
		parent.mc->getUserPresetHandler().saveExternalPresetData();
	}
}

int MidiControllerAutomationHandler::getIndexForKey(Key key) const
{
	return createIterator().getIndexForKey(key);;
}

int MidiControllerAutomationHandler::getNumActiveConnections() const
{
	if(!anyUsed)
		return 0;

	return createIterator().getNumItems();
}

bool MidiControllerAutomationHandler::setNewRangeForParameter(int index, NormalisableRange<double> range)
{
	if(!anyUsed)
		return false;
	
	return createIterator().perform(index, [range](AutomationData& d)
	{
		d.parameterRange = range;
		return true;
	});
}

bool MidiControllerAutomationHandler::setParameterInverted(int index, bool value)
{
	if(!anyUsed)
		return false;

	return createIterator().perform(index, [value](AutomationData& d)
	{
		d.inverted = value;
		return true;
	});
}

void ConsoleLogger::logMessage(const String &message)
{
	if (message.startsWith("!"))
	{
		debugError(processor, message.substring(1));
	}
	else
	{
		debugToConsole(processor, message);
	}
}

ControlledObject::ControlledObject(MainController *m, bool notifyOnShutdown) :
	controller(m),
	registerShutdown(notifyOnShutdown)
{
	if(registerShutdown)
		controller->registerControlledObject(this);

	jassert(m != nullptr);
};

ControlledObject::~ControlledObject()
{
	if(registerShutdown)
		controller->removeControlledObject(this);

	// Oops, this ControlledObject was not connected to a MainController
	jassert(controller != nullptr);

	masterReference.clear();
};

class DelayedRenderer::Pimpl
{
public:

	Pimpl() {}

	bool shouldDelayRendering() const 
	{
#if IS_STANDALONE_APP || IS_STANDALONE_FRONTEND || (HISE_EVENT_RASTER == 1)
		return false;
#else
		return hostType.isFruityLoops();
#endif
	}

#if !(IS_STANDALONE_APP || IS_STANDALONE_FRONTEND)
	PluginHostType hostType;
#endif

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Pimpl)
};

DelayedRenderer::DelayedRenderer(MainController* mc_) :
	pimpl(new Pimpl()),
	mc(mc_)
{
#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
	memset(leftOverChannels, 0, sizeof(leftOverChannels));
#else
	memset(leftOverChannels, 0, sizeof(float)*HISE_NUM_PLUGIN_CHANNELS * HISE_EVENT_RASTER);
#endif
}

DelayedRenderer::~DelayedRenderer()
{
	pimpl = nullptr;
}

bool DelayedRenderer::shouldDelayRendering() const
{
	return pimpl->shouldDelayRendering();
}

CircularAudioSampleBuffer::CircularAudioSampleBuffer(int numChannels_, int numSamples) :
	internalBuffer(numChannels_, numSamples),
	numChannels(numChannels_),
	size(numSamples)
{
	internalBuffer.clear();
	internalMidiBuffer.ensureSize(1024);
}

bool CircularAudioSampleBuffer::writeSamples(const AudioSampleBuffer& source, int offsetInSource, int numSamples)
{
	jassert(source.getNumChannels() == internalBuffer.getNumChannels());

	const bool needsWrapping = writeIndex + numSamples > size;

	if (needsWrapping)
	{
		const int numSamplesBeforeWrap = size - writeIndex;

		if (numSamplesBeforeWrap > 0)
		{
			for (int i = 0; i < numChannels; i++)
			{
				auto w = internalBuffer.getWritePointer(i, writeIndex);
				auto r = source.getReadPointer(i, offsetInSource);

				FloatVectorOperations::copy(w, r, numSamplesBeforeWrap);
			}
		}

		const int numSamplesAfterWrap = numSamples - numSamplesBeforeWrap;

		if (numSamplesAfterWrap > 0)
		{
			for (int i = 0; i < numChannels; i++)
			{
				auto w = internalBuffer.getWritePointer(i, 0);
				auto r = source.getReadPointer(i, offsetInSource + numSamplesBeforeWrap);

				FloatVectorOperations::copy(w, r, numSamplesAfterWrap);
			}

			
		}

		writeIndex = numSamplesAfterWrap;
	}
	else
	{
		for (int i = 0; i < numChannels; i++)
		{
			auto w = internalBuffer.getWritePointer(i, writeIndex);
			auto r = source.getReadPointer(i, offsetInSource);

			FloatVectorOperations::copy(w, r, numSamples);
		}

		writeIndex += numSamples;
	}

	numAvailable += numSamples;

	const bool ok = numAvailable <= size;
	jassert(ok);
	return ok;
}

bool CircularAudioSampleBuffer::readSamples(AudioSampleBuffer& destination, int offsetInDestination, int numSamples)
{
	jassert(destination.getNumChannels() == internalBuffer.getNumChannels());

	numAvailable -= numSamples;

	jassert(numAvailable >= 0);

	const bool needsWrapping = readIndex + numSamples > size;

	if (needsWrapping)
	{
		const int numSamplesBeforeWrap = size - readIndex;

		if (numSamplesBeforeWrap > 0)
		{
			for (int i = 0; i < numChannels; i++)
			{
				auto r = internalBuffer.getReadPointer(i, readIndex);
				auto w = destination.getWritePointer(i, offsetInDestination);

				FloatVectorOperations::copy(w, r, numSamplesBeforeWrap);
			}
		}

		const int numSamplesAfterWrap = numSamples - numSamplesBeforeWrap;

		if (numSamplesAfterWrap > 0)
		{
			for (int i = 0; i < numChannels; i++)
			{
				auto r = internalBuffer.getReadPointer(i, 0);
				auto w = destination.getWritePointer(i, offsetInDestination + numSamplesBeforeWrap);

				FloatVectorOperations::copy(w, r, numSamplesAfterWrap);
			}
		}

		readIndex = numSamplesAfterWrap;
	}
	else
	{
		for (int i = 0; i < numChannels; i++)
		{
			auto r = internalBuffer.getReadPointer(i, readIndex);
			auto w = destination.getWritePointer(i, offsetInDestination);

			FloatVectorOperations::copy(w, r, numSamples);
		}

		readIndex += numSamples;
	}

	const bool ok = numAvailable >= 0;
	jassert(ok);
	return ok;
}

bool CircularAudioSampleBuffer::writeMidiEvents(const MidiBuffer& source, int offsetInSource, int numSamples)
{
	const bool needsWrapping = midiWriteIndex + numSamples > size;

	if (source.isEmpty())
	{
		midiWriteIndex = (midiWriteIndex + numSamples) % size;
		return numAvailable <= size;
	}
	
	if (needsWrapping)
	{
		const int numSamplesBeforeWrap = size - midiWriteIndex;

		if (numSamplesBeforeWrap > 0)
		{
			internalMidiBuffer.clear(midiWriteIndex, numSamplesBeforeWrap);
			internalMidiBuffer.addEvents(source, offsetInSource, numSamplesBeforeWrap, midiWriteIndex);
		}

		const int numSamplesAfterWrap = numSamples - numSamplesBeforeWrap;
		const int offsetAfterWrap = offsetInSource + numSamplesBeforeWrap;

		if (numSamplesAfterWrap > 0)
		{
			internalMidiBuffer.clear(0, numSamplesAfterWrap);
			internalMidiBuffer.addEvents(source, offsetAfterWrap, numSamplesAfterWrap, -offsetAfterWrap);
		}

		midiWriteIndex = numSamplesAfterWrap;
	}
	else
	{
		internalMidiBuffer.clear(midiWriteIndex, numSamples);
		internalMidiBuffer.addEvents(source, offsetInSource, numSamples, midiWriteIndex);

		midiWriteIndex += numSamples;
	}

	const bool ok = numAvailable <= size;
	jassert(ok);
	return ok;
}

bool CircularAudioSampleBuffer::readMidiEvents(MidiBuffer& destination, int offsetInDestination, int numSamples)
{
	const bool needsWrapping = midiReadIndex + numSamples > size;

	jassert(destination.isEmpty());

	if (needsWrapping)
	{
		const int numSamplesBeforeWrap = size - midiReadIndex;
		const int numSamplesAfterWrap = numSamples - numSamplesBeforeWrap;
		const int offsetAfterWrap = offsetInDestination + numSamplesBeforeWrap;
		const int offsetBeforeWrap = offsetInDestination - midiReadIndex;

		if (numSamplesAfterWrap > 0)
		{
			destination.addEvents(internalMidiBuffer, 0, numSamplesAfterWrap, offsetAfterWrap);
			internalMidiBuffer.clear(0, numSamplesAfterWrap);
		}


		if (numSamplesBeforeWrap > 0)
		{
			destination.addEvents(internalMidiBuffer, midiReadIndex, numSamplesBeforeWrap, offsetBeforeWrap);
			internalMidiBuffer.clear(midiReadIndex, numSamplesBeforeWrap);
		}
		
		
		midiReadIndex = numSamplesAfterWrap;
	}
	else
	{
		destination.addEvents(internalMidiBuffer, midiReadIndex, numSamples, offsetInDestination - midiReadIndex);
		internalMidiBuffer.clear(midiReadIndex, numSamples);

		midiReadIndex += numSamples;
	}

	const bool ok = numAvailable >= 0;
	jassert(ok);
	return ok;
}

void DelayedRenderer::processWrapped(AudioSampleBuffer& buffer, MidiBuffer& midiMessages)
{
	// So FL Studio seems to violate the convention of not exceeding the buffer size set
	// in the prepareToPlay() callback
	auto maxBlockSize = jmin(mc->getMaximumBlockSize(), mc->getOriginalBufferSize());
#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
	auto* processor = mc->getAsAudioProcessor();
	const int outputs = jmin(processor->getTotalNumOutputChannels(), buffer.getNumChannels());
	maxBlockSize = jmin(maxBlockSize, processBuffer.getNumSamples());
	if (maxBlockSize <= 0 || buffer.getNumChannels() > HISE_NUM_PLUGIN_CHANNELS)
	{
		for (int c = 0; c < outputs; ++c)
			buffer.clear(c, 0, buffer.getNumSamples());
		midiMessages.clear();
		return;
	}
#endif
	
	if (buffer.getNumSamples() > maxBlockSize)
	{
		// We'll recursively call this method with a smaller buffer to stay within the
		// buffer size limits...

		int numChannels = buffer.getNumChannels();
		int numToDo = buffer.getNumSamples();

#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
		float* ptrs[HISE_NUM_PLUGIN_CHANNELS];
		auto& chunkMidi = chunkMidiBuffer;
#else
		auto ptrs = (float**)alloca(numChannels * sizeof(float*) * numChannels);
		auto& chunkMidi = delayedMidiBuffer;
#endif
		
		memcpy(ptrs, buffer.getArrayOfWritePointers(), sizeof(float*) * numChannels);

		int start = 0;

		while (numToDo > 0)
		{
            mc->setSampleOffsetWithinProcessBuffer(start);
            
			auto numThisTime = jmin(numToDo, maxBlockSize);

			AudioSampleBuffer chunk(ptrs, numChannels, numThisTime);
			
            auto thisOffset = start;
            
			chunkMidi.clear();
			chunkMidi.addEvents(midiMessages, thisOffset, numThisTime, -thisOffset);
			
#if HISE_MIDIFX_PLUGIN
            midiMessages.clear(thisOffset, numThisTime);
#endif

            
			start += numThisTime;
			numToDo -= numThisTime;

			for (int i = 0; i < numChannels; i++)
				ptrs[i] += numThisTime;

			processWrapped(chunk, chunkMidi);
            
#if HISE_MIDIFX_PLUGIN
            midiMessages.addEvents(chunkMidi, 0, numThisTime, thisOffset);
#endif
		}
        
        mc->setSampleOffsetWithinProcessBuffer(0);

		return;
	}
#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
	// JUCE supplies max(inputs, outputs) channels. Input-only channels may be read-only,
	// and output-only channels may contain garbage. Stage before any suspension or raster handling.
	const int samples = buffer.getNumSamples();
	AudioSampleBuffer block(processBuffer.getArrayOfWritePointers(), HISE_NUM_PLUGIN_CHANNELS, samples);
	block.clear();
#if FRONTEND_IS_PLUGIN || FORCE_INPUT_CHANNELS
	const int inputs = jmin(processor->getTotalNumInputChannels(), buffer.getNumChannels());
	for (int c = 0; c < inputs; ++c)
		block.copyFrom(c, 0, buffer, c, 0, samples);
#endif
	processInternalBlock(block, midiMessages);
	for (int c = 0; c < outputs; ++c)
		buffer.copyFrom(c, 0, block, c, 0, samples);
}

void DelayedRenderer::processInternalBlock(AudioSampleBuffer& buffer, MidiBuffer& midiMessages)
{
#endif
	if (buffer.getNumSamples() % HISE_EVENT_RASTER != 0 || numLeftOvers != 0)
	{
#if FRONTEND_IS_PLUGIN
		jassertfalse;
		buffer.clear();
#else

		int numSamplesToCalculate = buffer.getNumSamples() - numLeftOvers;

		if (numSamplesToCalculate <= 0)
		{
			if (!midiMessages.isEmpty())
			{
				// We need to save the messages for the next block so that
				// they don't get dropped (FL Studio yay...)
				lastBlockSizeForShortBuffer = buffer.getNumSamples();
				MidiBuffer::Iterator it(midiMessages);

				MidiMessage m;
				int pos;

				while (it.getNextEvent(m, pos))
					shortBuffer.addEvent(m, pos);
			}

			// we need to calculate less samples than we have already available, so we can just return
			// the samples and skip the process for this buffer
			int numToCopy = buffer.getNumSamples();

			for (int c = 0; c < buffer.getNumChannels(); c++)
			{
				leftOverChannels[c] = leftOverData + c * HISE_EVENT_RASTER;

				for (int i = 0; i < numLeftOvers; i++)
				{
					if (i < numToCopy)
					{
						// Copy the sample to the buffer
						buffer.setSample(c, i, leftOverChannels[c][i]);
					}
					else
					{
						// shift the sample data in the left over buffer to the left by numCopy samples
						leftOverChannels[c][i - numToCopy] = leftOverChannels[c][i];
					}
				}
			}

			numLeftOvers -= numToCopy;
			return;
		}
		
		// use a temp buffer and pad to the event raster size...
		auto oddSampleAmount = numSamplesToCalculate % HISE_EVENT_RASTER;
		auto thisLeftOver = (HISE_EVENT_RASTER - oddSampleAmount) % HISE_EVENT_RASTER;

		int paddedBufferSize = (numSamplesToCalculate + thisLeftOver);
		int numToCopy = jmin(paddedBufferSize, buffer.getNumSamples());

#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
		jassert(paddedBufferSize <= b1.getNumSamples());
		float* ptrs[HISE_NUM_PLUGIN_CHANNELS];
		for (int i = 0; i < buffer.getNumChannels(); ++i)
		{
			leftOverChannels[i] = leftOverData + i * HISE_EVENT_RASTER;
			ptrs[i] = b1.getWritePointer(i);
			FloatVectorOperations::clear(ptrs[i], paddedBufferSize);
			FloatVectorOperations::copy(ptrs[i], buffer.getReadPointer(i), numToCopy);
		}
#else
		auto data = (float*)alloca(sizeof(float) * buffer.getNumChannels() * paddedBufferSize);

        FloatVectorOperations::clear(data, buffer.getNumChannels() * paddedBufferSize);
        
		float* ptrs[HISE_NUM_PLUGIN_CHANNELS];

		for (int i = 0; i < buffer.getNumChannels(); i++)
		{
			leftOverChannels[i] = leftOverData + i * HISE_EVENT_RASTER;

			ptrs[i] = data + i * paddedBufferSize;

			FloatVectorOperations::copy(ptrs[i], buffer.getReadPointer(i), numToCopy);

			if(thisLeftOver > 0 && (numToCopy + thisLeftOver) < paddedBufferSize)
				FloatVectorOperations::clear(ptrs[i] + numToCopy, thisLeftOver);
		}

#endif
		if (paddedBufferSize > 0)
		{
			auto lastTimestamp = (int)midiMessages.getLastEventTime();

            ignoreUnused(lastTimestamp);
			jassert(lastTimestamp < buffer.getNumSamples());

			AudioSampleBuffer tempBuffer(ptrs, buffer.getNumChannels(), paddedBufferSize);

			if (lastTimestamp > numSamplesToCalculate || !shortBuffer.isEmpty())
			{
				MidiBuffer::Iterator it(midiMessages);

				delayedMidiBuffer.clear();

				MidiMessage m;
				int pos;

				for (auto& e : shortBuffer)
					delayedMidiBuffer.addEvent(e.toMidiMesage(), e.getTimeStamp());

				while (it.getNextEvent(m, pos))
				{
					delayedMidiBuffer.addEvent(m, jmin(pos + lastBlockSizeForShortBuffer, numSamplesToCalculate));
				}

				delayedMidiBuffer.swapWith(midiMessages);

				shortBuffer.clear();
				lastBlockSizeForShortBuffer = 0;
			}

			mc->setMaxEventTimestamp(numSamplesToCalculate);
			mc->processBlockCommon(tempBuffer, midiMessages);
			mc->setMaxEventTimestamp(0);
		}

		for (int i = 0; i < buffer.getNumChannels(); i++)
		{
			if (numLeftOvers != 0)
				FloatVectorOperations::copy(buffer.getWritePointer(i), leftOverChannels[i], numLeftOvers);

			if(numSamplesToCalculate > 0)
				FloatVectorOperations::copy(buffer.getWritePointer(i, numLeftOvers), ptrs[i], numSamplesToCalculate);

			if(thisLeftOver != 0)
				FloatVectorOperations::copy(leftOverChannels[i], ptrs[i] + numSamplesToCalculate, thisLeftOver);
		}

		numLeftOvers = thisLeftOver;
#endif
	}
	else
	{
		if(!shortBuffer.isEmpty())
		{
			MidiBuffer::Iterator it(midiMessages);

			delayedMidiBuffer.clear();

			MidiMessage m;
			int pos;

			for (auto& e : shortBuffer)
				delayedMidiBuffer.addEvent(e.toMidiMesage(), e.getTimeStamp());

			while (it.getNextEvent(m, pos))
				delayedMidiBuffer.addEvent(m, jmin(pos + lastBlockSizeForShortBuffer, buffer.getNumSamples()));

			delayedMidiBuffer.swapWith(midiMessages);

			shortBuffer.clear();
			lastBlockSizeForShortBuffer = 0;
		}

		mc->processBlockCommon(buffer, midiMessages);
	}
}

void DelayedRenderer::prepareToPlayWrapped(double sampleRate, int samplesPerBlock)
{
	illegalBufferSize = !(samplesPerBlock % HISE_EVENT_RASTER == 0);

#if HISE_COMPLAIN_ABOUT_ILLEGAL_BUFFER_SIZE
	if (illegalBufferSize)
		mc->sendOverlayMessage(OverlayMessageBroadcaster::IllegalBufferSize);
#endif

    if(samplesPerBlock % HISE_EVENT_RASTER != 0)
        samplesPerBlock += HISE_EVENT_RASTER - (samplesPerBlock % HISE_EVENT_RASTER);

#if HISE_USE_CUSTOM_CHANNEL_LAYOUTS && USE_FRONTEND
	const int capacity = jmax(0, jmin(samplesPerBlock, mc->getMaximumBlockSize()));
	processBuffer.setSize(HISE_NUM_PLUGIN_CHANNELS, capacity);
#if !FRONTEND_IS_PLUGIN
	b1.setSize(HISE_NUM_PLUGIN_CHANNELS, capacity + HISE_EVENT_RASTER);
#endif
	chunkMidiBuffer.ensureSize(16384);
	delayedMidiBuffer.ensureSize(16384);
	numLeftOvers = 0;
	shortBuffer.clear();
	lastBlockSizeForShortBuffer = 0;
#endif
	mc->prepareToPlay(sampleRate, jmin(samplesPerBlock, mc->getMaximumBlockSize()));
}

AudioRendererBase::AudioRendererBase(MainController* mc):
	Thread("AudioExportThread"),
	ControlledObject(mc)
{}

AudioRendererBase::~AudioRendererBase()
{
	stopThread(1000);
	cleanup();
}

void AudioRendererBase::initAfterFillingEventBuffer()
{
	if (!eventBuffers.isEmpty() && !eventBuffers.getLast()->isEmpty())
	{
		if ((bufferSize = getMainController()->getMainSynthChain()->getLargestBlockSize()) != 0)
		{
			auto numSamplesTill80Ms = getMainController()->getMainSynthChain()->getSampleRate() * 0.08;
			auto numBuffersTill80Ms = roundToInt(numSamplesTill80Ms / (double)bufferSize);

			thisNumThrowAway = jlimit(12, NumThrowAwayBuffers, numBuffersTill80Ms);

			auto& lb = *eventBuffers.getLast();
			numSamplesToRender = (int)lb.getEvent(lb.getNumUsed() - 1).getTimeStamp();

			// we'll trim it later
			numActualSamples = numSamplesToRender;

			auto leftOver = numSamplesToRender % bufferSize;

			if (leftOver != 0)
			{
				// pad to blocksize
				numSamplesToRender += (bufferSize - leftOver);
			}

			numChannelsToRender = getMainController()->getMainSynthChain()->getMatrix().getNumSourceChannels();

			for(auto events: eventBuffers)
			{
				//events->subtractFromTimeStamps(-bufferSize * thisNumThrowAway);
				events->alignEventsToRaster<HISE_EVENT_RASTER>(numSamplesToRender);
			}
			
			for (int i = 0; i < numChannelsToRender; i++)
				channels.add(new VariantBuffer(numSamplesToRender));

			ThreadStarters::startHigh(this);

		}
	}
}

void AudioRendererBase::cleanup()
{
	getMainController()->getKillStateHandler().setCurrentExportThread(nullptr);
	channels.clear();
	memset(splitData, 0, sizeof(float*) * NUM_MAX_CHANNELS);
	eventBuffers.clear();
}

void AudioRendererBase::run()
{
	if (!renderAudio())
	{
		cleanup();
		return;
	}
		
	callUpdateCallback(true, 1.0);
	cleanup();
}

bool AudioRendererBase::renderAudio()
{
	// Stop all clocks...
	getMainController()->getMasterClock().changeState(0, true, false);
	getMainController()->getMasterClock().changeState(0, false, false);
        
	SuspendHelpers::ScopedTicket st(getMainController());

	callUpdateCallback(false, 0.0);
		
	while (getMainController()->getKillStateHandler().isAudioRunning())
	{
		if (threadShouldExit())
			return false;

		Thread::wait(400);
	}

	jassert(!getMainController()->getKillStateHandler().isAudioRunning());

	getMainController()->getKillStateHandler().setCurrentExportThread(getCurrentThreadId());
	
	dynamic_cast<AudioProcessor*>(getMainController())->setNonRealtime(true);
	getMainController()->getSampleManager().handleNonRealtimeState();

	if(sendArtificialTransportMessages)
		getMainController()->sendArtificialTransportMessage(true);

	{
		LockHelpers::SafeLock sl(getMainController(), LockHelpers::Type::AudioLock);

		int numTodo = numSamplesToRender;
		int pos = 0;

		int numThrowAway = thisNumThrowAway;

		AudioSampleBuffer nirvana(numChannelsToRender, bufferSize);

		auto startTime = Time::getMillisecondCounter();

		while (numTodo > 0)
		{
			if (threadShouldExit())
				return false;

			int numThisTime = jmin<int>(bufferSize, numTodo);

			AudioSampleBuffer ab = getChunk(pos, numThisTime);
			MidiBuffer mb;

			if(numThrowAway == 0)
			{
				HiseEventBuffer thisBuffer;

				for(auto events: eventBuffers)
					events->moveEventsBelow(thisBuffer, pos + numThisTime);

				thisBuffer.subtractFromTimeStamps(pos);

				for (const auto& e : thisBuffer)
					mb.addEvent(e.toMidiMesage(), e.getTimeStamp());
			}
			else
			{
				nirvana.clear();
			}

			auto& bufferToUse = numThrowAway > 0 ? nirvana : ab;

			// call this directly to avoid messing with the logic that copes with
			// weird buffer lenghts (this is not multithread-safe like the internal audio rendering)...
			getMainController()->processBlockCommon(bufferToUse, mb);
			
			if (numThrowAway > 0)
			{
				--numThrowAway;

				//for(auto events: eventBuffers)
				//	events->subtractFromTimeStamps(numThisTime);
			}
			else
			{
				pos += numThisTime;
				numTodo -= numThisTime;
			}

			auto now = Time::getMillisecondCounter();

			if (!skipCallbacks || (now - startTime > 90))
			{
				auto p = (double)numTodo / (double)numSamplesToRender;
				callUpdateCallback(false, 1.0 - p);
				startTime = now;
				Thread::wait(skipCallbacks ? 60 : 5);
			}
		}

		MidiBuffer emptyBuffer;

		for (int i = 0; i < 50; i++)
		{
			dynamic_cast<AudioProcessor*>(getMainController())->processBlock(nirvana, emptyBuffer);
		}
	}

	for (int i = 0; i < numChannelsToRender; i++)
	{
		VariantBuffer* b = channels[i].get();
		b->size = numActualSamples;
	}

	if(sendArtificialTransportMessages)
		getMainController()->sendArtificialTransportMessage(false);

	getMainController()->getKillStateHandler().setCurrentExportThread(nullptr);
	dynamic_cast<AudioProcessor*>(getMainController())->setNonRealtime(false);
	getMainController()->getSampleManager().handleNonRealtimeState();
	return true;
}

AudioSampleBuffer AudioRendererBase::getChunk(int startSample, int numSamples)
{
	for (int i = 0; i < numChannelsToRender; i++)
		splitData[i] = channels[i]->buffer.getWritePointer(0, startSample);

	jassert(isPositiveAndBelow(startSample + numSamples, numSamplesToRender + 1));

	return AudioSampleBuffer(splitData, numChannelsToRender, numSamples);
}


OverlayMessageBroadcaster::Listener::~Listener()
{
	masterReference.clear();
}

OverlayMessageBroadcaster::OverlayMessageBroadcaster():
	internalUpdater(this)
{

}

OverlayMessageBroadcaster::~OverlayMessageBroadcaster()
{}

void OverlayMessageBroadcaster::addOverlayListener(Listener* listener)
{
	listeners.addIfNotAlreadyThere(listener);
}

void OverlayMessageBroadcaster::removeOverlayListener(Listener* listener)
{
	listeners.removeAllInstancesOf(listener);
}

bool OverlayMessageBroadcaster::isUsingDefaultOverlay() const
{ return useDefaultOverlay; }

void OverlayMessageBroadcaster::setUseDefaultOverlay(bool shouldUseOverlay)
{
	useDefaultOverlay = shouldUseOverlay;
}

OverlayMessageBroadcaster::InternalAsyncUpdater::InternalAsyncUpdater(OverlayMessageBroadcaster* parent_): parent(parent_)
{}

void OverlayMessageBroadcaster::InternalAsyncUpdater::handleAsyncUpdate()
{
	ScopedLock sl(parent->listeners.getLock());

	for (int i = 0; i < parent->listeners.size(); i++)
	{
		if (parent->listeners[i].get() != nullptr)
		{
			parent->listeners[i]->overlayMessageSent(parent->currentState, parent->customMessage);
		}
		else
		{
			parent->listeners.remove(i--);
		}
	}
}

void OverlayMessageBroadcaster::sendOverlayMessage(int newState, const String& newCustomMessage/*=String()*/)
{
	if (currentState == DeactiveOverlay::State::CriticalCustomErrorMessage)
		return;

#if USE_BACKEND

	

	// Just print it on the console
	Logger::getCurrentLogger()->writeToLog("!" + newCustomMessage);
#endif

	currentState = newState;
	customMessage = newCustomMessage;

	internalUpdater.triggerAsyncUpdate();
}

String OverlayMessageBroadcaster::getOverlayTextMessage(State s) const
{
	switch (s)
	{
	case AppDataDirectoryNotFound:
		return "The application directory is not found. (The installation seems to be broken. Please reinstall this software.)";
		break;
	case IllegalBufferSize:
	{
		String s;
		s << "The audio buffer size should be a multiple of " << String(HISE_EVENT_RASTER) << ". Please adjust your audio settings";
		return s;
	}
	case SamplesNotFound:
		return "The sample directory could not be located. \nClick below to choose the sample folder.";
		break;
	case SamplesNotInstalled:
#if HISE_SAMPLE_DIALOG_SHOW_INSTALL_BUTTON && HISE_SAMPLE_DIALOG_SHOW_LOCATE_BUTTON
		return "Please click below to install the samples from the downloaded archive or point to the location where you've already installed the samples.";
#elif HISE_SAMPLE_DIALOG_SHOW_INSTALL_BUTTON
		return "Please click below to install the samples from the downloaded archive.";
#elif HISE_SAMPLE_DIALOG_SHOW_LOCATE_BUTTON
		return "Please click below to point to the location where you've already installed the samples.";
#else
		return "This should never show :)";
		jassertfalse;
#endif

		break;
#if HISE_INCLUDE_UNLOCKER_OVERLAY
	case LicenseNotFound:
	{
#if USE_COPY_PROTECTION
#if HISE_ALLOW_OFFLINE_ACTIVATION
		return "This computer is not registered.\nClick below to authenticate this machine using either online authorization or by loading a license key.";
#else
		return "This computer is not registered.";
#endif
#else
		return "";
#endif
	}
	case ProductNotMatching:
		return "The license key is invalid (wrong plugin name / version).\nClick below to locate the correct license key for this plugin / version";
		break;
	case MachineNumbersNotMatching:
		return "The machine ID is invalid / not matching.\nThis might be caused by a major OS / or system hardware update which change the identification of this computer.\nIn order to solve the issue, just repeat the activation process again to register this system with the new specifications.";
		break;
	case UserNameNotMatching:
		return "The user name is invalid.\nThis means usually a corrupt or rogued license key file. Please contact support to get a new license key.";
		break;
	case EmailNotMatching:
		return "The email name is invalid.\nThis means usually a corrupt or rogued license key file. Please contact support to get a new license key.";
		break;
	case LicenseInvalid:
	{
#if USE_COPY_PROTECTION && !USE_SCRIPT_COPY_PROTECTION
		auto ul = &dynamic_cast<const FrontendProcessor*>(this)->unlocker;
		return ul->getProductErrorMessage();
#else
		return "";
#endif
	}
	case LicenseExpired:
	{
#if USE_COPY_PROTECTION
		return "The license key is expired. Press OK to reauthenticate (you'll need to be online for this)";
#else
		return "";
#endif
	}
#endif
	case State::CustomErrorMessage:
	case State::CriticalCustomErrorMessage:
	case State::CustomInformation:
	case State::numReasons:
		jassertfalse;
		break;
	default:
		break;
	}

	return String();
}

ScopedSoftBypassDisabler::ScopedSoftBypassDisabler(MainController* mc) :
	ControlledObject(mc)
{
	previousState = mc->shouldUseSoftBypassRamps();
	mc->setAllowSoftBypassRamps(false);
}

ScopedSoftBypassDisabler::~ScopedSoftBypassDisabler()
{
	getMainController()->setAllowSoftBypassRamps(previousState);
}

#if HI_RUN_UNIT_TESTS
struct AutomationContainerTest: public UnitTest
{
	AutomationContainerTest():
	  UnitTest("Testing MIDI automation container")
	{}

    using TestContainer = MidiControllerAutomationHandler::Container<int>;
	using Key = MidiControllerAutomationHandler::Key;

	void runTest() override
	{
		beginTest("testing iterator");

		{
			TestContainer c;

			c[{ -1, 0 }].push_back(1);
			c[{ -1, 0 }].push_back(2);
			c[{ -1, 2 }].push_back(3);
			c[{ 0, 2 }].push_back(4);
			
			expectEquals(c.createIterator(true).getNumItems(), 3, "justOmni iterator doesn't work");
			expectEquals(c.createIterator(false).getNumItems(), 4, "!justOmni iterator doesn't work");

			int sumOmni = 0;
			int sum = 0;

			auto iterOmni = c.createIterator(true);
			auto iter = c.createIterator(false);

			int x;

			while(iterOmni.next(&x))
				sumOmni += x;

			while(iter.next(&x))
				sum += x;

			expectEquals(sumOmni, 1 + 2 + 3);
			expectEquals(sum, 1 + 2 + 3 + 4);

			expect(c.createIterator(true).perform(2, [](int& x)
			{
				x = 90;
				return true;
			}), "perform doesn't find the element");

			expect(c.createIterator(true).perform(3, [](int& x){ return true; }) == false, "perform at onlyOmni catches filtered values");

			expectEquals(c[{ -1, 2}][0], 90, "perform doesn't work");

			expectEquals(c.createIterator(true).getDataFromIndex(2), 90, "getDataFromIndex doesn't work");
		}

		beginTest("Key Validity Checks");

        {
            Key defaultKey;
            expect(defaultKey.isInvalid());
            expect(!defaultKey.isValid());
            expect(!defaultKey.isOmni());
        }

        {
            Key validKey(1, 64);
            expect(validKey.isValid());
            expect(!validKey.isOmni());
        }

        {
            Key omniKey;
            omniKey.channel = -1;
            omniKey.ccNumber = 10;
            expect(omniKey.isValid());
            expect(omniKey.isOmni());
        }

        beginTest("Key Matching Logic");

        {
            Key a(1, 10);
            Key b(1, 10);
            Key c(2, 10);
            Key omni(-1, 10);

            expect(a.matchesOtherKey(b));
            expect(a.matchesOtherKey(omni));
            expect(omni.matchesOtherKey(c));
            expect(!a.matchesOtherKey(Key(1, 11)));
        }

        beginTest("Container insert and access");

        {
            MidiControllerAutomationHandler::Container<int> container;

            Key k1(2, 30);
            container[k1].push_back(42);
            container[k1].push_back(7);

            expectEquals((int)container[k1].size(), 2);
            expectEquals(container[k1][0], 42);
            expectEquals(container[k1][1], 7);
        }

        beginTest("Container::Iterator - justOmni = false");

        {
            MidiControllerAutomationHandler::Container<int> container;

            container[Key(0, 1)].push_back(100);
            container[Key(0, 2)].push_back(200);
            container[Key(1, 1)].push_back(300);

            auto it = container.createIterator(false);
            int value;
            int sum = 0;

            while (it.next(&value))
                sum += value;

            expectEquals(sum, 100 + 200 + 300);
            expectEquals(it.getNumItems(), 3);
        }

        beginTest("Container::Iterator - justOmni = true");

        {
            MidiControllerAutomationHandler::Container<int> container;

            container[Key(-1, 0)].push_back(999);
            container[Key(-1, 1)].push_back(888);

            auto it = container.createIterator(true);
            int count = 0;
            int value;

            while (it.next(&value))
                count++;

            expectEquals(count, 2);
        }

        beginTest("Container::Iterator - erase and getDataFromIndex");

        {
            MidiControllerAutomationHandler::Container<int> container;
            Key k(0, 10);
            container[k].push_back(1);
            container[k].push_back(2);
            container[k].push_back(3);

            auto it = container.createIterator(false);
            it.next(); // 1
            it.next(); // 2
            it.eraseCurrentElement(); // Remove 2
            it.next(); // 3

            auto it2 = container.createIterator(false);
            int val;
            it2.next(&val);
            expectEquals(val, 1);
            it2.next(&val);
            expectEquals(val, 3);

            expectEquals(it2.getDataFromIndex(1), 3);
        }

        beginTest("Container::Iterator - perform()");

        {
            MidiControllerAutomationHandler::Container<juce::String> container;
            container[Key(0, 1)].push_back("One");
            container[Key(0, 1)].push_back("Two");

            auto it = container.createIterator(false);

            bool called = it.perform(1, [](juce::String& str)
            {
                return str == "Two";
            });

            expect(called);
        }

        beginTest("Container::clear()");

        {
            MidiControllerAutomationHandler::Container<float> container;
            container[Key(1, 10)].push_back(3.14f);
            container[Key(-1, 5)].push_back(2.71f);

            container.clear();

            int total = 0;
            auto it = container.createIterator(false);
            float dummy;
            while (it.next(&dummy))
                total++;

            expectEquals(total, 0);
        }

		beginTest("Iterator::next()");

        {
            MidiControllerAutomationHandler::Container<int> container;
            Key k(0, 0);
            container[k].push_back(10);
            container[k].push_back(20);

            auto it = container.createIterator(false);
            int val;
            expect(it.next(&val));
            expectEquals(val, 10);
            expect(it.next(&val));
            expectEquals(val, 20);
            expect(!it.next()); // No more elements
        }

        beginTest("Iterator::getCurrentKey() and getPositionInVector()");

        {
            MidiControllerAutomationHandler::Container<int> container;
            Key k(1, 2);
            container[k].push_back(42);

            auto it = container.createIterator(false);
            it.next();

            Key current = it.getCurrentKey();
            expectEquals((int)current.channel, 1);
            expectEquals((int)current.ccNumber, 2);
            expectEquals(it.getPositionInVector(), 0);
        }

        beginTest("Iterator::eraseCurrentElement()");

        {
            MidiControllerAutomationHandler::Container<int> container;
            Key k(0, 1);
            container[k] = { 1, 2, 3 };

            auto it = container.createIterator(false);
            it.next(); // 1
            it.next(); // 2
            it.eraseCurrentElement(); // remove 2
            it.next(); // 3

            auto vec = container[k];
            expectEquals((int)vec.size(), 2);
            expectEquals(vec[0], 1);
            expectEquals(vec[1], 3);
        }

        beginTest("Iterator::getNumItems()");

        {
            MidiControllerAutomationHandler::Container<int> container;
            container[Key(0, 0)].push_back(1);
            container[Key(0, 1)].push_back(2);
            container[Key(1, 0)].push_back(3);

            auto it = container.createIterator(false);
            expectEquals(it.getNumItems(), 3);

            auto itOmni = container.createIterator(true);
            expectEquals(itOmni.getNumItems(), 0); // No omni keys added
        }

        beginTest("Iterator::getIndexForKey()");

        {
            MidiControllerAutomationHandler::Container<int> container;
            Key k1(1, 1);
            Key k2(2, 2);
            Key k3(3, 3);

            container[k1].push_back(10);
            container[k2].push_back(20);
            container[k3].push_back(30);

            auto it = container.createIterator(false);

            expectEquals(it.getIndexForKey(k1), 0);
            expectEquals(it.getIndexForKey(k2), 1);
            expectEquals(it.getIndexForKey(k3), 2);
            expectEquals(it.getIndexForKey(Key(9, 9)), -1); // Not present
        }

        beginTest("Iterator::perform()");

        {
            MidiControllerAutomationHandler::Container<juce::String> container;
            container[Key(0, 0)].push_back("Hello");
            container[Key(1, 1)].push_back("World");

            auto it = container.createIterator(false);

            bool found = it.perform(1, [](juce::String& str)
            {
                return str == "World";
            });

            expect(found);

            bool notFound = it.perform(10, [](juce::String&){ return true; });
            expect(!notFound);
        }

        beginTest("Iterator::getDataFromIndex()");

        {
            MidiControllerAutomationHandler::Container<juce::String> container;
            container[Key(0, 0)] = { "A", "B" };
            container[Key(1, 0)] = { "C" };

            auto it = container.createIterator(false);

            expectEquals(it.getDataFromIndex(0), juce::String("A"));
            expectEquals(it.getDataFromIndex(1), juce::String("B"));
            expectEquals(it.getDataFromIndex(2), juce::String("C"));
            expectEquals(it.getDataFromIndex(3), juce::String()); // Returns default
        }

	}
};

static AutomationContainerTest autoTest;
#endif

} // namespace hise
