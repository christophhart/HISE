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


#if !JUCE_ARM
#include "xmmintrin.h"
#endif

#if !HISE_INCLUDE_XSIMD
#include "../hi_neural/RTNeural/modules/xsimd/xsimd.hpp"
#endif


namespace hise {
using namespace juce;


SafeChangeBroadcaster::~SafeChangeBroadcaster()
{
	dispatcher.cancelPendingUpdate();
}

void SafeChangeBroadcaster::sendSynchronousChangeMessage()
{
	if (MessageManager::getInstance()->isThisTheMessageThread() || MessageManager::getInstance()->currentThreadHasLockedMessageManager())
	{
		ScopedLock sl(listeners.getLock());

		for (int i = 0; i < listeners.size(); i++)
		{
			if (listeners[i].get() != nullptr)
			{
				listeners[i]->changeListenerCallback(this);
			}
			else
			{
				// Ooops, you called an deleted listener. 
				// Normally, it would crash now, but since this is really lame, this class only throws an assert!
				jassertfalse;

				listeners.remove(i--);
			}
		}
	}
	else
	{
		sendChangeMessage();
	}


}

void SafeChangeBroadcaster::addChangeListener(SafeChangeListener *listener)
{
	ScopedLock sl(listeners.getLock());

	listeners.addIfNotAlreadyThere(listener);

	addPooledChangeListener(listener);
}

void SafeChangeBroadcaster::removeChangeListener(SafeChangeListener *listener)
{
	ScopedLock sl(listeners.getLock());

	listeners.removeAllInstancesOf(listener);

	removePooledChangeListener(listener);
}

void SafeChangeBroadcaster::removeAllChangeListeners()
{
	dispatcher.cancelPendingUpdate();

	ScopedLock sl(listeners.getLock());

	listeners.clear();
}

void SafeChangeBroadcaster::sendChangeMessage(const String &/*identifier*/ /*= String()*/)
{
	IF_NOT_HEADLESS(dispatcher.triggerAsyncUpdate());
}

void SafeChangeBroadcaster::sendAllocationFreeChangeMessage()
{
	jassert(isHandlerInitialised());
	sendPooledChangeMessage();
}

void SafeChangeBroadcaster::enablePooledUpdate(PooledUIUpdater* updater)
{
	setHandler(updater);
}


CopyPasteTarget::HandlerFunction* CopyPasteTarget::handlerFunction = nullptr;

CopyPasteTargetHandler* CopyPasteTarget::HandlerFunction::getHandler(Component* c)
{
	return f(c);
}

CopyPasteTarget::CopyPasteTarget(): isSelected(false)
{}

CopyPasteTarget::~CopyPasteTarget()
{
	masterReference.clear();
}

bool CopyPasteTarget::isSelectedForCopyAndPaste()
{ return isSelected; }

CopyPasteTargetHandler* CopyPasteTarget::getNothing(Component*)
{ return nullptr; }

void CopyPasteTarget::grabCopyAndPasteFocus()
{
	Component *thisAsComponent = dynamic_cast<Component*>(this);

	if (handlerFunction != nullptr && thisAsComponent)
	{
		CopyPasteTargetHandler *handler = handlerFunction->getHandler(thisAsComponent);

		if (handler != nullptr)
		{
			handler->setCopyPasteTarget(this);
			isSelected = true;
			thisAsComponent->repaint();
		}
	}
}


void CopyPasteTarget::dismissCopyAndPasteFocus()
{
	Component *thisAsComponent = dynamic_cast<Component*>(this);

	if (handlerFunction != nullptr && thisAsComponent)
	{
		CopyPasteTargetHandler *handler = handlerFunction->getHandler(thisAsComponent);

		if (handler != nullptr && isSelected)
		{
			handler->setCopyPasteTarget(nullptr);
			isSelected = false;
			thisAsComponent->repaint();
		}
	}
	else
	{
		// You can only use components as CopyAndPasteTargets!
		jassertfalse;
	}
}


void CopyPasteTarget::paintOutlineIfSelected(Graphics &g)
{
	if (isSelected)
	{
		Component *thisAsComponent = dynamic_cast<Component*>(this);

		if (thisAsComponent != nullptr)
		{
			Rectangle<float> bounds = Rectangle<float>((float)thisAsComponent->getLocalBounds().getX(),
				(float)thisAsComponent->getLocalBounds().getY(),
				(float)thisAsComponent->getLocalBounds().getWidth(),
				(float)thisAsComponent->getLocalBounds().getHeight());



			Colour outlineColour = Colour(SIGNAL_COLOUR).withAlpha(0.3f);

			g.setColour(outlineColour);

			g.drawRect(bounds, 1.0f);

		}
		else jassertfalse;
	}
}

void CopyPasteTarget::deselect()
{
	isSelected = false;
	dynamic_cast<Component*>(this)->repaint();
}


void CopyPasteTarget::setHandlerFunction(HandlerFunction* f)
{
	handlerFunction = f;
}

Array<Range<int>> RegexFunctions::findRangesThatMatchWildcard(const String &regexWildCard, const String &stringToTest)
{
    Array<Range<int>> matches;
    
    int pos = 0;
    
    String remainingText = stringToTest;
    StringArray m = getFirstMatch(regexWildCard, remainingText);

    
    
    while (m.size() != 0 && m[0].length() != 0)
    {
        auto thisPos = remainingText.indexOf(m[0]);
        
        matches.add({pos + thisPos, pos + thisPos + m[0].length() });
        
        
        remainingText = remainingText.fromFirstOccurrenceOf(m[0], false, false);
        pos = matches.getLast().getEnd();
        
        m = getFirstMatch(regexWildCard, remainingText);
    }

    return matches;
}

Array<StringArray> RegexFunctions::findSubstringsThatMatchWildcard(const String &regexWildCard, const String &stringToTest)
{
	Array<StringArray> matches;
	String remainingText = stringToTest;
	StringArray m = getFirstMatch(regexWildCard, remainingText);

	while (m.size() != 0 && m[0].length() != 0)
	{
		remainingText = remainingText.fromFirstOccurrenceOf(m[0], false, false);
		matches.add(m);
		m = getFirstMatch(regexWildCard, remainingText);
	}

	return matches;
}

StringArray RegexFunctions::search(const String& wildcard, const String &stringToTest, int indexInMatch/*=0*/)
{
#if TRAVIS_CI
	return StringArray(); // Travis CI seems to have a problem with libc++...
#else
	try
	{
		StringArray searchResults;

		std::regex includeRegex(wildcard.toStdString());
		std::string xAsStd = stringToTest.toStdString();
		std::sregex_iterator it(xAsStd.begin(), xAsStd.end(), includeRegex);
		std::sregex_iterator it_end;

		while (it != it_end)
		{
			std::smatch result = *it;

			StringArray matches;
			for (auto x : result)
			{
				matches.add(String(x));
			}

			if (indexInMatch < matches.size()) searchResults.add(matches[indexInMatch]);

			++it;
		}

		return searchResults;
	}
	catch (std::regex_error e)
	{
		DBG(e.what());
		return StringArray();
	}
#endif
}

StringArray RegexFunctions::getFirstMatch(const String &wildcard, const String &stringToTest)
{
#if TRAVIS_CI
	return StringArray(); // Travis CI seems to have a problem with libc++...
#else

	try
	{
		std::regex reg(wildcard.toStdString());
		std::string s(stringToTest.toStdString());
		std::smatch match;


		if (std::regex_search(s, match, reg))
		{
			StringArray sa;

			for (auto x : match)
			{
				sa.add(String(x));
			}

			return sa;
		}

		return StringArray();
	}
	catch (std::regex_error e)
	{
        jassertfalse;
		DBG(e.what());
		return StringArray();
	}
#endif
}

ComplexDataUIBase::SourceListener::~SourceListener()
{}

ComplexDataUIBase::EditorBase::~EditorBase()
{}

void ComplexDataUIBase::EditorBase::setSpecialLookAndFeel(LookAndFeel* l, bool shouldOwn)
{
	laf = l;

	if (shouldOwn)
		ownedLaf = l;

	if (auto asComponent = dynamic_cast<Component*>(this))
		asComponent->setLookAndFeel(l);
}




void ComplexDataUIBase::SourceWatcher::setNewSource(ComplexDataUIBase* newSource)
{
	if (newSource != currentSource)
	{
		for (auto l : listeners)
		{
			if (l != nullptr)
				l->sourceHasChanged(currentSource, newSource);
		}

		currentSource = newSource;
	}
}

void ComplexDataUIBase::SourceWatcher::addSourceListener(SourceListener* l)
{
	listeners.addIfNotAlreadyThere(l);
}

void ComplexDataUIBase::SourceWatcher::removeSourceListener(SourceListener* l)
{
	listeners.removeAllInstancesOf(l);
}

ComplexDataUIBase::~ComplexDataUIBase()
{}

void ComplexDataUIBase::setGlobalUIUpdater(PooledUIUpdater* updater)
{
	internalUpdater.setUpdater(updater);
}

void ComplexDataUIBase::sendDisplayIndexMessage(float n)
{
	internalUpdater.sendDisplayChangeMessage(n, sendNotificationAsync);
}

ComplexDataUIUpdaterBase& ComplexDataUIBase::getUpdater()
{ return internalUpdater; }

const ComplexDataUIUpdaterBase& ComplexDataUIBase::getUpdater() const
{ return internalUpdater; }

void ComplexDataUIBase::setUndoManager(UndoManager* managerToUse)
{
	undoManager = managerToUse;
}

UndoManager* ComplexDataUIBase::getUndoManager(bool useUndoManager)
{ return useUndoManager ? undoManager : nullptr; }

hise::SimpleReadWriteLock& ComplexDataUIBase::getDataLock() const
{ return dataLock; }

bool FuzzySearcher::fitsSearch(const String &searchTerm, const String &stringToMatch, double fuzzyness)
{
	if (stringToMatch.contains(searchTerm))
	{
		return true;
	}

	// Calculate the Levenshtein-distance:
	int levenshteinDistance = getLevenshteinDistance(searchTerm, stringToMatch);

	// Length of the longer string:
	int length = jmax<int>(searchTerm.length(), stringToMatch.length());

	// Calculate the score:
	double score = 1.0 - (double)levenshteinDistance / length;

	// Match?
	return score > fuzzyness;
}

void FuzzySearcher::search(void *outputArray, bool useIndexes, const String &word, const StringArray &wordList, double fuzzyness = 0.4)
{

	StringArray foundWords = StringArray();

	for (int i = 0; i < wordList.size(); i++)
	{
		String thisWord = wordList[i].toLowerCase();
		thisWord = thisWord.removeCharacters("()`[]*_-` ").substring(0, 32);

		String searchWord = word.toLowerCase();
		searchWord = searchWord.removeCharacters("()`[]*_-` ");

		const bool success = fitsSearch(searchWord, thisWord, fuzzyness);

		if (success)
		{
			if (useIndexes)
				static_cast<Array<int>*>(outputArray)->add(i);
			else
				static_cast<Array<String>*>(outputArray)->add(thisWord);
		}
	}

}

StringArray FuzzySearcher::searchForResults(const String &word, const StringArray &wordList, double fuzzyness)
{
	StringArray foundWords;
	search(&foundWords, false, word, wordList, fuzzyness);
	return foundWords;
}

Array<int> FuzzySearcher::searchForIndexes(const String &word, const StringArray &wordList, double fuzzyness, bool sortByScore)
{
	Array<int> foundIndexes;
	search(&foundIndexes, true, word, wordList, fuzzyness);
	
	if (sortByScore && foundIndexes.size() > 1)
	{
		String searchWord = word.toLowerCase();
		searchWord = searchWord.removeCharacters("()`[]*_-` ");
		
		// Precompute distances for each matched index
		HashMap<int, int> distances;
		for (int idx : foundIndexes)
		{
			String w = wordList[idx].toLowerCase();
			w = w.removeCharacters("()`[]*_-` ").substring(0, 32);
			distances.set(idx, getLevenshteinDistance(searchWord, w));
		}
		
		struct DistanceSorter
		{
			const HashMap<int, int>& distances;
			
			int compareElements(int a, int b) const
			{
				return distances[a] - distances[b];
			}
		} sorter { distances };
		
		foundIndexes.sort(sorter);
	}
	
	return foundIndexes;
}

String FuzzySearcher::suggestCorrection(const juce::String& wrongToken, const juce::StringArray& availableTokens,
	double fuzzyness)
{
	juce::Array<int> matchingIndexes = FuzzySearcher::searchForIndexes(wrongToken, availableTokens, fuzzyness);

	if (matchingIndexes.isEmpty())
		return {}; // No suitable match found

	// Find the best match with the lowest Levenshtein distance
	juce::String bestMatch;
	double bestScore = 0.0;

	auto wt = wrongToken;

	if(wt.containsChar('.'))
		wt = wt.fromLastOccurrenceOf(".", false, false);

	for (int index : matchingIndexes)
	{
		auto ft = availableTokens[index];
		auto t = ft;

		auto preferLastToken = t.containsChar('.');

		if(preferLastToken)
			t = t.fromLastOccurrenceOf(".", false, false);

		int distance = FuzzySearcher::getLevenshteinDistance(wt, t);
		auto l = jmax(t.length(), wt.length());
		auto score = 1.0 - (double)distance / (double)l;

		if(preferLastToken)
		{
			int fullDistance = FuzzySearcher::getLevenshteinDistance(wrongToken, ft);
			auto fullL = jmax(ft.length(), wrongToken.length());
			auto fullScore = 1.0 - (double)fullDistance / (double)fullL;

			score = 0.5 * score + 0.5 * fullScore;
		}

		if (score > bestScore)
		{
			bestScore = score;
			bestMatch = availableTokens[index];
		}
	}

	return bestMatch;
}

#define NUM_MAX_CHARS 128

int FuzzySearcher::getLevenshteinDistance(const String &src, const String &dest)
{
	const int srcLength = src.length();
	const int dstLength = dest.length();

    if(srcLength >= NUM_MAX_CHARS || dstLength >= NUM_MAX_CHARS)
        return INT_MAX;
    
	int d[NUM_MAX_CHARS][NUM_MAX_CHARS];

	int i, j, cost;
	const char *str1 = src.getCharPointer().getAddress();
	const char *str2 = dest.getCharPointer().getAddress();

	for (i = 0; i <= srcLength; i++)
	{
		d[i][0] = i;
	}
	for (j = 0; j <= dstLength; j++)
	{
		d[0][j] = j;
	}
	for (i = 1; i <= srcLength; i++)
	{
		for (j = 1; j <= dstLength; j++)
		{

			if (str1[i - 1] == str2[j - 1])
				cost = 0;
			else
				cost = 1;

			d[i][j] =
				jmin<int>(
					d[i - 1][j] + 1,              // Deletion
					jmin<int>(
						d[i][j - 1] + 1,          // Insertion
						d[i - 1][j - 1] + cost)); // Substitution

			if ((i > 1) && (j > 1) && (str1[i - 1] ==
				str2[j - 2]) && (str1[i - 2] == str2[j - 1]))
			{
				d[i][j] = jmin<int>(d[i][j], d[i - 2][j - 2] + cost);
			}
		}
	}

	int result = d[srcLength][dstLength];



	return result;
}


bool RegexFunctions::matchesWildcard(const String &wildcard, const String &stringToTest)
{
#if TRAVIS_CI
	return false; // Travis CI seems to have a problem with libc++...
#else

	try
	{
		std::regex reg(wildcard.toStdString());

		return std::regex_search(stringToTest.toStdString(), reg);
	}
	catch (std::regex_error e)
	{
		DBG(e.what());

		return false;
	}
#endif
}

ScopedNoDenormals::ScopedNoDenormals()
{
#if !JUCE_ARM
	oldMXCSR = _mm_getcsr();
	int newMXCSR = oldMXCSR | 0x8040;
	_mm_setcsr(newMXCSR);
#endif
}

ScopedNoDenormals::~ScopedNoDenormals()
{
#if !JUCE_ARM
	_mm_setcsr(oldMXCSR);
#endif
}


#if 0
bool SimpleReadWriteLock::ScopedReadLock::anotherThreadHasWriteLock() const
{
	return lock.writerThread != nullptr && lock.writerThread != Thread::getCurrentThreadId();
}



SimpleReadWriteLock::ScopedReadLock::ScopedReadLock(SimpleReadWriteLock &lock_, bool busyWait) :
	lock(lock_)
{
	for (int i = 2000; --i >= 0;)
		if (lock.writerThread == nullptr)
			break;

	while (anotherThreadHasWriteLock())
	{
		if(!busyWait)
			Thread::yield();
	}

	lock.numReadLocks++;
}

SimpleReadWriteLock::ScopedReadLock::~ScopedReadLock()
{
	lock.numReadLocks--;
}

SimpleReadWriteLock::ScopedWriteLock::ScopedWriteLock(SimpleReadWriteLock &lock_, bool busyWait) :
	lock(lock_)
{
	if (lock.writerThread != nullptr)
	{
		if (lock.writerThread == Thread::getCurrentThreadId())
		{
			holdsLock = false;
		}
		else
		{
			// oops, breaking the one-writer rule here...
			jassertfalse;
		}
		
		return;
	}

	for (int i = 100; --i >= 0;)
		if (lock.numReadLocks == 0)
			break;

	while (lock.numReadLocks > 0)
	{
		if(!busyWait)
			Thread::yield();
	}

	lock.writerThread = Thread::getCurrentThreadId();
	holdsLock = true;
}

SimpleReadWriteLock::ScopedWriteLock::~ScopedWriteLock()
{
	if (holdsLock)
		lock.writerThread = nullptr;
}


SimpleReadWriteLock::ScopedTryReadLock::ScopedTryReadLock(SimpleReadWriteLock &lock_) :
	lock(lock_)
{
	if (lock.writerThread == nullptr)
	{
		lock.numReadLocks++;
		is_locked = true;
	}
	else
	{
		is_locked = false;
	}
}

SimpleReadWriteLock::ScopedTryReadLock::~ScopedTryReadLock()
{
	if (is_locked)
		lock.numReadLocks--;
}
#endif

