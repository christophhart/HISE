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

/** Common non-owning bookkeeping used by typed C++ writers and erased SNEX writers. */
struct Cursor
{
	/** Bind only to a matching active publication. No descriptor survives a source change. */
	void bind(const ExternalData& ed, int key, Layout type) noexcept
	{
		if (scope != nullptr)
			scope->detachWriter();

		count = segments = 0;
		pending = false;
		if (ed.obj == nullptr || ed.isXYZ() || ed.dataType != ExternalData::DataType::AudioFile)
			return;

		auto target = static_cast<Buffer*>(ed.obj)->getAnalysisScope();
		if (target == nullptr)
			return;

		if (!target->accepting || target->writer != nullptr || target->key != key
		    || target->layout.elementSize != type.elementSize || target->layout.elementAlignment != type.elementAlignment
		    || target->layout.segmented != type.segmented)
		{
			target->fail(Scope::InvalidWriter);
			return;
		}

		scope = target;
		target->writer = &scope;
	}

	/** Mark the entire invocation failed. The first reason wins. */
	void fail(Scope::Error reason = Scope::Producer) noexcept
	{
		if (scope != nullptr)
			scope->fail(reason);
	}

	/** Check before dereferencing or advancing, without overflowing a signed cursor. */
	bool canWrite(int n, int capacity) noexcept
	{
		if (scope == nullptr || scope->error != Scope::None)
			return false;

		if (scope->requested || n < 0 || count > capacity || n > capacity - count
		    || capacity > INT_MAX / scope->layout.elementSize)
		{
			fail(Scope::InvalidOutput);
			return false;
		}

		return true;
	}

	/** Mark even a zero-length prefix as a completed result. */
	void advance(int n, int capacity) noexcept
	{
		if (canWrite(n, capacity))
		{
			count += n;
			pending = true;
		}
	}

	/** Check the requested number of segments before adding the sentinel slot. */
	bool startSegments(int n) noexcept
	{
		if (scope == nullptr || scope->error != Scope::None)
			return false;

		if (n < 0 || n >= INT_MAX / (int)sizeof(int) || segments != 0 || scope->requested)
		{
			fail(Scope::InvalidOutput);
			return false;
		}

		segments = 1;
		return true;
	}

	/** Append one boundary, including an empty segment. */
	void endSegment(int* offsets, int size) noexcept
	{
		if (scope == nullptr || scope->error != Scope::None)
			return;

		if (segments == 0 || segments >= size || scope->requested)
			return fail(Scope::InvalidOutput);

		offsets[segments++] = count;
		pending = true;
	}

	/** Request a synchronous copy after reset, never allocate here. */
	void request(const void* data, int capacity, const int* offsets, int size) noexcept
	{
		if (!pending || !canWrite(0, capacity))
			return;

		if (scope->layout.segmented && (segments == 0 || segments != size || offsets[size - 1] != count))
			return fail(Scope::InvalidOutput);

		scope->request = { data, offsets, count, size == 0 ? 0 : size - 1 };
		scope->requested = true;
		pending = false;
	}

	Scope* scope = nullptr;
	int count = 0;
	int segments = 0;
	int pending = 0;
};

struct NoOffsets {};

template <class T> constexpr bool isElement = std::is_standard_layout_v<T> && std::is_trivially_copyable_v<T>
	&& std::is_trivially_destructible_v<T> && !std::is_pointer_v<T> && !std::is_const_v<T>
	&& (std::is_same_v<T, int> || std::is_same_v<T, float> || std::is_same_v<T, double>
	    || (std::is_class_v<T> && std::is_aggregate_v<T>)) && alignof(T) <= 16 && sizeof(T) <= INT_MAX;

template <class T, int N, int A> constexpr bool isElement<snex::Types::span<T, N, A>> = isElement<T>
	&& std::is_trivially_copyable_v<snex::Types::span<T, N, A>> && alignof(snex::Types::span<T, N, A>) <= 16;

template <class T, int Index, bool Segmented> struct AnalysisWriter
{
	static_assert(isElement<T>, "Expected a self-contained numerical analysis element");
	static constexpr Layout layout { sizeof(T), alignof(T), Segmented };

	/** Construct a persistent owner without allocating payload storage. */
	AnalysisWriter() = default;
	/** Revoke any outstanding request before releasing the owning heaps. */
	~AnalysisWriter()
	{
		if (cursor.scope != nullptr)
		{
			cursor.fail(Scope::InvalidWriter);
			cursor.scope->detachWriter();
		}
	}

	/** Reset the write position while retaining preallocated capacity. */
	void setExternalData(const ExternalData& ed, int) { cursor.bind(ed, Index, layout); }
	/** Access persistent scratch. Check size after every resize. */
	snex::Types::heap<T>& getData() { return data; }
	/** Get the next slot, or a discard element after failure. */
	T& getCurrentElement() { return cursor.canWrite(1, data.size()) ? data[cursor.count] : discard; }
	/** Commit n written slots to the valid prefix. */
	void flushElements(int n = 1) { cursor.advance(n, data.size()); }
	/** Abort this invocation, including nested and subsequent sources. */
	void fail() { cursor.fail(); }

	/** Allocate the offset table during setup. */
	void setNumSegments(int n)
	{
		static_assert(Segmented, "setNumSegments requires a segmented writer");
		if (cursor.startSegments(n))
		{
			offsets.setSize(n + 1);
			if (offsets.size() != n + 1)
				return cursor.fail(Scope::Allocation);

			offsets[0] = 0;
		}
	}

	/** Close the current range without allocating. */
	void flushSegment()
	{
		static_assert(Segmented, "flushSegment requires a segmented writer");
		cursor.endSegment(offsets.begin(), offsets.size());
	}

	/** Request publication from the offline reset callback. */
	void flushAnalysis()
	{
		if constexpr (Segmented)
			cursor.request(data.begin(), data.size(), offsets.begin(), offsets.size());
		else
			cursor.request(data.begin(), data.size(), nullptr, 0);
	}

private:
	Cursor cursor;
	snex::Types::heap<T> data;
	std::conditional_t<Segmented, snex::Types::heap<int>, NoOffsets> offsets;
	T discard {};
	JUCE_DECLARE_NON_COPYABLE(AnalysisWriter)
};

