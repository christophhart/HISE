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


snex::Types::PolyHandler::ScopedPrepareError::ScopedPrepareError(PolyHandler* handler) noexcept : owner(handler)
{
	if (owner == nullptr)
		return;

#if JUCE_DEBUG
	// Claim before reading the non-atomic destination. Only the outermost scope releases it.
	void* expected = nullptr;
	auto current = juce::Thread::getCurrentThreadId();
	if (!owner->prepareThread.compare_exchange_strong(expected, current) && expected != current)
	{
		jassertfalse;
		owner = nullptr;
		return;
	}
#endif

	if (owner->prepareErrors == nullptr)
		owner->prepareErrors = &storage;
	else
		active = owner->prepareErrors;
}

snex::Types::PolyHandler::ScopedPrepareError::~ScopedPrepareError() noexcept
{
	if (owner == nullptr || !isOutermost())
		return;

#if JUCE_DEBUG
	jassert(owner->prepareThread.load() == juce::Thread::getCurrentThreadId());
#endif
	owner->prepareErrors = nullptr;
#if JUCE_DEBUG
	owner->prepareThread = nullptr;
#endif
}

int snex::Types::PolyHandler::getNumPrepareErrors() const noexcept
{
#if JUCE_DEBUG
	if (!canPrepareOnCurrentThread())
	{
		jassertfalse;
		return 0;
	}
#endif
	return prepareErrors != nullptr ? prepareErrors->getNumErrors() : 0;
}

void snex::Types::PolyHandler::reportError(const scriptnode::Error& error) noexcept
{
#if JUCE_DEBUG
	if (prepareThread.load() != juce::Thread::getCurrentThreadId())
	{
		// A valid handler requires an active destination on this thread.
		jassertfalse;
		return;
	}
#endif
	if (prepareErrors != nullptr && !error.isOk())
		prepareErrors->add(error);
}

void snex::Types::PrepareSpecs::reportError(int type, int expected, int actual) const noexcept
{
	if (voiceIndex == nullptr) return;

	scriptnode::Error error;
	error.error = type;
	error.expected = expected;
	error.actual = actual;
	voiceIndex->reportError(error);
}

namespace scriptnode
{
void Error::throwError(ErrorCode code, int expected_ /*= 0*/, int actual_ /*= 0*/)
{
	Error e;
	e.error = code;
	e.expected = expected_;
	e.actual = actual_;

	throw e;
}

#if !THROW_SCRIPTNODE_ERRORS
Error DynamicLibraryErrorStorage::currentError = Error();
#endif

}