	LockfreeAsyncUpdater::TimerPimpl::TimerPimpl(LockfreeAsyncUpdater* p_):
		parent(*p_)
	{
		dirty = false;
		startTimer(30);
	}

	LockfreeAsyncUpdater::TimerPimpl::~TimerPimpl()
	{
		dirty = false;
		stopTimer();
	}

	void LockfreeAsyncUpdater::TimerPimpl::timerCallback()
	{
		bool v = true;
		if (dirty.compare_exchange_strong(v, false))
		{
			parent.handleAsyncUpdate();
		}
	}

	void LockfreeAsyncUpdater::TimerPimpl::triggerAsyncUpdate()
	{
		dirty.store(true);
	}

	void LockfreeAsyncUpdater::TimerPimpl::cancelPendingUpdate()
	{
		dirty.store(false);
	}

	void LockfreeAsyncUpdater::suspend(bool shouldBeSuspended)
	{
		pimpl.suspendTimer(shouldBeSuspended);
	}

LockfreeAsyncUpdater::~LockfreeAsyncUpdater()
{
	cancelPendingUpdate();

	instanceCount--;
}

void LockfreeAsyncUpdater::triggerAsyncUpdate()
{
	pimpl.triggerAsyncUpdate();
}

void LockfreeAsyncUpdater::cancelPendingUpdate()
{
	pimpl.cancelPendingUpdate();
}

LockfreeAsyncUpdater::LockfreeAsyncUpdater() :
	pimpl(this)
{
	// If you're hitting this assertion, it means
	// that you are creating a lot of these objects
	// which clog the timer thread.
	// Consider using the standard AsyncUpdater instead
	jassert(instanceCount++ < 200);
}



int LockfreeAsyncUpdater::instanceCount = 0;


bool FloatSanitizers::isSilence(const float value)
{
	static const float Silence = std::pow(10.0f, (float)HISE_SILENCE_THRESHOLD_DB * -0.05f);
	static const float MinusSilence = -1.0f * Silence;
	return value < Silence && value > MinusSilence;
}

bool FloatSanitizers::isNotSilence(const float value)
{
	return !isSilence(value);
}

void FloatSanitizers::sanitizeArray(float* data, int size)
{
    // Fallback for remaining elements (or non-SIMD platforms)
    for (int i = 0; i < size; i++)
    {
        uint32_t valueAsInt;
        std::memcpy(&valueAsInt, &data[i], sizeof(float));

        const uint32_t exponent = valueAsInt & 0x7F800000;
        const int aNaN = exponent < 0x7F800000;
        const int aDen = exponent > 0;

        valueAsInt = valueAsInt * (aNaN & aDen);

        std::memcpy(&data[i], &valueAsInt, sizeof(float));
    }

#if 0
	uint32* dataAsInt = reinterpret_cast<uint32*>(data);

	for (int i = 0; i < size; i++)
	{
		const uint32 sample = *dataAsInt;
		const uint32 exponent = sample & 0x7F800000;

		const int aNaN = exponent < 0x7F800000;
		const int aDen = exponent > 0;

		*dataAsInt++ = sample * (aNaN & aDen);
	}
#endif
}

float FloatSanitizers::sanitizeFloatNumber(float& input)
{
    uint32_t valueAsInt;
    std::memcpy(&valueAsInt, &input, sizeof(float));

    const uint32_t exponent = valueAsInt & 0x7F800000;

    const int aNaN = exponent < 0x7F800000;
    const int aDen = exponent > 0;

    const uint32_t sanitized = valueAsInt * (aNaN & aDen);

    std::memcpy(&input, &sanitized, sizeof(float));
    return input;

#if 0 // old version, Xcode 16.3 doesn't like that
	uint32* valueAsInt = reinterpret_cast<uint32*>(&input);
	const uint32 exponent = *valueAsInt & 0x7F800000;

	const int aNaN = exponent < 0x7F800000;
	const int aDen = exponent > 0;

	const uint32 sanitized = *valueAsInt * (aNaN & aDen);

	input = *reinterpret_cast<const float*>(&sanitized);

	return input;
#endif
}

double FloatSanitizers::sanitizeDoubleNumber(double& input)
{
	uint64_t valueAsInt;
    std::memcpy(&valueAsInt, &input, sizeof(double));

    const uint64_t exponent = valueAsInt & 0x7FF0000000000000ULL;

    const int aNaN = exponent < 0x7FF0000000000000ULL;
    const int aDen = exponent > 0;

    const uint64_t sanitized = valueAsInt * (aNaN & aDen);

    std::memcpy(&input, &sanitized, sizeof(double));
    return input;

#if 0 // Xcode 16.3
	uint64_t* valueAsInt = reinterpret_cast<uint64_t*>(&input);
	const uint64_t exponent = *valueAsInt & 0x7FF0000000000000;

	const int aNaN = exponent < 0x7FF0000000000000;
	const int aDen = exponent > 0;

	const uint64_t sanitized = *valueAsInt * (aNaN & aDen);

	input = *reinterpret_cast<const double*>(&sanitized);

	return input;
#endif
}

FloatSanitizers::Test::Test():
	UnitTest("Testing float sanitizer")
{

}

void FloatSanitizers::Test::runTest()
{
	testSingleSanitizer<float>();
	testSingleSanitizer<double>();
	testArray();
}

void FloatSanitizers::Test::testArray()
{
	beginTest("Testing array method");

	float d[6];

	d[0] = INFINITY;
	d[1] = FLT_MIN / 20.0f;
	d[2] = FLT_MIN / -14.0f;
	d[3] = NAN;
	d[4] = 24.0f;
	d[5] = 0.0052f;

	sanitizeArray(d, 6);

	expectEquals<float>(d[0], 0.0f, "Infinity");
	expectEquals<float>(d[1], 0.0f, "Denormal");
	expectEquals<float>(d[2], 0.0f, "Negative Denormal");
	expectEquals<float>(d[3], 0.0f, "NaN");
	expectEquals<float>(d[4], 24.0f, "Normal Number");
	expectEquals<float>(d[5], 0.0052f, "Small Number");

			
}

bool ModBufferExpansion::isEqual(float rampStart, const float* data, int numElements)
{
	auto range = FloatVectorOperations::findMinAndMax(data, numElements);
	return (range.contains(rampStart) || range.getEnd() == rampStart) && range.getLength() < 0.001f;
}

bool ModBufferExpansion::expand(const float* modulationData, int startSample, int numSamples, float& rampStart)
{
	const int startSample_cr = startSample / HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
	const int numSamples_cr = numSamples / HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;

	if (isEqual(rampStart, modulationData + startSample_cr, numSamples_cr))
	{
		rampStart = modulationData[startSample_cr];
		return false;
	}
	else
	{
#if HISE_USE_CONTROLRATE_DOWNSAMPLING

		float* temp = (float*)alloca(sizeof(float) * (numSamples_cr));
		FloatVectorOperations::copy(temp, modulationData + startSample_cr, numSamples_cr);
		float* d = const_cast<float*>(modulationData + startSample);

		constexpr float ratio = 1.0f / (float)HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;

		for (int i = 0; i < numSamples_cr; i++)
		{
			AlignedSSERamper<HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR> ramper(d);

			const float delta1 = (temp[i] - rampStart) * ratio;
			ramper.ramp(rampStart, delta1);
			rampStart = temp[i];
			d += HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
		}
#endif

		return true;
	}
}


template <bool Inverse> struct PitchSimd
{
	template <class Arch>
    void operator()(Arch, float* rangeValues, int numValues)
    {
		using b_type = xsimd::batch<float, Arch>;
	    auto inc = (int)b_type::size;
		auto numVectorized = numValues - numValues % inc;

	    for (int i = 0; i < numVectorized; i += inc)
	    {
	        auto v = b_type::load_unaligned(rangeValues + i);

			if constexpr (Inverse)
			{
				v = xsimd::log2(v);
				v *= 0.5f;
				v += 0.5f;
			}
			else
				v = xsimd::exp2(v);

	        v.store_unaligned(rangeValues + i);
	    }

		if constexpr (Inverse)
		{
			for (int i = numVectorized; i < numValues; ++i)
				rangeValues[i] = 0.5f * std::log2(rangeValues[i]) + 0.5f;
		}
		else
		{
			for (int i = numVectorized; i < numValues; ++i)
				rangeValues[i] = std::exp2(rangeValues[i]);
		}
    }
};

struct StepSimd
{
	template <class Arch>
	void operator()(Arch, float* data, int numValues, Range<float> targetRange, float interval)
	{
		using b_type = xsimd::batch<float, Arch>;
		auto inc = (int)b_type::size;
		auto numVectorized = numValues - numValues % inc;

		jassert(interval != 0.0f);

		const auto min = targetRange.getStart();
		const auto max = targetRange.getEnd();
		const auto intervalInv = 1.0f / interval;
		const auto delta = max - min;

		for (int i = 0; i < numVectorized; i += inc)
		{
			auto v = b_type::load_unaligned(data + i);
			
			v *= (max - min);
			v *= intervalInv;
			v += 0.5f;
			v  = xsimd::floor(v);
			v *= interval;
			v += min;

			v.store_unaligned(data + i);
		}

		for (int i = numVectorized; i < numValues; i++)
		{
			// v [0 ... 1]
			auto v = data[i];

			v *= delta;
			v *= intervalInv;
			v += 0.5f;
			v  = std::floor (v);
			v *= interval;
			v += min;

			data[i] = v;
		}
	}
};

struct ScaleSimd
{
	template <class Arch>
	void operator()(Arch, float* data, int numValues, Range<float> targetRange)
	{
		using b_type = xsimd::batch<float, Arch>;
		auto inc = (int)b_type::size;
		auto numVectorized = numValues - numValues % inc;

		auto min = targetRange.getStart();
		auto max = targetRange.getEnd();

		auto offset = min;
		auto scale = max - min;

		// return min + (max - min) * hmath::exp(hmath::log(value) / skew);

		for (int i = 0; i < numVectorized; i += inc)
		{
			auto v = b_type::load_unaligned(data + i);
			v *= scale;
			v += offset;
			v.store_unaligned(data + i);
		}

		for (int i = numVectorized; i < numValues; i++)
		{
			auto v = data[i];
			v *= scale;
			v += offset;
			data[i] = v;
		}
	}
};

struct SkewSimd
{
	template <class Arch>
	void operator()(Arch, float* data, int numValues, Range<float> targetRange, float skew)
	{
		using b_type = xsimd::batch<float, Arch>;
		auto inc = (int)b_type::size;
		auto numVectorized = numValues - numValues % inc;

		auto min = targetRange.getStart();
		auto max = targetRange.getEnd();

		auto offset = min;
		auto scale = max - min;

		jassert(skew != 1.0f);

		skew = 1.0f / skew;

		for (int i = 0; i < numVectorized; i += inc)
		{
			auto v = b_type::load_unaligned(data + i);

			v = xsimd::clip(v, b_type(0.0f), b_type(1.0f));

			v = xsimd::log(v);
			v *= skew;
			v = xsimd::exp(v);
			v *= scale;
			v += offset;

			v.store_unaligned(data + i);
		}

		for (int i = numVectorized; i < numValues; i++)
		{
			auto v = jlimit(0.0f, 1.0f, data[i]);
			v = std::log(v);
			v *= skew;
			v = std::exp(v);
			v *= scale;
			v += offset;

			data[i] = v;
		}
	}
};

void ModBufferExpansion::pitchFactorToNormalisedRange(float* data, int numSamples)
{
	xsimd::dispatch(PitchSimd<true>{})(data, numSamples);
}

void ModBufferExpansion::normalisedRangeToPitchFactor(float* data, int numSamples)
{
	xsimd::dispatch(PitchSimd<false>{})(data, numSamples);
}

void ModBufferExpansion::applySkewFactor(float* data, int numSamples, NormalisableRange<double> targetRange)
{
	Range<float> r((float)targetRange.start, (float)targetRange.end);

	if(targetRange.skew != 1.0)
		xsimd::dispatch(SkewSimd{})(data, numSamples, r, targetRange.skew);
	else if (targetRange.interval != 0.0)
		xsimd::dispatch(StepSimd{})(data, numSamples, r, targetRange.interval);
	else
		xsimd::dispatch(ScaleSimd{})(data, numSamples, r);
}

Ramper::Ramper():
	targetValue(0.0f),
	stepDelta(0.0f),
	stepAmount(-1)
{}

void Ramper::setTarget(float currentValue, float newTarget, int numberOfSteps)
{
	if (numberOfSteps != -1) stepDelta = (newTarget - currentValue) / numberOfSteps;
	else if (stepAmount != -1) stepDelta = (newTarget - currentValue) / stepAmount;
	else jassertfalse; // Either the step amount should be set, or a new step amount should be supplied

	targetValue = newTarget;
	busy = true;
}


HiseDeviceSimulator::DeviceType HiseDeviceSimulator::currentDevice = HiseDeviceSimulator::DeviceType::Desktop;

void HiseDeviceSimulator::init(AudioProcessor::WrapperType wrapper)
{
#if HISE_IOS
	const bool isIPad = SystemStats::getDeviceDescription() == "iPad";
	const bool isStandalone = wrapper != AudioProcessor::WrapperType::wrapperType_AudioUnitv3;

	if (isIPad)
		currentDevice = isStandalone ? DeviceType::iPad : DeviceType::iPadAUv3;
	else
		currentDevice = isStandalone ? DeviceType::iPhone : DeviceType::iPhoneAUv3;
#else
	ignoreUnused(wrapper);
	currentDevice = DeviceType::Desktop;
#endif
}

String HiseDeviceSimulator::getDeviceName(int index)
{
	DeviceType thisDevice = (index == -1) ? currentDevice : (DeviceType)index;

	switch (thisDevice)
	{
	case DeviceType::Desktop: return "Desktop";
	case DeviceType::iPad: return "iPad";
	case DeviceType::iPadAUv3: return "iPadAUv3";
	case DeviceType::iPhone: return "iPhone";
	case DeviceType::iPhoneAUv3: return "iPhoneAUv3";
	default:
		return{};
	}
}

bool HiseDeviceSimulator::fileNameContainsDeviceWildcard(const File& f)
{
	String fileName = f.getFileNameWithoutExtension();

	for (int i = 0; i < (int)DeviceType::numDeviceTypes; i++)
	{
		if (fileName.contains(getDeviceName(i)))
			return true;
	}

	return false;
}

Rectangle<int> HiseDeviceSimulator::getDisplayResolution()
{
	switch (currentDevice)
	{
	case HiseDeviceSimulator::DeviceType::Desktop:		return{ 0, 0, 1024, 768 };
	case HiseDeviceSimulator::DeviceType::iPad:			return{ 0, 0, 1024, 768 };
	case HiseDeviceSimulator::DeviceType::iPadAUv3:		return{ 0, 0, 1024, 335 };
	case HiseDeviceSimulator::DeviceType::iPhone:		return{ 0, 0, 568, 320 };
	case HiseDeviceSimulator::DeviceType::iPhoneAUv3:	return{ 0, 0, 568, 172 };
	case HiseDeviceSimulator::DeviceType::numDeviceTypes:
	default:
		return {};
	}
}

ScrollbarFader::ScrollbarFader() = default;

ScrollbarFader::~ScrollbarFader()
{
	for(auto sb: scrollbars)
	{
		if(sb != nullptr)
		{
			sb->removeListener(this);
			sb->setLookAndFeel(nullptr);
		}
	}
}

void ScrollbarFader::Laf::drawStretchableLayoutResizerBar(Graphics& g, int w, int h, bool cond, bool isMouseOver,
	bool isMouseDragging)
{
	float alpha = 0.0f;
            
	if(isMouseOver)
		alpha += 0.3f;
            
	if(isMouseDragging)
		alpha += 0.3f;
            
	g.setColour(Colour(SIGNAL_COLOUR).withAlpha(alpha));
            
	Rectangle<float> area(0.0f, 0.0f, (float)w, (float)h);
            
	area = area.reduced(1.0f);
	g.fillRoundedRectangle(area, jmin(area.getWidth() / 2.0f, area.getHeight() / 2.0f));
}

void ScrollbarFader::scrollBarMoved(ScrollBar* sb, double)
{
	if(sb->getRangeLimit() != sb->getCurrentRange())
	{
		sb->setAlpha(1.0f);
		startFadeOut();
	}
}

void ScrollbarFader::addScrollBarToAnimate(ScrollBar& b)
{
	b.addListener(this);
	b.setLookAndFeel(&slaf);
	scrollbars.add({&b});
}

#if !HISE_NO_GUI_TOOLS

GlContextHolder::GlContextHolder(juce::Component& topLevelComponent): parent(topLevelComponent)
{
	context.setRenderer(this);
	context.setContinuousRepainting(true);
	context.setComponentPaintingEnabled(true);
	context.attachTo(parent);
}

void GlContextHolder::detach()
{
	jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

	const int n = clients.size();
	for (int i = 0; i < n; ++i)
		if (juce::Component* comp = clients.getReference(i).c)
			comp->removeComponentListener(this);

	context.detach();
	context.setRenderer(nullptr);
}

void GlContextHolder::registerOpenGlRenderer(juce::Component* child)
{
	jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

	if (dynamic_cast<juce::OpenGLRenderer*> (child) != nullptr)
	{
		if (findClientIndexForComponent(child) < 0)
		{
			clients.add(Client(child, (parent.isParentOf(child) ? Client::State::running : Client::State::suspended)));
			child->addComponentListener(this);
		}
	}
	else
	jassertfalse;
}

void GlContextHolder::unregisterOpenGlRenderer(juce::Component* child)
{
	jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

	const int index = findClientIndexForComponent(child);

	if (index >= 0)
	{
		Client& client = clients.getReference(index);
		{
			juce::ScopedLock stateChangeLock(stateChangeCriticalSection);
			client.nextState = Client::State::suspended;
		}

		child->removeComponentListener(this);
		context.executeOnGLThread([this](juce::OpenGLContext&)
		{
			checkComponents(false, false);
		}, true);
		client.c = nullptr;

		clients.remove(index);
	}
}

void GlContextHolder::setBackgroundColour(const juce::Colour c)
{
	backgroundColour = c;
}

void GlContextHolder::checkComponents(bool isClosing, bool isDrawing)
{
	juce::Array<juce::Component*> initClients, runningClients;

	{
		juce::ScopedLock arrayLock(clients.getLock());
		juce::ScopedLock stateLock(stateChangeCriticalSection);

		const int n = clients.size();

		for (int i = 0; i < n; ++i)
		{
			Client& client = clients.getReference(i);
			if (client.c != nullptr)
			{
				Client::State nextState = (isClosing ? Client::State::suspended : client.nextState);

				if (client.currentState == Client::State::running   && nextState == Client::State::running)   runningClients.add(client.c);
				else if (client.currentState == Client::State::suspended && nextState == Client::State::running)   initClients.add(client.c);
				else if (client.currentState == Client::State::running   && nextState == Client::State::suspended)
				{
					dynamic_cast<juce::OpenGLRenderer*> (client.c)->openGLContextClosing();
				}

				client.currentState = nextState;
			}
		}
	}

	for (int i = 0; i < initClients.size(); ++i)
		dynamic_cast<juce::OpenGLRenderer*> (initClients.getReference(i))->newOpenGLContextCreated();

	if (runningClients.size() > 0 && isDrawing)
	{
		const float displayScale = static_cast<float> (context.getRenderingScale());
		const juce::Rectangle<int> parentBounds = (parent.getLocalBounds().toFloat() * displayScale).getSmallestIntegerContainer();

		for (int i = 0; i < runningClients.size(); ++i)
		{
			juce::Component* comp = runningClients.getReference(i);
				
			juce::Rectangle<int> r = (parent.getLocalArea(comp, comp->getLocalBounds()).toFloat() * displayScale).getSmallestIntegerContainer();
			juce::gl::glViewport((GLint)r.getX(),
			                     (GLint)parentBounds.getHeight() - (GLint)r.getBottom(),
			                     (GLsizei)r.getWidth(), (GLsizei)r.getHeight());
			juce::OpenGLHelpers::clear(backgroundColour);

			dynamic_cast<juce::OpenGLRenderer*> (comp)->renderOpenGL();
		}
	}
}

void GlContextHolder::componentParentHierarchyChanged(juce::Component& component)
{
	if (Client* client = findClientForComponent(&component))
	{
		juce::ScopedLock stateChangeLock(stateChangeCriticalSection);

		client->nextState = (parent.isParentOf(&component) && component.isVisible() ? Client::State::running : Client::State::suspended);
	}
}

void GlContextHolder::componentVisibilityChanged(juce::Component& component)
{
	if (Client* client = findClientForComponent(&component))
	{
		juce::ScopedLock stateChangeLock(stateChangeCriticalSection);

		client->nextState = (parent.isParentOf(&component) && component.isVisible() ? Client::State::running : Client::State::suspended);
	}
}

void GlContextHolder::componentBeingDeleted(juce::Component& component)
{
	const int index = findClientIndexForComponent(&component);

	if (index >= 0)
	{
		Client& client = clients.getReference(index);

		// You didn't call unregister before deleting this component
		jassert(client.nextState == Client::State::suspended);
		client.nextState = Client::State::suspended;

		component.removeComponentListener(this);
		context.executeOnGLThread([this](juce::OpenGLContext&)
		{
			checkComponents(false, false);
		}, true);

		client.c = nullptr;

		clients.remove(index);
	}
}

void GlContextHolder::newOpenGLContextCreated()
{
	checkComponents(false, false);
}

void GlContextHolder::renderOpenGL()
{
	juce::OpenGLHelpers::clear(backgroundColour);
	checkComponents(false, true);
}

void GlContextHolder::openGLContextClosing()
{
	checkComponents(true, false);
}

GlContextHolder::Client::Client(juce::Component* comp, State nextStateToUse): c(comp), currentState(State::suspended), nextState(nextStateToUse)
{}

int GlContextHolder::findClientIndexForComponent(juce::Component* comp)
{
	const int n = clients.size();
	for (int i = 0; i < n; ++i)
		if (comp == clients.getReference(i).c)
			return i;

	return -1;
}

GlContextHolder::Client* GlContextHolder::findClientForComponent(juce::Component* comp)
{
	const int index = findClientIndexForComponent(comp);
	if (index >= 0)
		return &clients.getReference(index);

	return nullptr;
}



KeyPress TopLevelWindowWithKeyMappings::getKeyPressFromString(Component* c, const String& s)
{
	if (s.isEmpty())
		return {};

	if (s.startsWith("$"))
	{
		auto id = Identifier(s.removeCharacters("$"));
		return getFirstKeyPress(c, id);
	}
	else
		return KeyPress::createFromDescription(s);
}

void TopLevelWindowWithKeyMappings::addShortcut(Component* c, const String& category, const Identifier& id,
	const String& description, const KeyPress& k)
{
	if (auto t = getFromComponent(c))
	{
		if (t->shortcutIds.contains(id))
			return;

		auto info = ApplicationCommandInfo(t->shortcutIds.size() + 1);
		t->shortcutIds.add(id);

		info.categoryName = category;
		info.shortName << description << " ($" << id.toString() << ")";
		info.defaultKeypresses.add(k);
		t->m.registerCommand(info);
		t->keyMap.resetToDefaultMapping(info.commandID);
	}
}

KeyPress TopLevelWindowWithKeyMappings::getFirstKeyPress(Component* c, const Identifier& id)
{
	if (auto t = getFromComponent(c))
	{
		if (auto idx = t->shortcutIds.indexOf(id) + 1)
			return t->keyMap.getKeyPressesAssignedToCommand(idx).getFirst();
	}

	return KeyPress();
}

bool TopLevelWindowWithKeyMappings::matches(Component* c, const KeyPress& k, const Identifier& id)
{
	if (auto t = getFromComponent(c))
	{
		if (auto idx = t->shortcutIds.indexOf(id) + 1)
		{
			return t->keyMap.getKeyPressesAssignedToCommand(idx).contains(k);
		}
	}

	return false;
}

KeyPressMappingSet& TopLevelWindowWithKeyMappings::getKeyPressMappingSet()
{ return keyMap; }

TopLevelWindowWithKeyMappings::TopLevelWindowWithKeyMappings():
	keyMap(m)
{}

TopLevelWindowWithKeyMappings::~TopLevelWindowWithKeyMappings()
{
	jassert(loaded);
	// If you hit this assertion, you need to store the data in your
	// sub class constructor
	jassert(saved);
}

void TopLevelWindowWithKeyMappings::initialiseAllKeyPresses()
{
	initialised = true;
}

void TopLevelWindowWithKeyMappings::saveKeyPressMap()
{
	auto f = getKeyPressSettingFile();
	auto xml = keyMap.createXml(true);
	f.replaceWithText(xml->createDocument(""));
	saved = true;
}

void TopLevelWindowWithKeyMappings::loadKeyPressMap()
{
	initialiseAllKeyPresses();

	auto f = getKeyPressSettingFile();

	if (auto xml = XmlDocument::parse(f))
		keyMap.restoreFromXml(*xml);

	loaded = true;
}

TopLevelWindowWithKeyMappings* TopLevelWindowWithKeyMappings::getFromComponent(Component* c)
{
	if (auto same = dynamic_cast<TopLevelWindowWithKeyMappings*>(c))
		return same;

	return c->findParentComponentOfClass<TopLevelWindowWithKeyMappings>();
}

TopLevelWindowWithOptionalOpenGL::~TopLevelWindowWithOptionalOpenGL()
{
	// Must call detachOpenGL() in derived destructor!
		
}

Component* TopLevelWindowWithOptionalOpenGL::findRoot(Component* c)
{
	return dynamic_cast<Component*>(c->findParentComponentOfClass<TopLevelWindowWithOptionalOpenGL>());
}

TopLevelWindowWithOptionalOpenGL::ScopedRegisterState::ScopedRegisterState(TopLevelWindowWithOptionalOpenGL& t_,
	Component* c_):
	t(t_),
	c(c_)
{
	if (t.contextHolder != nullptr)
		t.contextHolder->registerOpenGlRenderer(c);
}

TopLevelWindowWithOptionalOpenGL::ScopedRegisterState::~ScopedRegisterState()
{
	if (t.contextHolder != nullptr)
		t.contextHolder->unregisterOpenGlRenderer(c);
}

bool TopLevelWindowWithOptionalOpenGL::isOpenGLEnabled() const
{ return contextHolder != nullptr; }

void TopLevelWindowWithOptionalOpenGL::detachOpenGl()
{
	if (contextHolder != nullptr)
		contextHolder->detach();
}

void TopLevelWindowWithOptionalOpenGL::setEnableOpenGL(Component* c)
{
	contextHolder = new GlContextHolder(*c);
}

void TopLevelWindowWithOptionalOpenGL::addChildComponentWithOpenGLRenderer(Component* c)
{
	if (contextHolder != nullptr)
	{
		contextHolder->registerOpenGlRenderer(c);
	}
}

void TopLevelWindowWithOptionalOpenGL::removeChildComponentWithOpenGLRenderer(Component* c)
{
	if (contextHolder != nullptr)
		contextHolder->unregisterOpenGlRenderer(c);
}

#endif

SuspendableTimer::Manager::~Manager()
{}

SuspendableTimer::SuspendableTimer():
	internalTimer(*this)
{}

SuspendableTimer::~SuspendableTimer()
{ internalTimer.stopTimer(); }

void SuspendableTimer::startTimer(int milliseconds)
{
	lastTimerInterval = milliseconds;

#if !HISE_HEADLESS
	if (!suspended)
		internalTimer.startTimer(milliseconds);
#endif
}

void SuspendableTimer::stopTimer()
{
	lastTimerInterval = -1;

	if (!suspended)
	{
		internalTimer.stopTimer();
	}
	else
	{
		// Must be stopped by suspendTimer
		jassert(!internalTimer.isTimerRunning());
	}
}

void SuspendableTimer::suspendTimer(bool shouldBeSuspended)
{
	if (shouldBeSuspended != suspended)
	{
		suspended = shouldBeSuspended;

#if !HISE_HEADLESS
		if (suspended)
			internalTimer.stopTimer();
		else if (lastTimerInterval != -1)
			internalTimer.startTimer(lastTimerInterval);
#endif
	}
}

bool SuspendableTimer::isSuspended()
{
	return suspended;
}

SuspendableTimer::Internal::Internal(SuspendableTimer& parent_):
	parent(parent_)
{}

void SuspendableTimer::Internal::timerCallback()
{ parent.timerCallback(); }

PooledUIUpdater::PooledUIUpdater():
	pendingHandlers(8192)
{
#if HISE_INCLUDE_PROFILING_TOOLKIT

	auto p = new DebugSession::ProfileDataSource();
	p->name = "UI Timer callback";
	p->threadRoot = DebugSession::ThreadIdentifier::Type::UIThread;
	p->sourceType = DebugSession::ProfileDataSource::SourceType::TimerCallback;
	timerSession = p;

#endif

	suspendTimer(false);
	startTimer(30);
}

PooledUIUpdater::Listener::~Listener()
{}

PooledUIUpdater::SimpleTimer::SimpleTimer(PooledUIUpdater* h, bool shouldStart):
	updater(h)
{
	if(updater != nullptr && shouldStart)
		start();
}

PooledUIUpdater::SimpleTimer::~SimpleTimer()
{
	stop();
}

void PooledUIUpdater::SimpleTimer::start()
{
	startOrStop(true);
}

void PooledUIUpdater::SimpleTimer::stop()
{
	startOrStop(false);
}

bool PooledUIUpdater::SimpleTimer::isTimerRunning() const
{ return isRunning; }

void PooledUIUpdater::SimpleTimer::setEnableProfiling(const String& profileName)
{
#if HISE_INCLUDE_PROFILING_TOOLKIT
	using PD = DebugSession::ProfileDataSource;

	PD* p = new PD();
	p->name = profileName;
	p->sourceType = PD::SourceType::TimerCallback;
	p->threadRoot = DebugSession::ThreadIdentifier::Type::UIThread;
	profileData = p;
#endif
}

void PooledUIUpdater::SimpleTimer::startOrStop(bool shouldStart)
{
	if(updater == nullptr || isTimerRunning() == shouldStart)
		return;

	WeakReference<SimpleTimer> safeThis(this);

	auto f = [safeThis, shouldStart]()
	{
		if (safeThis.get() != nullptr)
		{
			safeThis->isRunning = shouldStart;

			if(shouldStart)
				safeThis.get()->updater->simpleTimers.addIfNotAlreadyThere(safeThis);
			else
				safeThis.get()->updater->simpleTimers.removeAllInstancesOf(safeThis);
		}
	};

	if (MessageManager::getInstance()->currentThreadHasLockedMessageManager())
		f();
	else
		MessageManager::callAsync(f);
}

PooledUIUpdater::Broadcaster::Broadcaster()
{}

PooledUIUpdater::Broadcaster::~Broadcaster()
{}

void PooledUIUpdater::Broadcaster::setHandler(PooledUIUpdater* handler_)
{
	handler = handler_;
}

void PooledUIUpdater::Broadcaster::addPooledChangeListener(Listener* l)
{ pooledListeners.addIfNotAlreadyThere(l); }

void PooledUIUpdater::Broadcaster::removePooledChangeListener(Listener* l)
{ pooledListeners.removeAllInstancesOf(l); }

bool PooledUIUpdater::Broadcaster::isHandlerInitialised() const
{ return handler != nullptr; }



void PooledUIUpdater::timerCallback()
{
	PerfettoHelpers::setCurrentThreadName("UI Timer Thread");

	TRACE_DISPATCH("UI Timer callback");

	{
		PROFILE_ONLY(DebugSession::ProfileDataSource::ScopedProfiler sp((debugSession != nullptr && debugSession->isRecordingMultithread()) ? dynamic_cast<DebugSession::ProfileDataSource*>(timerSession.get()) : nullptr, debugSession));

		ScopedLock sl(simpleTimers.getLock());

#if MEASURE_TIMER_CHILDREN
		auto now = Time::getMillisecondCounterHiRes();
#endif

		for (int i = 0; i < simpleTimers.size(); i++)
		{
			auto st = simpleTimers[i];

			if (st.get() != nullptr)
			{
#if HISE_INCLUDE_PROFILING_TOOLKIT
				if(debugSession != nullptr && debugSession->isRecordingMultithread())
				{
					if(auto pd = st->getProfileDataSource<DebugSession::ProfileDataSource>())
					{
						DebugSession::ProfileDataSource::ScopedProfiler sp(pd, debugSession);
						st->timerCallback();
						continue;
					}
				}
#endif

#if MEASURE_TIMER_CHILDREN
                auto before = Time::getMillisecondCounterHiRes();
                
                st->timerCallback();
                
				auto timerDuration = Time::getMillisecondCounterHiRes() - before;

				if(lastDuration != 0.0 && st->getProfileDataSource<DebugSession::ProfileDataSource>() == nullptr)
				{
					auto relative = timerDuration / lastDuration;
					auto threshold = JUCE_LIVE_CONSTANT(0.05);

					if(relative > threshold)
					{
						int x = 5;
					}
				}
#else
                st->timerCallback();
#endif
			}
			else
				simpleTimers.remove(i--);
		}

#if MEASURE_TIMER_CHILDREN
		lastDuration = Time::getMillisecondCounterHiRes() - now;
#endif
	}

	WeakReference<Broadcaster> b;

	while (pendingHandlers.pop(b))
	{
		if (b.get() != nullptr)
		{
			b->pending = false;

			for (auto l : b->pooledListeners)
			{
				if (l != nullptr)
					l->handlePooledMessage(b);
			}
		}
	}
}

ComplexDataUIUpdaterBase::EventListener::~EventListener()
{}

ComplexDataUIUpdaterBase::~ComplexDataUIUpdaterBase()
{
	ScopedLock sl(updateLock);
	listeners.clear();
}

void ComplexDataUIUpdaterBase::addEventListener(EventListener* l)
{
	ScopedLock sl(updateLock);

	jassert(isPositiveAndBelow(listeners.size(), NumListenerSlots));

	for(int i = 0; i < listeners.size(); i++)
	{
		if(listeners[i] == nullptr)
			listeners.removeElement(i--);
	}

	listeners.insert(l);
	
	updateUpdater();
}

void ComplexDataUIUpdaterBase::removeEventListener(EventListener* l)
{
	ScopedLock sl(updateLock);

	listeners.remove(l);
	updateUpdater();
}

void ComplexDataUIUpdaterBase::setUpdater(PooledUIUpdater* updater)
{
	if (globalUpdater == nullptr)
	{
		ScopedLock sl(updateLock);
		globalUpdater = updater;
		updateUpdater();
	}
}

void ComplexDataUIUpdaterBase::sendDisplayChangeMessage(float newIndexValue, NotificationType notify,
	bool forceUpdate) const
{
	sendMessageToListeners(EventType::DisplayIndex, var(newIndexValue), notify, forceUpdate);
}

void ComplexDataUIUpdaterBase::sendContentChangeMessage(NotificationType notify, int indexThatChanged)
{
	sendMessageToListeners(EventType::ContentChange, var(indexThatChanged), notify, true);
}

void ComplexDataUIUpdaterBase::sendContentRedirectMessage()
{
	sendMessageToListeners(EventType::ContentRedirected, {}, sendNotificationSync, true);
}

PooledUIUpdater* ComplexDataUIUpdaterBase::getGlobalUIUpdater()
{
	return globalUpdater;
}

float ComplexDataUIUpdaterBase::getLastDisplayValue() const
{
	return lastDisplayValue;
}

void ComplexDataUIUpdaterBase::updateUpdater()
{
	if (globalUpdater != nullptr && currentUpdater == nullptr && listeners.size() > 0)
	{
		currentUpdater = new Updater(*this);

		if(profileName.isNotEmpty())
			currentUpdater->setEnableProfiling(profileName);
	}

	if (listeners.size() == 0 || globalUpdater == nullptr)
		currentUpdater = nullptr;
}

void ComplexDataUIUpdaterBase::Updater::timerCallback()
{
	if (parent.lastChange != EventType::Idle)
	{
		parent.sendMessageToListeners(parent.lastChange, parent.lastValue, sendNotificationSync, true);
	}
}

ComplexDataUIUpdaterBase::Updater::Updater(ComplexDataUIUpdaterBase& parent_):
	SimpleTimer(parent_.globalUpdater),
	parent(parent_)
{
	start();
}

void ComplexDataUIUpdaterBase::sendMessageToListeners(EventType t, var v, NotificationType n, bool forceUpdate) const
{
	if (n == dontSendNotification)
		return;

	if (t == EventType::DisplayIndex)
		lastDisplayValue = (float)v;

	if (n == sendNotificationSync)
	{
		bool isMoreImportantChange = t >= lastChange;
		bool valueHasChanged = lastValue != v;

		if (forceUpdate || (isMoreImportantChange && valueHasChanged))
		{
			ScopedLock sl(updateLock);

			lastChange = jmax(t, lastChange);

			for (auto l : listeners)
			{
				if (l.get() != nullptr)
				{
					l->onComplexDataEvent(t, v);

					if (lastChange != EventType::DisplayIndex)
						l->onComplexDataEvent(ComplexDataUIUpdaterBase::EventType::DisplayIndex, lastDisplayValue);
				}
			}
		}

		lastChange = EventType::Idle;
	}
	else
	{
		if (t >= lastChange)
		{
			lastChange = jmax(lastChange, t);
			lastValue = v;
		}
	}
}

void PooledUIUpdater::Broadcaster::sendPooledChangeMessage()
{
	if (pending)
		return;

	if (handler != nullptr)
	{
		pending = true;
		handler.get()->pendingHandlers.push(this);
		
	}
		
	else
		jassertfalse; // you need to register it...
}

void SafeChangeListener::handlePooledMessage(PooledUIUpdater::Broadcaster* b)
{
	changeListenerCallback(dynamic_cast<SafeChangeBroadcaster*>(b));
}

TempoSyncer::TempoString TempoSyncer::tempoNames[numTempos];

float TempoSyncer::tempoFactors[numTempos];


double TempoSyncer::getTempoInSamples(double hostTempoBpm, double sampleRate, float tempoFactor)
{
	if (hostTempoBpm == 0.0) hostTempoBpm = 120.0;

	const auto seconds = (60.0 / hostTempoBpm) * (double)tempoFactor;
	return seconds * sampleRate;
}

double TempoSyncer::getTempoInSamples(double hostTempoBpm, double sampleRate, Tempo t)
{
	return getTempoInSamples(hostTempoBpm, sampleRate, getTempoFactor(t));
}

juce::StringArray TempoSyncer::getTempoNames()
{
	StringArray sa;
	for (int i = 0; i < numTempos; i++)
		sa.add(tempoNames[i]);
	
	return sa;
}

float TempoSyncer::getTempoInMilliSeconds(double hostTempoBpm, Tempo t)
{
	if (hostTempoBpm == 0.0) hostTempoBpm = 120.0;

	const float seconds = (60.0f / (float)hostTempoBpm) * getTempoFactor(t);
	return seconds * 1000.0f;
}

float TempoSyncer::getTempoInHertz(double hostTempoBpm, Tempo t)
{
	if (hostTempoBpm == 0.0) hostTempoBpm = 120.0;

	const float seconds = (60.0f / (float)hostTempoBpm) * getTempoFactor(t);

	return 1.0f / seconds;
}

String TempoSyncer::getTempoName(int t)
{
	jassert(t < numTempos);
	return t < numTempos ? tempoNames[t] : "Invalid";
}

hise::TempoSyncer::Tempo TempoSyncer::getTempoIndexForTime(double currentBpm, double milliSeconds)
{
	float max = 200000.0f;
	int index = -1;

	for (int i = 0; i < numTempos; i++)
	{
		const float thisDelta = fabsf(getTempoInMilliSeconds((float)currentBpm, (Tempo)i) - (float)milliSeconds);

		if (thisDelta < max)
		{
			max = thisDelta;
			index = i;
		}
	}

	if (index >= 0)
		return (Tempo)index;

	// Fallback Dummy
	return Tempo::Quarter;
}

hise::TempoSyncer::Tempo TempoSyncer::getTempoIndex(const String &t)
{
	for (int i = 0; i < numTempos; i++)
	{
		if(strcmp(t.getCharPointer().getAddress(), tempoNames[i]) == 0)
			return (Tempo)i;
	}
	
	jassertfalse;
	return Tempo::Quarter;
}

void TempoSyncer::initTempoData()
{
	auto setTempo = [](Tempo t, const char* name, float value)
	{
		strcpy(tempoNames[t], name);
		tempoFactors[t] = value;
	};

#if HISE_USE_EXTENDED_TEMPO_VALUES
	setTempo(EightBar, "8/1", 4.0f * 8.0f);
	setTempo(SixBar, "6/1", 4.0f * 6.0f);
	setTempo(FourBar, "4/1", 4.0f * 4.0f);
	setTempo(ThreeBar, "3/1", 4.0f * 3.0f);
	setTempo(TwoBars, "2/1", 4.0f * 2.0f);
#endif
	setTempo(Whole, "1/1", 4.0f);
	setTempo(HalfDuet, "1/2D", 2.0f * 1.5f);
	setTempo(Half, "1/2", 2.0f);
	setTempo(HalfTriplet, "1/2T", 4.0f / 3.0f);
	setTempo(QuarterDuet, "1/4D", 1.0f * 1.5f);
	setTempo(Quarter, "1/4", 1.0f);
	setTempo(QuarterTriplet, "1/4T", 2.0f / 3.0f);
	setTempo(EighthDuet, "1/8D", 0.5f * 1.5f);
	setTempo(Eighth, "1/8", 0.5f);
	setTempo(EighthTriplet, "1/8T", 1.0f / 3.0f);
	setTempo(SixteenthDuet, "1/16D", 0.25f * 1.5f);
	setTempo(Sixteenth, "1/16", 0.25f);
	setTempo(SixteenthTriplet, "1/16T", 0.5f / 3.0f);
	setTempo(ThirtyTwoDuet, "1/32D", 0.125f * 1.5f);
	setTempo(ThirtyTwo, "1/32", 0.125f);
	setTempo(ThirtyTwoTriplet, "1/32T", 0.25f / 3.0f);
	setTempo(SixtyForthDuet, "1/64D", 0.125f * 0.5f * 1.5f);
	setTempo(SixtyForth, "1/64", 0.125f * 0.5f);
	setTempo(SixtyForthTriplet, "1/64T", 0.125f / 3.0f);
}

float TempoSyncer::getTempoFactor(Tempo t)
{
	jassert(t < numTempos);
	return t < numTempos ? tempoFactors[(int)t] : tempoFactors[(int)Tempo::Quarter];
}

void MasterClock::setNextGridIsFirst()
{
	waitForFirstGrid = true;
}

void MasterClock::setSyncMode(SyncModes newSyncMode)
{
	currentSyncMode = newSyncMode;
}

bool MasterClock::changeState(int timestamp, bool internalClock, bool startPlayback)
{
	if (currentSyncMode == SyncModes::Inactive)
		return false;

	if (internalClock)
		internalClockIsRunning = startPlayback;

	// Already stopped / not running, just return
	if (!startPlayback && currentState == State::Idle)
		return false;

	// Nothing to do
	if (internalClock && startPlayback && currentState == State::InternalClockPlay)
		return false;

	// Nothing to do
	if (!internalClock && startPlayback && currentState == State::ExternalClockPlay)
		return false;

	// Ignore any internal clock events when the external is running and should be preferred
	if(!shouldPreferInternal() && (currentState == State::ExternalClockPlay && internalClock))
		return false;

	// Ignore any external clock events when the external is running and should be preferred
	if (shouldPreferInternal() && (currentState == State::InternalClockPlay && !internalClock))
		return false;
		
	// Ignore the stop command from the external clock
	if (currentSyncMode == SyncModes::SyncInternal && !startPlayback && !internalClock)
		return false;

	nextTimestamp = timestamp;

	if (startPlayback)
		nextState = internalClock ? State::InternalClockPlay : State::ExternalClockPlay;
	else
		nextState = State::Idle;

	// Restart the internal clock when the external is stopped
	if (!internalClock && !startPlayback && internalClockIsRunning)
	{
		if(stopInternalOnExternalStop)
			nextState = State::Idle;
		else
			nextState = State::InternalClockPlay;
	}

	return true;
}

MasterClock::GridInfo MasterClock::processAndCheckGrid(int numSamples,
	const AudioPlayHead::CurrentPositionInfo& externalInfo)
{
	// check whether we want to process the external bpm
	auto shouldUseExternalBpm = !linkBpmToSync || !shouldPreferInternal();

	if (bpm != externalInfo.bpm && shouldUseExternalBpm)
		setBpm(externalInfo.bpm);

	GridInfo gi;

	if (currentSyncMode == SyncModes::Inactive)
		return gi;

	if (currentSyncMode == SyncModes::SyncInternal && externalInfo.isPlaying)
	{
        const auto quarterInSamples = (double)TempoSyncer::getTempoInSamples(externalInfo.bpm, sampleRate, 1.0f);
        
        // do not use timeInSamples, it's not accurate if changin
        // the host tempo
        uptime = externalInfo.ppqPosition * quarterInSamples;
        
		samplesToNextGrid = gridDelta - (uptime % gridDelta);
	}

	if (currentState != nextState)
	{
		currentState = nextState;
		uptime = numSamples - nextTimestamp;
		currentGridIndex = 0;

		if (currentState != State::Idle && gridEnabled)
		{

			gi.change = true;
			gi.timestamp = nextTimestamp;
			gi.gridIndex = currentGridIndex;
			gi.firstGridInPlayback = true;

			samplesToNextGrid = gridDelta - nextTimestamp;
		}

		nextTimestamp = 0;
	}
	else
	{
		if (currentState == State::Idle)
			uptime = 0;
		else
		{
			jassert(nextTimestamp == 0);
			uptime += numSamples;

			samplesToNextGrid -= numSamples;

			if (samplesToNextGrid < 0 && gridEnabled)
			{
				currentGridIndex++;

				gi.change = true;
				gi.firstGridInPlayback = waitForFirstGrid;
				waitForFirstGrid = false;
				gi.gridIndex = currentGridIndex;
				gi.timestamp = numSamples + samplesToNextGrid;

				samplesToNextGrid += gridDelta;
			}
		}
	}

	return gi;
}

bool MasterClock::isPlaying() const
{
	return currentState == State::ExternalClockPlay || currentState == State::InternalClockPlay;
}

MasterClock::SyncModes MasterClock::getSyncMode() const
{
	return currentSyncMode;
}

MasterClock::GridInfo MasterClock::updateFromExternalPlayHead(const AudioPlayHead::CurrentPositionInfo& info,
	int numSamples)
{
	GridInfo gi;

	if (currentSyncMode == SyncModes::Inactive)
		return gi;

	auto isPlayingExternally = currentState == State::ExternalClockPlay;
	auto shouldPlayExternally = (currentSyncMode == SyncModes::ExternalOnly || currentSyncMode == SyncModes::PreferExternal) &&
		info.isPlaying;
		
	if (isPlayingExternally != shouldPlayExternally)
	{
		changeState(0, false, shouldPlayExternally);

		if (currentSyncMode == SyncModes::PreferExternal &&
			currentState == State::InternalClockPlay &&
			nextState == State::ExternalClockPlay)
		{
			gi.change = true;
			gi.gridIndex = 0;
			gi.firstGridInPlayback = true;
		}

		currentState = nextState;

		if (currentState == State::ExternalClockPlay && gridEnabled)
		{
			auto multiplier = (double)TempoSyncer::getTempoFactor(clockGrid);

			auto gridPos = std::fmod(info.ppqPosition, multiplier);

			if (std::abs(gridPos) <= clockTolerance)
			{
				gi.change = true;
				gi.gridIndex = roundToInt(info.ppqPosition / multiplier);
				gi.firstGridInPlayback = true;
				gi.timestamp = 0;
				waitForFirstGrid = false;
			}
			else
			{
				waitForFirstGrid = true;
			}
		}
	}
		
	Range<int64> estimatedRange(uptime, uptime + currentBlockSize * 3);
        
    const auto quarterInSamples = (double)TempoSyncer::getTempoInSamples(info.bpm, sampleRate, 1.0f);
    
    // do not use timeInSamples, it's not accurate if changin
    // the host tempo
    uptime = info.ppqPosition * quarterInSamples;

	if(!estimatedRange.contains(uptime))
	{
		if(info.isPlaying)
		{
			gi.resync = true;
		}
	}
        
	if (info.isPlaying && gridEnabled)
	{
		
		auto numSamplesInPPQ = (double)numSamples / quarterInSamples;
		auto ppqBefore = info.ppqPosition;
		auto ppqAfter = ppqBefore + numSamplesInPPQ;
		auto multiplier = (double)TempoSyncer::getTempoFactor(clockGrid);

		auto p1 = (ppqBefore / multiplier);
		auto p2 = (ppqAfter / multiplier);

		auto i1 = (int)p1;
		auto i2 = (int)p2;

		if (i1 != i2 || hmath::sign(p1) != hmath::sign(p2))
		{
			auto gridPosPPQ = (double)i2 * multiplier;
			auto deltaPPQ = gridPosPPQ - ppqBefore;

			gi.change = true;
			gi.gridIndex = i2;
			gi.timestamp = TempoSyncer::getTempoInSamples(bpm, sampleRate, (float)deltaPPQ);

			if (waitForFirstGrid)
			{
				gi.firstGridInPlayback = true;
				waitForFirstGrid = false;
			}
		}
	}

	return gi;
}

AudioPlayHead::CurrentPositionInfo MasterClock::createInternalPlayHead()
{
	AudioPlayHead::CurrentPositionInfo info;
		
	int ms = 1000.0 * uptime / sampleRate;
	auto quarterMs = TempoSyncer::getTempoInMilliSeconds(bpm, TempoSyncer::Quarter);
	float quarterPos = ms / quarterMs;

	info.bpm = bpm;
	info.isPlaying = currentState != State::Idle;

	info.timeInSamples = uptime;
	info.ppqPosition = quarterPos;

	return info;
}

void MasterClock::checkInternalClockForExternalStop(AudioPlayHead::CurrentPositionInfo& infoToUse,
	const AudioPlayHead::CurrentPositionInfo& externalInfo)
{
	if (externalClockWasPlayingLastTime && !externalInfo.isPlaying)
	{
		nextState = State::Idle;
		infoToUse.isPlaying = false;
	}
		
	externalClockWasPlayingLastTime = externalInfo.isPlaying;
}

void MasterClock::prepareToPlay(double newSampleRate, int blockSize)
{
	sampleRate = newSampleRate;
	currentBlockSize = blockSize;
	updateGridDelta();
}

void MasterClock::setBpm(double newBPM)
{
	bpm = newBPM;
	updateGridDelta();
}

void MasterClock::setLinkBpmToSyncMode(bool should)
{
	linkBpmToSync = should;
}

TempoSyncer::Tempo MasterClock::getCurrentClockGrid() const
{ return clockGrid; }

bool MasterClock::allowExternalSync() const
{
	return currentSyncMode != SyncModes::InternalOnly;
}

void MasterClock::setStopInternalClockOnExternalStop(bool shouldStop)
{
	stopInternalOnExternalStop = shouldStop;
}

bool MasterClock::shouldCreateInternalInfo(const AudioPlayHead::CurrentPositionInfo& externalInfo) const
{
	if (currentSyncMode == SyncModes::Inactive)
		return false;

	if (currentSyncMode == SyncModes::ExternalOnly)
		return false;

	if (currentSyncMode == SyncModes::InternalOnly)
		return true;

	if (currentSyncMode == SyncModes::PreferExternal && (externalInfo.isPlaying || currentState == State::ExternalClockPlay))
		return false;

	if (currentSyncMode == SyncModes::SyncInternal)
		return true;

	return true;
}

void MasterClock::setClockGrid(bool enableGrid, TempoSyncer::Tempo t)
{
	gridEnabled = enableGrid;
	clockGrid = t;
	updateGridDelta();
}

bool MasterClock::isGridEnabled() const
{ return gridEnabled; }

double MasterClock::getPPQPos(int timestampFromNow) const
{
	if (currentSyncMode == SyncModes::Inactive)
		return 0.0;

	auto quarterSamples = (double)TempoSyncer::getTempoInSamples(bpm, sampleRate, 1.0f);
	auto uptimeToUse = uptime - timestampFromNow;
	return uptimeToUse / quarterSamples;
}

void MasterClock::reset()
{
	gridEnabled = false;
	clockGrid = TempoSyncer::numTempos;
	currentSyncMode = SyncModes::Inactive;
        
	uptime = 0;
	samplesToNextGrid = 0;
        
	currentGridIndex = 0;

	internalClockIsRunning = false;

	externalClockWasPlayingLastTime = false;

	// they don't need to be resetted...
	//sampleRate = 44100.0;
	//bpm = 120.0;

	nextTimestamp = 0;
	currentState = State::Idle;
	nextState = State::Idle;

	waitForFirstGrid = false;
        
	updateGridDelta();
}

void MasterClock::updateGridDelta()
{
	if (gridEnabled)
	{
		gridDelta = TempoSyncer::getTempoInSamples(bpm, sampleRate, clockGrid);
	}
}

bool MasterClock::shouldPreferInternal() const
{
	return currentSyncMode == SyncModes::PreferInternal || currentSyncMode == SyncModes::InternalOnly || currentSyncMode == SyncModes::SyncInternal;
}

void ScrollbarFader::Laf::drawScrollbar(Graphics& g, ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical, int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    g.fillAll(bg);

    float alpha = 0.3f;

    if (isMouseOver || isMouseDown)
        alpha += 0.1f;

    if (isMouseDown)
        alpha += 0.1f;

    g.setColour(Colours::white.withAlpha(alpha));

    auto area = Rectangle<int>(x, y, width, height).toFloat();

    if (isScrollbarVertical)
    {
        area.removeFromTop((float)thumbStartPosition);
        area = area.withHeight((float)thumbSize);
    }
    else
    {
        area.removeFromLeft((float)thumbStartPosition);
        area = area.withWidth((float)thumbSize);
    }

    auto cornerSize = jmin(area.getWidth(), area.getHeight());

	if(area.getWidth() > 10.0)
		area = area.reduced(4.0f);
	else
		area = area.reduced(2.0f);

    cornerSize = jmin(area.getWidth(), area.getHeight());
    
    g.fillRoundedRectangle(area, cornerSize / 2.0f);
}

void ScrollbarFader::timerCallback()
{
    if (!fadeOut)
    {
        fadeOut = true;
        startTimer(30);
    }
    
    {
        if(auto first = scrollbars.getFirst().getComponent())
        {
            auto a = first->getAlpha();
            a = jmax(0.1f, a - 0.05f);

            for(auto sb: scrollbars)
            {
                if(sb != nullptr)
                    sb->setAlpha(a);
            }
            
            if (a <= 0.1f)
            {
                fadeOut = false;
                stopTimer();
            }
        }
    }
}

void ScrollbarFader::startFadeOut()
{
    for(auto sb: scrollbars)
    {
        if(sb != nullptr)
            sb->setAlpha(1.0f);
    }
    
    fadeOut = false;
    startTimer(500);
}

void FFTHelpers::applyWindow(WindowType t, float* data, int s, bool normalise)
{
    using DspWindowType = juce::dsp::WindowingFunction<float>;
    
    switch (t)
    {
    case Rectangle:
        break;
    case BlackmanHarris:
        DspWindowType(s, DspWindowType::blackmanHarris, normalise).multiplyWithWindowingTable(data, s);
        break;
    case Hamming:
        DspWindowType(s, DspWindowType::hamming, normalise).multiplyWithWindowingTable(data, s);
        break;
    case Hann:
        DspWindowType(s, DspWindowType::hann, normalise).multiplyWithWindowingTable(data, s);
        break;
    case Kaiser:
        DspWindowType(s, DspWindowType::kaiser, normalise, 15.0f).multiplyWithWindowingTable(data, s);
        break;
    case Triangle:
        DspWindowType(s, DspWindowType::triangular, normalise).multiplyWithWindowingTable(data, s);
        break;
    case FlatTop:
        DspWindowType(s, DspWindowType::flatTop, normalise).multiplyWithWindowingTable(data, s);
        break;
    default:
        jassertfalse;
        FloatVectorOperations::clear(data, s);
        break;
    }
}

Array<FFTHelpers::WindowType> FFTHelpers::getAvailableWindowTypes()
{
	return { Rectangle, Triangle, Hamming, Hann, BlackmanHarris, Kaiser, FlatTop };
}

String FFTHelpers::getWindowType(WindowType w)
{
	switch (w)
	{
	case Rectangle: return "Rectangle";
	case Hamming: return "Hamming";
	case Hann: return "Hann";
	case BlackmanHarris: return "Blackman Harris";
	case Triangle: return "Triangle";
	case FlatTop: return "FlatTop";
	case Kaiser: return "Kaiser";
	default: return {};
	}
}

void FFTHelpers::toComplexArray(const AudioSampleBuffer& phaseBuffer, const AudioSampleBuffer& magBuffer,
	AudioSampleBuffer& out, int channelIndex)
{
	auto phase = phaseBuffer.getReadPointer(channelIndex);
	auto mag = magBuffer.getReadPointer(channelIndex);

	auto output = out.getWritePointer(channelIndex);
		
	jassert(phaseBuffer.getNumSamples() == magBuffer.getNumSamples());
	jassert(phaseBuffer.getNumSamples() * 2 == out.getNumSamples());

	int size = phaseBuffer.getNumSamples();

	for (int i = 0; i < size; i++)
	{
		auto re = mag[i] * std::cos(phase[i]);
		auto im = mag[i] * std::sin(phase[i]);

		output[i * 2] = re;
		output[i * 2 + 1] = im;
	}
}

void FFTHelpers::toPhaseSpectrum(const AudioSampleBuffer& inp, AudioSampleBuffer& out, int channelIndex)
{
	auto input = inp.getReadPointer(channelIndex);
	auto output = out.getWritePointer(channelIndex);

	jassert(inp.getNumSamples() == out.getNumSamples() * 2);

	auto numOriginalSamples = out.getNumSamples();

	for (int i = 0; i < numOriginalSamples; i++)
	{
		auto re = input[i * 2];
		auto im = input[i * 2 + 1];
		output[i] = std::atan2(im, re);
	}
}

void FFTHelpers::toFreqSpectrum(const AudioSampleBuffer& inp, AudioSampleBuffer& out, int channelIndex)
{
	auto input = inp.getReadPointer(channelIndex);
	auto output = out.getWritePointer(channelIndex);
        
	jassert(inp.getNumSamples() == out.getNumSamples() * 2);

	auto numOriginalSamples = out.getNumSamples();

	for (int i = 0; i < numOriginalSamples; i++)
	{
		auto re = input[i * 2];
		auto im = input[i * 2 + 1];
		output[i] = sqrt(re * re + im * im);
	}
}

void FFTHelpers::scaleFrequencyOutput(AudioSampleBuffer& b, bool convertToDb, bool invert, int channelIndex)
{
	auto data = b.getWritePointer(channelIndex);
	auto numOriginalSamples = b.getNumSamples();

	if (numOriginalSamples == 0)
		return;

	auto factor = 2.f / (float)numOriginalSamples;

	if (invert)
	{
		factor = 1.0f / factor;
		factor *= 0.5f;

		if (convertToDb)
		{
			for (int i = 0; i < numOriginalSamples; i++)
				data[i] = Decibels::decibelsToGain(data[i]);
		}
	}

	FloatVectorOperations::multiply(data, factor, numOriginalSamples);

	if (!invert && convertToDb)
	{
		for (int i = 0; i < numOriginalSamples; i++)
			data[i] = Decibels::gainToDecibels(data[i]);
	}
}

StringArray Spectrum2D::LookupTable::getColourSchemes()
{ return { "BlackWhite", "Rainbow", "VioletOrange", "HiseColours" }; }

void Spectrum2D::Parameters::setFromBuffer(const AudioSampleBuffer& originalSource)
{
	auto numSamplesToCheck = (double)originalSource.getNumSamples();
	numSamplesToCheck = std::pow(numSamplesToCheck, JUCE_LIVE_CONSTANT_OFF(0.54));

	auto bestOrder = 11;

	set("FFTSize", bestOrder, dontSendNotification);

	notifier.sendMessage(sendNotificationSync, "All", -1);
}

Spectrum2D::Holder::~Holder()
{}

float Spectrum2D::Holder::getXPosition(float input) const
{
	auto db = (float)getParameters()->minDb;
	auto l = Decibels::gainToDecibels(input, -1.0f * db);
	l = (l + db) / db;
	return l * l;
}

float Spectrum2D::Holder::getYPosition(float input) const
{
	return 1.0f - std::exp(std::log(input) * 0.2f);
}

Spectrum2D::Spectrum2D(Holder* h, const AudioSampleBuffer& s):
	holder(h),
	originalSource(s),
	parameters(new Parameters())
{
	//parameters->setFromBuffer(s);
}

void Spectrum2D::draw(Graphics& g, const Image& img, Rectangle<int> area, Graphics::ResamplingQuality quality)
{
	g.saveState();
	g.setImageResamplingQuality(quality);

	auto t = AffineTransform::translation(-img.getWidth() / 2, -img.getHeight() / 2);

	t = t.followedBy(AffineTransform::rotation(float_Pi * 1.5f));
	t = t.followedBy(AffineTransform::scale((float)area.getWidth() / (float)img.getHeight(), (float)area.getHeight() / (float)img.getWidth()));
	t = t.followedBy(AffineTransform::translation(area.getWidth() / 2 + area.getX(), area.getHeight() / 2 + area.getY()));

	g.drawImageTransformed(img, t);
		
	//g.drawImageWithin(img, area.getX(), area.getY(), area.getWidth(), area.getHeight(), RectanglePlacement::stretchToFit);
	g.restoreState();
}

void FFTHelpers::applyWindow(WindowType t, AudioSampleBuffer& b, bool normalise, int channelIndex)
{
    auto s = b.getNumSamples() / 2;
    auto data = b.getWritePointer(channelIndex);

    applyWindow(t, data, s, normalise);
}

float FFTHelpers::getFreqForLogX(float xPos, float width)
{
	auto lowFreq = 20;
	auto highFreq = 20000.0;

	return lowFreq * pow((highFreq / lowFreq), ((xPos - 2.5f) / (width - 5.0f)));
}

float FFTHelpers::getPixelValueForLogXAxis(float freq, float width)
{
	auto lowFreq = 20;
	auto highFreq = 20000.0;

	return (width - 5) * (log(freq / lowFreq) / log(highFreq / lowFreq)) + 2.5f;
}

juce::PixelARGB Spectrum2D::LookupTable::getColouredPixel(float normalisedInput, bool useAlphaValue)
{
	auto lutValue = data[jlimit(0, LookupTableSize - 1, roundToInt(normalisedInput * (float)LookupTableSize))];
	float a = JUCE_LIVE_CONSTANT_OFF(0.3f);
	auto v = jlimit(0.0f, 1.0f, a + (1.0f - a) * normalisedInput);
	auto r = (float)lutValue.getRed() * v;
	auto g = (float)lutValue.getGreen() * v;
	auto b = (float)lutValue.getBlue() * v;
	
	return PixelARGB(useAlphaValue ? jmax(r, g, b) : 255, (uint8)r, (uint8)g, (uint8)b);
}

void Spectrum2D::LookupTable::setColourScheme(ColourScheme cs)
{
	ColourGradient grad(Colours::black, 0.0f, 0.0f, Colours::white, 1.0f, 1.0f, false);

	if (cs != colourScheme)
	{
		colourScheme = cs;

		switch (colourScheme)
		{
		case ColourScheme::violetToOrange:
		{
			grad.addColour(0.2f, Colour(0xFF537374).withMultipliedBrightness(0.5f));
			grad.addColour(0.4f, Colour(0xFF57339D).withMultipliedBrightness(0.8f));

			grad.addColour(0.6f, Colour(0xFFB35259).withMultipliedBrightness(0.9f));
			grad.addColour(0.8f, Colour(0xFFFF8C00));
			grad.addColour(0.9f, Colour(0xFFC0A252));
			break;
		}
		case ColourScheme::blackWhite: break;
		case ColourScheme::rainbow:
		{
			grad.addColour(0.2f, Colours::blue);
			grad.addColour(0.4f, Colours::green);
			grad.addColour(0.6f, Colours::yellow);
			grad.addColour(0.8f, Colours::orange);
			grad.addColour(0.9f, Colours::red);
			break;
		}
		case ColourScheme::hiseColours:
		{
			grad.addColour(0.33f, Colour(0xff3a6666));
			grad.addColour(0.66f, Colour(SIGNAL_COLOUR));
			break;
		}
		case ColourScheme::preColours:
		{
			grad.addColour(0.33f, Colour(0xff666666));
			grad.addColour(0.66f, Colour(0xff9d629a));
			break;
		}
        default:
            break;
		}

		grad.createLookupTable(data, LookupTableSize);
	}
}

Spectrum2D::LookupTable::LookupTable()
{
	setColourScheme(ColourScheme::violetToOrange);
}

Image Spectrum2D::createSpectrumImage(AudioSampleBuffer& lastBuffer)
{
	TRACE_EVENT("scripting", "create spectrum image");

    auto newImage = Image(Image::ARGB, lastBuffer.getNumSamples(), lastBuffer.getNumChannels(), true);

	Image::BitmapData bd(newImage, Image::BitmapData::writeOnly);

	float stddev = 1.0f;
	float mean = 0.0f;

	if(parameters->standardize)
	{
		size_t rows = lastBuffer.getNumSamples();
	    size_t cols = lastBuffer.getNumChannels();
	    size_t total = rows * cols;

	    // Compute mean
	    float sum = 0.0f;

	    for (int i = 0; i < lastBuffer.getNumChannels(); i++)
	    {
			for(int j = 0; j < lastBuffer.getNumSamples(); j++)
				sum += lastBuffer.getSample(i, j);
		}

	    mean = sum / total;

	    // Compute standard deviation
	    float sq_sum = 0.0f;

		for (int i = 0; i < lastBuffer.getNumChannels(); i++)
	    {
			for(int j = 0; j < lastBuffer.getNumSamples(); j++)
			{
				auto val = lastBuffer.getSample(i, j);
				sq_sum += (val - mean) * (val - mean);
			}
		}
		
	    stddev = std::sqrt(sq_sum / total);

	    // Avoid division by zero
	    float epsilon = 1e-6f;
	    stddev = std::max(stddev, epsilon);
	}

	for(int y = 0; y < lastBuffer.getNumChannels(); y++)
	{
		auto src = lastBuffer.getReadPointer(y);

		for(int x = 0; x < lastBuffer.getNumSamples(); x++)
		{
			auto inputValue = src[x];

			if(parameters->freqGamma != 100)
			{
				float normX = (float)x / lastBuffer.getNumSamples();
				normX = std::pow(normX, (float)parameters->freqGamma * 0.01f);
				normX *= (lastBuffer.getNumSamples());
				auto low = (int)normX;
				auto high = low + 1;
				auto alpha = std::fmod(normX, 1.0f);
				inputValue = Interpolator::interpolateLinear(src[low], src[high], alpha);
			}

			if(parameters->standardize)
			{
				inputValue = (inputValue - mean) / stddev;
			}

			auto lutValue = parameters->lut->getColouredPixel(inputValue, useAlphaChannel);
			auto pp = (PixelARGB*)(bd.getPixelPointer(x, y));
			pp->set(lutValue);
		}
	}

    return newImage;
}



AudioSampleBuffer Spectrum2D::createSpectrumBuffer(bool useFallback)
{
	TRACE_EVENT("scripting", "create spectrum buffer");
    auto fft = juce::dsp::FFT(parameters->order, useFallback);

    auto numSamplesToFill = jmax(0, originalSource.getNumSamples() / parameters->Spectrum2DSize * parameters->oversamplingFactor - 1);

    if (numSamplesToFill == 0)
        return {};

    AudioSampleBuffer b(numSamplesToFill, parameters->Spectrum2DSize / 2);
    b.clear();

	AudioSampleBuffer out(1, parameters->Spectrum2DSize);
	AudioSampleBuffer sb(1, parameters->Spectrum2DSize * 2);

	AudioSampleBuffer window(1, parameters->Spectrum2DSize * 2);

	FloatVectorOperations::fill(window.getWritePointer(0), 1.0f, parameters->Spectrum2DSize);

	FFTHelpers::applyWindow(parameters->currentWindowType, window);

	

	auto size = b.getNumSamples();

	HeapBlock<float> positions;
	positions.calloc(size);

	for(int i = 0; i < size; i++)
	{
		auto normIndex = (float)i / (float)size;
		auto skewedProportionY = holder->getYPosition(normIndex);
		positions[i] = skewedProportionY;
	}


	auto db = (float)parameters->minDb;

	auto minGain = Decibels::decibelsToGain(-1.0f * db, -140.0f);

	NormalisableRange<float> gainRange(minGain, 1.0f);

    for (int i = 0; i < numSamplesToFill; i++)
    {
        auto offset = (i * parameters->Spectrum2DSize) / parameters->oversamplingFactor;

		auto numToCopy = jmin(parameters->Spectrum2DSize, originalSource.getNumSamples() - offset);

        {
			TRACE_EVENT("scripting", "pre FFT");
	        sb.clear();

	        FloatVectorOperations::copy(sb.getWritePointer(0), originalSource.getReadPointer(0, offset), numToCopy);
			FloatVectorOperations::multiply(sb.getWritePointer(0), window.getReadPointer(0), numToCopy);
        }

        {
			TRACE_EVENT("scripting", "perform FFT");
	        fft.performRealOnlyForwardTransform(sb.getWritePointer(0), false);
        }

        {
			TRACE_EVENT("scripting", "post FFT");
	        FFTHelpers::toFreqSpectrum(sb, out);
			FFTHelpers::scaleFrequencyOutput(out, false);
        }



		FloatVectorOperations::copy(b.getWritePointer(i), out.getReadPointer(0), b.getNumSamples());

		auto src = out.getReadPointer(0);
		auto dst = b.getWritePointer(i);

		{
	        TRACE_EVENT("scripting", "scale freq output");

			auto bitmask = (b.getNumSamples()-1);

			for(int i = 0; i < size; i++)
			{
				auto idx = positions[i] * (float)(size-1);

				auto i1 = (int)(idx) & bitmask;
				auto i0 = jmax(i1-1, 0);
				auto i2 = (i1+1) & bitmask;
				auto i3 = (i1+2) & bitmask;
				auto alpha = idx - (float)i1;

				auto dstIndex = size - (i+1);

				float value;

				if(parameters->quality == Graphics::highResamplingQuality)
					value = Interpolator::interpolateCubic(src[i0], src[i1], src[i2], src[i3], alpha);
				else
					value = Interpolator::interpolateLinear<float>(src[i1], src[i2], alpha);

				value = jmax<float>(value, minGain) - minGain;
				
				value = std::pow(value, parameters->getGamma());
				dst[dstIndex] = value;
			}
        }
    }

	auto thisGain = parameters->getGainFactor();

	if(thisGain == 0.0f)
	{
		thisGain = b.getMagnitude(0, b.getNumSamples());

		if(thisGain != 0.0f)
			thisGain = 1.0f / thisGain;
	}

	b.applyGain(thisGain);

    return b;
}

void Spectrum2D::Parameters::set(const Identifier& id, var value, NotificationType n)
{
	jassert(getAllIds().contains(id));

	if (id == Identifier("FFTSize"))
	{
		order = jlimit(7, 13, (int)value);
		Spectrum2DSize = roundToInt(std::pow(2.0, (double)order));
	}
    if(id == Identifier("DynamicRange"))
        minDb = value;
	if (id == Identifier("Oversampling"))
		oversamplingFactor = value;
	if (id == Identifier("Gamma"))
		gammaPercent = jlimit(0, 150, (int)value);
	if (id == Identifier("ColourScheme"))
		lut->setColourScheme((LookupTable::ColourScheme)(int)value);
	if (id == Identifier("WindowType"))
		currentWindowType = (FFTHelpers::WindowType)(int)value;
	if(id == Identifier("FrequencyGamma"))
		freqGamma = jlimit(100, 200, (int)value);
	if(id == Identifier("Standardize"))
		standardize = (bool)value;
	if(id == Identifier("ResamplingQuality"))
	{
		StringArray q("Low", "Mid", "High");
		if(q.contains(value.toString()))
			quality = (Graphics::ResamplingQuality)(int)q.indexOf(value.toString());
	}
	if (id == Identifier("GainFactor"))
	{
		gainFactorDb = (int)value;
	}
	if (n != dontSendNotification)
		notifier.sendMessage(n, id, value);
}

var Spectrum2D::Parameters::get(const Identifier& id) const
{
	jassert(getAllIds().contains(id));

	if (id == Identifier("FFTSize"))
		return order;
    if (id == Identifier("DynamicRange"))
        return minDb;
	if (id == Identifier("Oversampling"))
		return oversamplingFactor;
	if (id == Identifier("ColourScheme"))
		return (int)lut->colourScheme;
	if (id == Identifier("GainFactor"))
		return gainFactorDb;
	if (id == Identifier("Gamma"))
		return gammaPercent;
	if( id == Identifier("FrequencyGamma"))
		return freqGamma;
	if(id == Identifier("Standardize"))
		return standardize;
	if (id == Identifier("ResamplingQuality"))
	{
		StringArray q("Low", "Mid", "High");
		return q[(int)quality];
	}
	if (id == Identifier("WindowType"))
		return (int)currentWindowType;

	return 0;
}

void Spectrum2D::Parameters::saveToJSON(var v) const
{
	if (auto dyn = v.getDynamicObject())
	{
		for (auto id : getAllIds())
			dyn->setProperty(id, get(id));
	}
}

void Spectrum2D::Parameters::loadFromJSON(const var& v)
{
	for (auto id : getAllIds())
	{
		if (v.hasProperty(id))
			set(id, v.getProperty(id, ""), dontSendNotification);
	}

	notifier.sendMessage(sendNotificationAsync, "Allofem", var());
}

juce::Array<juce::Identifier> Spectrum2D::Parameters::getAllIds()
{
	static const Array<Identifier> ids =
	{
		Identifier("FFTSize"),
		Identifier("DynamicRange"),
		Identifier("Oversampling"),
		Identifier("ColourScheme"),
		Identifier("GainFactor"),
		Identifier("ResamplingQuality"),
		Identifier("Gamma"),
		Identifier("Standardize"),
		Identifier("FrequencyGamma"),
		Identifier("WindowType")
	};
	
	return ids;
}

Spectrum2D::Parameters::Editor::Editor(Parameters::Ptr p) :
	param(p)
{
	claf = new GlobalHiseLookAndFeel();

	setName("Spectrogram Properties");

	addEditor("FFTSize");
	addEditor("Oversampling");
	addEditor("WindowType");
    addEditor("DynamicRange");
	addEditor("ColourScheme");
	addEditor("Gamma");
	addEditor("Standardize");
	addEditor("FrequencyGamma");
	addEditor("ResamplingQuality");
	addEditor("GainFactor");

	setSize(450, RowHeight * editors.size() + 60);
}

void Spectrum2D::Parameters::Editor::addEditor(const Identifier& id)
{
	auto cb = new ComboBox();
	cb->setName(id.toString());

	cb->setLookAndFeel(claf);
	GlobalHiseLookAndFeel::setDefaultColours(*cb);
	
	if (id == Identifier("FFTSize"))
	{
		for (int i = 7; i < 14; i++)
		{
			auto id = i + 1;
			auto pow = std::pow(2, i);
			cb->addItem(String(pow), id);
		}
	}
    if(id == Identifier("DynamicRange"))
    {
        cb->addItem("60dB", 61);
        cb->addItem("80dB", 81);
        cb->addItem("100dB", 101);
        cb->addItem("110dB", 111);
        cb->addItem("120dB", 121);
        cb->addItem("130dB", 131);
    }
	if (id == Identifier("ColourScheme"))
	{
		cb->addItemList(LookupTable::getColourSchemes(), 1);
	}
	if (id == Identifier("Oversampling"))
	{
		cb->addItem("1x", 2);
		cb->addItem("2x", 3);
		cb->addItem("4x", 5);
		cb->addItem("8x", 9);
	}
	if (id == Identifier("WindowType"))
	{
		for (auto w : FFTHelpers::getAvailableWindowTypes())
			cb->addItem(FFTHelpers::getWindowType(w), (int)w + 1);
	}
	if (id == Identifier("Gamma"))
	{
		cb->addItem("12%", 13);
		cb->addItem("25%", 26);
		cb->addItem("33%", 34);
        cb->addItem("50%", 51);
		cb->addItem("66%", 67);
        cb->addItem("75%", 76);
        cb->addItem("100%", 101);
        cb->addItem("125%", 126);
        cb->addItem("150%", 151);
		
	}
	if(id == Identifier("ResamplingQuality"))
	{
		cb->addItem("Low", 1);
		cb->addItem("Mid", 2);
		cb->addItem("High", 3);
	}
	if(id == Identifier("Standardize"))
	{
		
	}
	if(id == Identifier("FrequencyGamma"))
	{
		cb->addItem("100%", 101);
		cb->addItem("110%", 111);
		cb->addItem("120%", 121);
		cb->addItem("130%", 131);
		cb->addItem("140%", 141);
	}
	if(id == Identifier("Standardize"))
	{
		cb->addItem("No", 1);
		cb->addItem("Yes", 2);
	}
	if (id == Identifier("GainFactor"))
	{
		cb->addItem("Auto", 1001);
		cb->addItem("0dB",  1);
		cb->addItem("+6dB", 7);
		cb->addItem("+12dB", 13);
		cb->addItem("+18dB", 14);
	}

	cb->setSelectedId((int)param->get(id)+1, dontSendNotification);

	addAndMakeVisible(cb);
	editors.add(cb);
	cb->addListener(this);

	auto l = new Label();
	l->setEditable(false);
	l->setFont(GLOBAL_FONT());
	l->setText(id.toString(), dontSendNotification);
	l->setColour(Label::ColourIds::textColourId, Colours::white);

	addAndMakeVisible(l);
	labels.add(l);
}

void Spectrum2D::Parameters::Editor::comboBoxChanged(ComboBox* comboBoxThatHasChanged)
{
	auto id = Identifier(comboBoxThatHasChanged->getName());
	auto v = comboBoxThatHasChanged->getSelectedId() - 1;

	param->set(id, v, sendNotificationSync);
	repaint();
}

void Spectrum2D::Parameters::Editor::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF222222));
	auto b = getLocalBounds().removeFromBottom(60);

	auto specArea = b.reduced(12);
	auto textArea = specArea.removeFromTop(13);
	auto range = (int)param->get("DynamicRange");

	auto parts = (float)specArea.getWidth() / (float)(range / 10);
	auto tparts = (float)textArea.getWidth() / (float)(range / 10);

	auto meterArea = specArea.removeFromTop(8).toFloat();

	g.setColour(Colours::white.withAlpha(0.8f));

	g.setFont(GLOBAL_FONT().withHeight(12.0f));

	for (int i = 0; i < range; i += 10)
	{
		auto mm = meterArea.removeFromLeft(parts);
		g.drawVerticalLine(mm.getX(), meterArea.getY(), meterArea.getBottom());

		auto tm = textArea.removeFromLeft(tparts).toFloat();

		String s;
		s << "-" << String(range - i) << "dB";
		g.drawText(s, tm, Justification::centredLeft);
	}

	for (int i = 0; i < specArea.getWidth(); i+= 2)
	{
		auto ninput = (float)i / (float)specArea.getWidth();
		auto p = param->lut->getColouredPixel(ninput, true);

		Colour c(p.getNativeARGB());
		g.setColour(c);
		g.fillRect(specArea.getX() + i, specArea.getY(), 3, specArea.getHeight());
	}
}

