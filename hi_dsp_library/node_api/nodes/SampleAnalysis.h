/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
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
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace scriptnode
{
namespace sample_analysis
{
using namespace juce;
using namespace hise;
using snex::ExternalData;
using Buffer = MultiChannelAudioBuffer;
using Scope = Buffer::AnalysisScope;
using Layout = Buffer::AnalysisLayout;
using View = Buffer::AnalysisView;

static constexpr int Temporary = Buffer::Temporary;
static constexpr int Resident = Buffer::Resident;
static constexpr int Persistent = Buffer::Persistent;

/** Iterates a stable set of loaded references on the calling thread. The innermost source and
    publication request are restored by the frame destructor before the lock is released. */
struct Sources
{
	/** Bind once per invocation. A nested call inherits the parent's write lock and resolved sample. */
	void start(const ExternalData& ed)
	{
		if (ed.dataType != ExternalData::DataType::AudioFile || ed.obj == nullptr)
			return;

		parent = static_cast<Buffer*>(ed.obj);
		lock.emplace(parent->getDataLock());
		input = ed;
	}

	/** End the previous temporary session and select the next valid, distinct file. */
	bool next()
	{
		frame.close();
		if (parent == nullptr || frame.error != Scope::None || input.data == nullptr)
			return false;

		if (!input.isXYZ())
		{
			if (cursor != 0)
				return false;

			++cursor;
			file = input;
			return valid() && parent->beginAnalysis(frame, nullptr);
		}

		auto items = static_cast<const Buffer::XYZItem*>(input.data);
		while (cursor < input.numSamples)
		{
			auto ref = items[cursor++].data.get();
			if (ref == nullptr || ref->r.failed())
				continue;

			file = input;
			file.isXYZAudioData = 0;
			file.data = ref->buffer.getArrayOfWritePointers();
			file.numChannels = ref->buffer.getNumChannels();
			file.numSamples = ref->buffer.getNumSamples();
			file.sampleRate = ref->sampleRate;
			if (!valid())
				continue;

			try
			{
				if (visited.insert(ref).second)
					return parent->beginAnalysis(frame, ref);
			}
			catch (const std::bad_alloc&)
			{
				frame.fail(Scope::Allocation);
				return false;
			}
		}

		return false;
	}

private:
	/** Reject empty or invalid descriptors before calculating a block length. */
	bool valid() const noexcept
	{
		if (file.numSamples <= 0 || file.numChannels <= 0 || file.numChannels > NUM_MAX_CHANNELS
		    || file.data == nullptr || !std::isfinite(file.sampleRate) || file.sampleRate <= 0.0)
			return false;

		for (int c = 0; c < file.numChannels; ++c)
			if (static_cast<float**>(file.data)[c] == nullptr)
				return false;

		return true;
	}

	std::optional<SimpleReadWriteLock::ScopedWriteLock> lock;
	Buffer* parent = nullptr;
	std::unordered_set<Buffer::SampleReference*> visited;
	ExternalData input;
	int cursor = 0;

public:
	ExternalData file;
	Scope frame;
};
}
}