template <class T, int Index, bool Segmented> struct AnalysisReader
{
	using Range = snex::Types::dyn<T>;
	static constexpr Layout layout { sizeof(T), alignof(T), Segmented };

	/** Bind under the audio lock. A miss clears both views. */
	void setExternalData(const ExternalData& ed, int)
	{
		View view;
		bind(ed.lookupAnalysisData(Index, layout, view), view);
	}

	/** Borrow a resolved sample's result under the audio read lock. A miss clears both views. */
	template <int Channels> void referTo(const snex::SampleData<Channels>& sample) noexcept
	{
		View view;
		bind(sample.referToAnalysisData(Index, layout, view), view);
	}

	/** Distinguish an empty result from a cache miss. */
	bool isValid() const { return valid; }
	/** Borrow the entire valid prefix. Do not write to it or retain it across invalidation. */
	Range getData() const { return data; }
	/** Return the number of complete ranges. */
	int getNumSegments() const
	{
		static_assert(Segmented, "getNumSegments requires a segmented reader");
		return valid ? offsets.size() - 1 : 0;
	}
	/** Borrow a single segment in constant time. Invalid and empty ranges return an empty view. */
	Range getSegment(int i) const
	{
		if (i < 0 || i >= getNumSegments() || offsets[i] == offsets[i + 1])
			return {};

		return Range(data.begin() + offsets[i], (size_t)(offsets[i + 1] - offsets[i]));
	}

private:
	/** Mirror validated storage without copying elements. Views are read-only by contract. */
	void bind(bool found, const View& view)
	{
		valid = found;
		data = Range(static_cast<T*>(const_cast<void*>(view.elements)), (size_t)view.numElements);
		if constexpr (Segmented)
			offsets = snex::Types::dyn<int>(const_cast<int*>(view.offsets), found ? (size_t)view.numSegments + 1 : 0);
	}

	Range data;
	std::conditional_t<Segmented, snex::Types::dyn<int>, NoOffsets> offsets;
	bool valid = false;
};

template <class A> using Reader = typename A::Reader;
template <class A> using Writer = typename A::Writer;

template <class A, class = void> struct Tail { static constexpr int value = 0; };
template <class A> struct Tail<A, std::void_t<decltype(A::AnalysisTailSize)>>
{
	static_assert(std::is_same_v<decltype(A::AnalysisTailSize), const int>, "AnalysisTailSize must be constexpr int");
	static constexpr int value = A::AnalysisTailSize;
	static_assert(value >= 0, "AnalysisTailSize cannot be negative");
};

template <class A, class = void> struct Policy { static constexpr int value = Persistent; };
template <class A> struct Policy<A, std::void_t<decltype(A::StoragePolicy)>>
{
	static_assert(std::is_same_v<decltype(A::StoragePolicy), const int>, "StoragePolicy must be constexpr int");
	static constexpr int value = A::StoragePolicy;
	static_assert(value == Temporary || value == Resident || value == Persistent, "Invalid StoragePolicy");
};

template <class A, class = void> struct Inner { using Type = A; };
template <class A> struct Inner<A, std::void_t<typename A::WrappedObjectType>>
{
	using Type = typename A::WrappedObjectType;
};

template <class A> struct Contract
{
	using Type = typename Inner<A>::Type;
	static_assert(Type::AnalyserNode, "Expected a SNEX_ANALYSER_NODE child");
	static constexpr int tail = Tail<Type>::value;
	static constexpr int policy = Policy<Type>::value;
};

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

/** Shared offline loop for native processors and the generated SNEX callback sequence. */
struct Pass : public Sources
{
	/** Select a missing result and prepare source dimensions without allocating scratch on hits. */
	bool begin(int key, int policy, Layout type, int blockSize, int tailSize)
	{
		frame.detachWriter();
		if (!ok() || file.hasAnalysisData(key, type))
			return false;

		frame.key = key;
		frame.policy = policy;
		frame.layout = type;
		frame.accepting = true;
		specs.sampleRate = file.sampleRate;
		specs.blockSize = blockSize == -1 ? file.numSamples : blockSize;
		specs.numChannels = file.numChannels;
		position = 0;
		tail = tailSize;
		return true;
	}