void Spectrum2D::Parameters::Editor::resized()
{
	auto b = getLocalBounds();
	
	b.removeFromLeft(12);

	for (int i = 0; i < editors.size(); i++)
	{
		auto r = b.removeFromTop(RowHeight);
		labels[i]->setBounds(r.removeFromLeft(128));
		editors[i]->setBounds(r);
	}	
}

SemanticVersionChecker::SemanticVersionChecker(const std::array<int, 3>& oldVersion_, const std::array<int, 3>& newVersion_)
{
    newVersion.majorVersion = newVersion_[0];
	newVersion.minorVersion = newVersion_[1];
	newVersion.patchVersion = newVersion_[2];
	newVersion.validVersion = true;

	oldVersion.majorVersion = oldVersion_[0];
	oldVersion.minorVersion = oldVersion_[1];
	oldVersion.patchVersion = oldVersion_[2];
	oldVersion.validVersion = true;
}

SemanticVersionChecker::SemanticVersionChecker(const std::array<int, 4>& oldVersion_, const std::array<int, 4>& newVersion_)
{
	newVersion.majorVersion = newVersion_[0];
	newVersion.minorVersion = newVersion_[1];
	newVersion.patchVersion = newVersion_[2];
	newVersion.buildNumber = newVersion_[3];
	newVersion.validVersion = true;

	oldVersion.majorVersion = oldVersion_[0];
	oldVersion.minorVersion = oldVersion_[1];
	oldVersion.patchVersion = oldVersion_[2];
	oldVersion.buildNumber = oldVersion_[3];
	oldVersion.validVersion = true;
}

SemanticVersionChecker::SemanticVersionChecker(const String& oldVersion_, const String& newVersion_)
{
	parseVersion(oldVersion, oldVersion_);
	parseVersion(newVersion, newVersion_);
}

bool SemanticVersionChecker::isMajorVersionUpdate() const
{ return newVersion.majorVersion > oldVersion.majorVersion; }

bool SemanticVersionChecker::isMinorVersionUpdate() const
{ return newVersion.minorVersion > oldVersion.minorVersion; }

bool SemanticVersionChecker::isPatchVersionUpdate() const
{ return newVersion.patchVersion > oldVersion.patchVersion; }

bool SemanticVersionChecker::isBuildNumberUpdate() const
{ return newVersion.buildNumber > oldVersion.buildNumber; }

bool SemanticVersionChecker::oldVersionNumberIsValid() const
{ return oldVersion.validVersion; }

bool SemanticVersionChecker::newVersionNumberIsValid() const
{ return newVersion.validVersion; }

void SemanticVersionChecker::parseVersion(VersionInfo& info, const String& v)
{
	const String sanitized = v.replace("v", "", true);
	StringArray a = StringArray::fromTokens(sanitized, ".", "");

	if (a.size() != 3 && a.size() != 4)
	{
		info.validVersion = false;
		return;
	}
	else
	{
		info.majorVersion = a[0].getIntValue();
		info.minorVersion = a[1].getIntValue();
		info.patchVersion = a[2].getIntValue();

		if (a.size() == 4)
			info.buildNumber = a[3].getIntValue();

		info.validVersion = true;
	}
}