	/** Stop after the first callback or nested processor failure. */
	bool ok() const noexcept { return frame.error == Scope::None; }

	/** Commit a request after reset. Return true only if the first reset still needs audio. */
	bool commit(bool first) noexcept
	{
		if (ok() && frame.requested)
		{
			if (!file.storeAnalysisData(frame.key, frame.policy, frame.layout, frame.request))
				frame.fail(Scope::Publication);
		}
		else if (ok() && first && !file.hasAnalysisData(frame.key, frame.layout))
		{
			// Check before JUCE rounds the sample count and computes the aggregate allocation.
			if (specs.blockSize <= 0 || specs.blockSize > (INT_MAX - 1024) / specs.numChannels / (int)sizeof(float))
				frame.fail(Scope::Allocation);
			else
			{
				try
				{
					scratch.emplace(specs.numChannels, specs.blockSize);
					return true;
				}
				catch (const std::bad_alloc&)
				{
					frame.fail(Scope::Allocation);
				}
			}
		}

		frame.detachWriter();
		block.reset();
		scratch.reset();
		return false;
	}

	/** Copy the next real block or clear the exact remaining tail on every channel. */
	bool nextBlock()
	{
		if (!ok())
			return false;

		const bool silent = position == file.numSamples;
		const int length = jmin(specs.blockSize, silent ? tail : file.numSamples - position);
		if (length == 0)
			return false;

		auto dst = scratch->getArrayOfWritePointers();
		for (int c = 0; c < specs.numChannels; ++c)
		{
			if (silent)
				FloatVectorOperations::clear(dst[c], length);
			else
				FloatVectorOperations::copy(dst[c], static_cast<float**>(file.data)[c] + position, length);
		}

		if (silent)
			tail -= length;
		else
			position += length;

		block.emplace(dst, length, specs.numChannels);
		return true;
	}

	snex::Types::PrepareSpecs specs;
	std::optional<snex::Types::ProcessDataDyn> block;
	std::optional<AudioSampleBuffer> scratch;
	int position = 0;
	int tail = 0;
};

/** Execute a nonempty pack in declaration order, once per resolved source. */
template <class... Analysers> struct processor
{
	static_assert(sizeof...(Analysers) != 0, "An analysis processor needs at least one analyser");
	static_assert(((Contract<Analysers>::tail >= 0 && Contract<Analysers>::policy >= 0) && ...));

	/** Configure the zero-based analyser or its wrapper before calling setExternalData(). */
	template <int C> auto& get() noexcept
	{
		return std::get<C>(objects);
	}

	/** Run synchronously on the loading thread. A cache hit skips all child callbacks. */
	void setExternalData(const ExternalData& ed, int index)
	{
		Pass pass;
		pass.start(ed);
		while (pass.next())
		{
			try
			{
				std::apply([&](auto&... child) { (analyse(pass, child, index), ...); }, objects);
			}
			catch (const std::bad_alloc&)
			{
				pass.frame.fail(Scope::Allocation);
			}
		}
		lastError = pass.frame.error;
	}

	std::tuple<Analysers...> objects;
	Scope::Error lastError = Scope::None;

private:
	/** Resolve the inner contract, but invoke callbacks on the outermost wrapper. */
	template <class T> static void analyse(Pass& pass, T& child, int index)
	{
		using Info = Contract<T>;
		using A = typename Info::Type;
		if (!pass.begin(A::AnalysisIndex, Info::policy, A::Writer::layout, A::ProcessingBufferSize, Info::tail))
			return;

		child.setExternalData(pass.file, index);
		if (pass.ok())
			child.prepare(pass.specs);
		if (pass.ok())
			child.reset();

		if (pass.commit(true))
		{
			while (pass.nextBlock())
				child.process(*pass.block);

			if (pass.ok())
				child.reset();

			pass.commit(false);
		}
	}
};
}

using sample_analysis::AnalysisReader;
using sample_analysis::AnalysisWriter;
}

#define SNEX_ANALYSER_NODE(ElementType) \
	static constexpr bool AnalyserNode = true; \
	static_assert(std::is_same_v<decltype(AnalysisIndex), const int>, "AnalysisIndex must be constexpr int"); \
	static_assert(std::is_same_v<decltype(IsSegmented), const bool>, "IsSegmented must be constexpr bool"); \
	static_assert(std::is_same_v<decltype(ProcessingBufferSize), const int>, "Expected constexpr ProcessingBufferSize"); \
	static_assert(ProcessingBufferSize == -1 || ProcessingBufferSize > 0, "Invalid ProcessingBufferSize"); \
	using AnalysisType = ElementType; \
	static_assert(scriptnode::sample_analysis::isElement<AnalysisType>, "Unsupported analysis element"); \
	using Reader = scriptnode::AnalysisReader<AnalysisType, AnalysisIndex, IsSegmented>; \
	using Writer = scriptnode::AnalysisWriter<AnalysisType, AnalysisIndex, IsSegmented>