bool SemanticVersionChecker::isUpdate() const
{
    if (newVersion.majorVersion > oldVersion.majorVersion)
        return true;
    else if (newVersion.majorVersion < oldVersion.majorVersion)
        return false;
    else
    {
        if (newVersion.minorVersion > oldVersion.minorVersion)
            return true;
        else if (newVersion.minorVersion < oldVersion.minorVersion)
            return false;
        else
        {
            if (newVersion.patchVersion > oldVersion.patchVersion)
                return true;
            else if (newVersion.patchVersion < oldVersion.patchVersion)
                return false;
            else
            {
                if (newVersion.buildNumber > oldVersion.buildNumber)
                    return true;
                else
                    return false;
            }
        }
    }
}

double MasterClock::getBpmToUse(double hostBpm, double internalBpm) const
{
	if (hostBpm <= 0.0 && internalBpm <= 0.0)
		return 120.0;
	if (hostBpm <= 0.0)
		return internalBpm;
	if (internalBpm <= 0.0)
		return hostBpm;
	
	if (linkBpmToSync)
		return shouldPreferInternal() ? internalBpm : hostBpm;

	return internalBpm;
}


struct TextEditorWithAutocompleteComponent::Autocomplete: public Component,
                                public ScrollBar::Listener,
                                public ComponentMovementWatcher
{
    struct Item
    {
        String displayString;
    };
    
    ScrollBar sb;
    ScrollbarFader fader;
       
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& details)
    {
        sb.mouseWheelMove(e, details);
    }
    
    void scrollBarMoved (ScrollBar* scrollBarThatHasMoved,
                                 double newRangeStart) override
    {
        repaint();
    }
    
    Font f;
    
    void componentMovedOrResized (bool wasMoved, bool wasResized) override
    {
        dismiss();
    }

    /** This callback happens when the component's top-level peer is changed. */
    void componentPeerChanged() {};

    /** This callback happens when the component's visibility state changes, possibly due to
        one of its parents being made visible or invisible.
    */
    void componentVisibilityChanged() override
    {
        if(getComponent()->isShowing())
            dismiss();
    }
    
    Autocomplete(TextEditorWithAutocompleteComponent& p, int maxItemsToShow=4):
      ComponentMovementWatcher(dynamic_cast<Component*>(&p)),
      parent(&p),
	  itemsToShow(maxItemsToShow),
      sb(true)
    {
        f = parent->getTextEditor()->getFont();
        
        sb.addListener(this);
        addAndMakeVisible(sb);
        fader.addScrollBarToAnimate(sb);

        for(auto& i: p.autocompleteItems)
            allItems.add({i});

        sb.setSingleStepSize(0.2);
        
        auto& ed = *parent->getTextEditor();
        
        update(ed.getText());
        
        setSize(jmax(300, ed.getWidth() + 20), TextEditorWithAutocompleteComponent::ItemHeight * itemsToShow + 5 + 20);
        
        setWantsKeyboardFocus(true);

		auto pp = getParentAsComponent()->findParentComponentOfClass<Parent>();

		Component* top = nullptr;

		if(pp != nullptr)
		{
			if(pp->isTopLevel())
				top = dynamic_cast<Component*>(pp);
		}
		
#if !HISE_NO_GUI_TOOLS
        if(top == nullptr)
			top = TopLevelWindowWithOptionalOpenGL::findRoot(getParentAsComponent());
#endif

        if(top == nullptr)
            top = getParentAsComponent()->getTopLevelComponent();

        top->addChildComponent(this);
        auto topLeft = top->getLocalArea(&ed, ed.getLocalBounds()).getTopLeft();
        
        setTopLeftPosition(topLeft.getX() - 10, topLeft.getY() + ed.getHeight());

#if JUCE_DEBUG
        setVisible(true);
#else
        Desktop::getInstance().getAnimator().fadeIn(this, 150);
#endif
        
    }
    
    ~Autocomplete()
    {
        setComponentEffect(nullptr);
    }

	const int itemsToShow;
    int selectedIndex = 0;
    
    void mouseDown(const MouseEvent& e) override
    {
        auto newIndex = sb.getCurrentRangeStart() + (e.getPosition().getY() - 15) / ItemHeight;
        
        if(isPositiveAndBelow(newIndex, items.size()))
            setSelectedIndex(newIndex, sendNotification);
    }
    
    void mouseDoubleClick(const MouseEvent& e) override
    {
        setAndDismiss();
    }
    
    bool inc(bool next)
    {
        auto newIndex = selectedIndex + (next ? 1 : -1);
        
        if(isPositiveAndBelow(newIndex, items.size()))
        {
            setSelectedIndex(newIndex, sendNotification);
            return true;
        }
        
        return false;
    }
    
    bool keyPressed(const KeyPress& k)
    {
        if(k == KeyPress::upKey)
            return inc(false);
        if(k == KeyPress::downKey)
            return inc(true);
        if(k == KeyPress::escapeKey)
            return dismiss();
        if(k == KeyPress::returnKey ||
           k == KeyPress::tabKey)
            return setAndDismiss();
        
        return false;
    }
    
    void setSelectedIndex(int index, NotificationType n)
    {
        selectedIndex = index;
        
        if(!sb.getCurrentRange().contains(selectedIndex))
        {
            if(sb.getCurrentRange().getStart() > selectedIndex)
                sb.setCurrentRangeStart(selectedIndex);
            else
                sb.setCurrentRangeStart(selectedIndex - 3);
        }
        
		if(n != dontSendNotification)
			parent.get()->autoCompleteItemSelected(selectedIndex, items[selectedIndex].displayString);

        repaint();
    }
    
    void resized() override
    {
        sb.setBounds(getLocalBounds().reduced(10).removeFromRight(16).reduced(1));
    }

	LookAndFeelMethods laf;

    void paint(Graphics& g) override
    {
        auto r = sb.getCurrentRange();
		auto offset = roundToInt(r.getStart());
		auto thisIndex = selectedIndex - offset;

		StringArray thisItems;

		LookAndFeelMethods* lafToUse = &laf;

		if(parent != nullptr)
		{
			auto plaf = dynamic_cast<LookAndFeelMethods*>(&dynamic_cast<Component*>(parent.get())->getLookAndFeel());

			if(plaf != nullptr)
				lafToUse = plaf;
		}

		if(!items.isEmpty())
		{
			for(int i = 0; i < itemsToShow; i++)
			{
				thisItems.add(items[i + offset].displayString);
			}
		}

		lafToUse->drawAutocompleteBackground(g, *parent->getTextEditor(), getLocalBounds().toFloat(), thisItems, thisIndex);
    }
    
    bool setAndDismiss()
    {
        auto newTextAfterComma = items[selectedIndex].displayString;
        auto ed = parent->getTextEditor();
        
        String nt = ed->getText();
            
        if(nt.containsChar(','))
        {
            nt = nt.upToLastOccurrenceOf(",", false, false);
            nt << ", " << newTextAfterComma;
        }
        else
            nt = newTextAfterComma;
        
		ed->setText("", false);
        ed->setText(nt, true);
        
        return dismiss();
    }
    
    bool dismiss()
    {
        SafeAsyncCall::call<TextEditorWithAutocompleteComponent>(*parent, [](TextEditorWithAutocompleteComponent& ti)
        {
            ti.dismissAutocomplete();
            ti.getTextEditor()->grabKeyboardFocusAsync();
        });
        
        return true;
    }

    Component* getParentAsComponent()
    {
	    return dynamic_cast<Component*>(parent.get());
    }

    void update(const String& currentText)
    {
        auto search = currentText.fromLastOccurrenceOf(",", false, false).toLowerCase().trim();
        
        items.clear();
        
        for(const auto& i: allItems)
        {
            if(search.isEmpty() || i.displayString.toLowerCase().contains(search))
            {
                items.add(i);
            }
        }
        
        sb.setRangeLimits(0.0, (double)items.size());
        sb.setCurrentRange(0.0, (double)itemsToShow);
        setSelectedIndex(0, dontSendNotification);
        
        if(items.isEmpty())
            dismiss();
    }
    
    Array<Item> allItems;
    Array<Item> items;
    
    WeakReference<TextEditorWithAutocompleteComponent> parent;
};

void TextEditorWithAutocompleteComponent::LookAndFeelMethods::drawAutocompleteBackground(Graphics& g, TextEditor& te,
	Rectangle<float> b, const StringArray& itemToShow, int selectedIndex)
{
	b = b.reduced(10.0f);
	        
	DropShadow sh;
	sh.colour = Colours::black.withAlpha(0.7f);
	sh.radius = 10;
	sh.drawForRectangle(g, b.toNearestInt());
	            
	b.reduced(2.0f);
	g.setColour(Colour(0xFF222222));
	g.fillRoundedRectangle(b, 5.0f);
	g.setColour(Colours::white.withAlpha(0.3f));
	g.drawRoundedRectangle(b, 5.0f, 2.0f);
	        
	b.reduced(5.0f);
	b.removeFromLeft(10.0f);
	b.removeFromTop(2.5f);
	        
	g.setFont(te.getFont());
	        
	if(itemToShow.isEmpty())
	{
		g.setColour(Colours::white.withAlpha(0.1f));
		g.drawText("No items found", b, Justification::centred);
	}
	else
	{
		auto f = te.findParentComponentOfClass<TextEditorWithAutocompleteComponent>();

		for(int i = 0; i < itemToShow.size(); i++)
			drawAutocompleteItem(g, *f, itemToShow[i], b.removeFromTop(ItemHeight).toFloat(), i == selectedIndex);			
	}
}

void TextEditorWithAutocompleteComponent::LookAndFeelMethods::drawAutocompleteItem(Graphics& g, TextEditorWithAutocompleteComponent& parent, const String& itemName, Rectangle<float> itemBounds, bool selected)
{
	g.setColour(Colours::white.withAlpha(0.6f));

	if (selected)
	{
		g.fillRoundedRectangle(itemBounds.withX(10.0f).reduced(3.0f, 1.0f), 3.0f);
		g.setColour(Colours::black.withAlpha(0.8f));
	}

	g.drawText(itemName, itemBounds, Justification::left);
}

void TextEditorWithAutocompleteComponent::textEditorReturnKeyPressed(TextEditor& e)
{
	if(auto ac = getCurrentAutocomplete())
		ac->setAndDismiss();
}

void TextEditorWithAutocompleteComponent::textEditorEscapeKeyPressed(TextEditor& e)
{
	if(currentAutocomplete != nullptr)
		dismissAutocomplete();
	else
		currentAutocomplete = new Autocomplete(*this, itemsToShow);
}

bool TextEditorWithAutocompleteComponent::AutocompleteNavigator::keyPressed(const KeyPress& k, Component* originatingComponent)
{
    if(k == KeyPress::tabKey)
    {
        if(parent.currentAutocomplete != nullptr)
			parent.dismissAutocomplete();

	    parent.getTextEditor()->moveKeyboardFocusToSibling(true);
        return true;
    }

    if(parent.currentAutocomplete == nullptr)
		return false;

	if(auto ac = parent.getCurrentAutocomplete())
	{
		if(k == KeyPress::upKey)
			return ac->inc(false);
		if(k == KeyPress::downKey)
			return ac->inc(true);
	}
        
	return false;
}

TextEditorWithAutocompleteComponent::Autocomplete* TextEditorWithAutocompleteComponent::getCurrentAutocomplete()
{
	return dynamic_cast<Autocomplete*>(currentAutocomplete.get());
}

bool TextEditorWithAutocompleteComponent::isAutocomplete(Component* c)
{
	return dynamic_cast<Autocomplete*>(c) != nullptr;
}

void ModulationDisplayValue::clipTo0To1()
{
	normalisedValue = jlimit(0.0, 1.0, normalisedValue);
	addValue = jlimit(0.0, 1.0, scaledValue + addValue) - scaledValue;
	modulationRange.setStart(jlimit(0.0, 1.0, modulationRange.getStart()));
	modulationRange.setEnd(jlimit(0.0, 1.0, modulationRange.getEnd()));
}

String ValueToTextConverter::getTextForValue(double v) const
{
	if(!active)
		return String(v, 0);

	if(customConverter != nullptr)
		return customConverter->getText(v);

	if(hasValueNames())
	{
		auto snapped = valueNameRange.snapToLegalValue(v);
		auto normalised = (snapped - valueNameRange.start) / (valueNameRange.end - valueNameRange.start);

		// The offset compensates for rounding errors
		auto idx = (int)std::floor(normalised * (double)valueNames.size() + 1e-6);
		return valueNames[jlimit(0, valueNames.size() - 1, idx)];
	}

	if(!itemList.isEmpty())
	{
		auto idx = jlimit<int>(0, itemList.size(), roundToInt(v));
		return itemList[idx];
	}

	if(valueToTextFunction)
		return valueToTextFunction(v);

	auto numDecimalPlaces = jlimit(0, 4, roundToInt(log10(stepSize) * -1.0));
	String valueString(v, numDecimalPlaces);
	valueString << suffix;
	return valueString;
}

double ValueToTextConverter::getValueForText(const String& v) const
{
	if(!active)
		return v.getDoubleValue();

	if(customConverter != nullptr)
		return customConverter->getValue(v);

	if(hasValueNames())
	{
		auto idx = valueNames.indexOf(v.trim(), true);

		if(idx == -1)
			return v.getDoubleValue();

		auto offset = (valueNameRange.end - valueNameRange.start) * (double)idx / (double)valueNames.size();
		auto interval = valueNameRange.interval;

		if(interval > 0.0)
			offset = std::ceil(offset / interval - 1e-6) * interval;

		return valueNameRange.snapToLegalValue(valueNameRange.start + offset);
	}

	if(!itemList.isEmpty())
		return (double)itemList.indexOf(v);

	if(textToValueFunction)
		return textToValueFunction(v);

	return v.getDoubleValue();
}

ValueToTextConverter ValueToTextConverter::createForOptions(const StringArray& options)
{
	ValueToTextConverter vtc;
	vtc.active = true;
	vtc.itemList = options;
	return vtc;
}

ValueToTextConverter ValueToTextConverter::createForValueNames(const StringArray& names, NormalisableRange<double> range)
{
	ValueToTextConverter vtc;
	vtc.active = true;
	vtc.valueNames = names;
	vtc.valueNameRange = range;
	vtc.stepSize = range.interval;
	return vtc;
}

ValueToTextConverter ValueToTextConverter::createForMode(const String& modeString)
{
	ValueToTextConverter vtc;
		
#define FUNC(x) if(modeString == #x) { vtc.active = true; vtc.valueToTextFunction = ConverterFunctions::x; vtc.textToValueFunction = InverterFunctions::x; }

	FUNC(Frequency);
	FUNC(Time);
	FUNC(TempoSync);
	FUNC(Pan);
	FUNC(NormalizedPercentage);
	FUNC(Decibel);
	FUNC(Semitones);

#undef FUNC

	return vtc;
}

ValueToTextConverter ValueToTextConverter::fromString(const String& converterString)
{
	ValueToTextConverter vtc;

	if(converterString.isNotEmpty())
	{
		if(getAvailableTextConverterModes().contains(converterString))
			return createForMode(converterString);

#if HI_ZSTD_INCLUDED
			zstd::ZDefaultCompressor comp;

			MemoryBlock mb;
			mb.fromBase64Encoding(converterString);
			ValueTree v;

			comp.expand(mb, v);

			vtc.active = (bool)v["active"];

			

			vtc.itemList = StringArray::fromLines(v["items"].toString().trim());
			vtc.itemList.removeEmptyStrings();

			vtc.valueNames = StringArray::fromLines(v["valueNames"].toString().trim());
			vtc.valueNames.removeEmptyStrings();
			vtc.valueNameRange.start = (double)v.getProperty("nameStart", 0.0);
			vtc.valueNameRange.end = (double)v.getProperty("nameEnd", 1.0);
			vtc.valueNameRange.interval = (double)v.getProperty("nameStep", 0.0);

#define FUNC(x) if(v.getProperty("function", "").toString() == #x) { vtc.valueToTextFunction = ConverterFunctions::x; vtc.textToValueFunction = InverterFunctions::x; }
			FUNC(Frequency);
			FUNC(Time);
			FUNC(TempoSync);
			FUNC(Pan);
			FUNC(NormalizedPercentage);
#undef FUNC
#else
		// You haven't included zstd here...
		jassertfalse;
#endif
	}
		
	return vtc;
}

ValueToTextConverter ValueToTextConverter::createForCustomClass(CustomConverter* c)
{
	ValueToTextConverter vtc;
	vtc.active = true;
	vtc.customConverter = c;
	return vtc;
}

StringArray ValueToTextConverter::getAvailableTextConverterModes()
{
	return {
		"Frequency",
		"Time",
		"TempoSync",
		"Pan",
		"NormalizedPercentage",
		"Decibel",
		"Semitones"
	};
}

String ValueToTextConverter::toString() const
{
#if HI_ZSTD_INCLUDED
		ValueTree v("ValueConverter");

		if(customConverter != nullptr)
		{
			// custom converters can't be serialized!
			jassertfalse;
		}

		if(!itemList.isEmpty())
			v.setProperty("items", itemList.joinIntoString("\n"), nullptr);

		if(hasValueNames())
		{
			v.setProperty("valueNames", valueNames.joinIntoString("\n"), nullptr);
			v.setProperty("nameStart", valueNameRange.start, nullptr);
			v.setProperty("nameEnd", valueNameRange.end, nullptr);
			v.setProperty("nameStep", valueNameRange.interval, nullptr);
		}

		v.setProperty("active", active, nullptr);

		if(suffix.isNotEmpty())
			v.setProperty("suffix", suffix, nullptr);
		
#define FUNC(x) if(valueToTextFunction == ConverterFunctions::x) v.setProperty("function", #x, nullptr);

		FUNC(Frequency);
		FUNC(Time);
		FUNC(TempoSync);
		FUNC(Pan);
		FUNC(NormalizedPercentage);

#undef FUNC

		MemoryBlock mb;
		zstd::ZDefaultCompressor comp;
		comp.compress(v, mb);
		return mb.toBase64Encoding();
#else
	// you need to include zstd...
	jassertfalse;
	return {};
#endif
}

void TextEditorWithAutocompleteComponent::showAutocomplete(const String& currentText)
{
    if(useDynamicAutocomplete)
    {
        if(auto hd = dynamic_cast<Component*>(this)->findParentComponentOfClass<Parent>())
            autocompleteItems = hd->getAutocompleteItems(getIdForAutocomplete());
        else
            autocompleteItems = {};
    }
    
	if(!autocompleteItems.isEmpty() && currentAutocomplete == nullptr)
	{
		currentAutocomplete = new Autocomplete(*this, itemsToShow);
	}
	else
	{
		if(currentText.isEmpty())
			currentAutocomplete = nullptr;
		else if (auto ac = getCurrentAutocomplete())
			ac->update(currentText);
	}
}

void TextEditorWithAutocompleteComponent::dismissAutocomplete()
{
	stopTimer();
#if JUCE_DEBUG
    if(currentAutocomplete != nullptr)
		currentAutocomplete->setVisible(false);
#else
    if(currentAutocomplete != nullptr)
		Desktop::getInstance().getAnimator().fadeOut(currentAutocomplete, 150);
#endif
	currentAutocomplete = nullptr;
}

}
