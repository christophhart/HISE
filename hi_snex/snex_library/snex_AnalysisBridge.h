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

namespace snex
{
namespace analysis_binding
{
using namespace juce;
using namespace hise;
namespace api = scriptnode::sample_analysis;
using Storage = Types::HeapStorage;
using Range = Types::dyn<uint8>;

/** Stack-only adapter for generated dispatch. Restrict native calls to at most two arguments
    after the receiver, matching the interpreter's fixed callback signatures. */
struct Pass : public api::Pass
{
	/** Construct a fresh offline invocation in its final stack slot. */
	static void construct(void* address) { new (address) Pass(); }
	/** Release scratch and close any open source before returning to the caller. */
	static void destroy(Pass* p) { p->~Pass(); }
	/** Bind the original source once. */
	static void bind(Pass* p, const ExternalData* ed) { p->start(*ed); }
	/** Advance to the next unique source, cleaning up the previous session. */
	static int advance(Pass* p) { return p->next(); }
	/** Return the scoped single-file descriptor. */
	static ExternalData* source(Pass* p) { return &p->file; }
	/** Save the compile-time key and policy for the next child. */
	static void select(Pass* p, int key, int policy) { p->key = key; p->policy = policy; }
	/** Negative alignment encodes the segmented flag without changing the positive payload stride. */
	static void dimensions(Pass* p, int stride, int alignment)
	{
		if (alignment == INT_MIN || !Storage::supportsLayout((size_t)stride, (size_t)std::abs(alignment)))
			return p->frame.fail(api::Scope::InvalidOutput);

		p->layout = { stride, std::abs(alignment), alignment < 0 };
	}
	/** Skip cached children before binding dependencies or allocating scratch. */
	static int child(Pass* p, int limit, int tailSize)
	{
		if (tailSize < 0 || (limit != -1 && limit <= 0) || p->layout.elementSize <= 0)
			return 0;

		return p->begin(p->key, p->policy, p->layout, limit, tailSize);
	}
	/** Check after every generated child callback. */
	static int healthy(Pass* p) { return p->ok(); }
	/** Supply the source rate, channel count and maximum chunk length. */
	static Types::PrepareSpecs* prepare(Pass* p) { return &p->specs; }
	/** Publish a reset request or start audio processing. */
	static int publish(Pass* p, int first)
	{
		return p->commit(first != 0);
	}
	/** Produce the next audio or tail block. */
	static int chunk(Pass* p) { return p->nextBlock(); }
	/** Borrow the active process descriptor for this callback only. */
	static Types::ProcessDataDyn* process(Pass* p) { return &*p->block; }

	api::Layout layout {};
	int key = 0;
	int policy = api::Persistent;
};

/** These are layout mirrors, not extra native roots. The compiler verifies their offsets against
    each generated type. Each owned descriptor gets its own normal heap placement hook. */
struct Writer
{
	/** Bind the cursor to the active offline target. */
	static void bind(Writer* w, const ExternalData* ed, int)
	{
		w->cursor.bind(*ed, w->key, w->layout);
	}
	/** Locate the optional index heap after the payload owner. */
	static Storage& offsets(Writer* w)
	{
		return *reinterpret_cast<Storage*>(reinterpret_cast<uint8*>(w) + sizeof(Writer));
	}
	/** Expose a single typed slot so ordinary SNEX indexing handles both numeric and record references. */
	static Range* current(Writer* w)
	{
		const auto extra = w->layout.segmented ? sizeof(Storage) : 0;
		w->slot.size_ = 1;
		w->slot.data = w->cursor.canWrite(1, w->elements.size_)
			? w->elements.data.get() + (size_t)w->cursor.count * w->layout.elementSize
			: reinterpret_cast<uint8*>(w) + sizeof(Writer) + extra;
		return &w->slot;
	}
	/** Advance without resizing. */
	static void advance(Writer* w, int n) { w->cursor.advance(n, w->elements.size_); }
	/** Allocate a complete table, including the zero sentinel. */
	static void allocate(Writer* w, int n)
	{
		if (!w->cursor.startSegments(n))
			return;

		auto& table = offsets(w);
		if (!table.trySetSize(n + 1, sizeof(int), alignof(int)))
			return w->cursor.fail(api::Scope::Allocation);

		*reinterpret_cast<int*>(table.data.get()) = 0;
	}
	/** Finish a segment without allocating. */
	static void segment(Writer* w)
	{
		auto& table = offsets(w);
		w->cursor.endSegment(reinterpret_cast<int*>(table.data.get()), table.size_);
	}
	/** Defer publication until the enclosing reset has returned. */
	static void request(Writer* w)
	{
		auto table = w->layout.segmented ? &offsets(w) : nullptr;
		w->cursor.request(w->elements.data.get(), w->elements.size_,
		                  table != nullptr ? reinterpret_cast<int*>(table->data.get()) : nullptr,
		                  table != nullptr ? table->size_ : 0);
	}
	/** Abort the entire source collection. */
	static void fail(Writer* w) { w->cursor.fail(); }

	int key;
	api::Layout layout;
	api::Cursor cursor;
	alignas(16) Range slot;
	alignas(16) Storage elements;
};

struct Reader
{
	struct Index
	{
		alignas(16) Types::dyn<int> offsets;
		alignas(16) Range slice;
	};

	/** Locate the additional views present only in segmented layouts. */
	static Index& index(Reader* r)
	{
		return *reinterpret_cast<Index*>(reinterpret_cast<uint8*>(r) + sizeof(Reader));
	}
	/** Bind the borrowed result or clear stale pointers on failure. */
	static void update(Reader* r, bool found, const api::View& view)
	{
		r->valid = found;
		r->elements.data = static_cast<uint8*>(const_cast<void*>(view.elements));
		r->elements.size_ = view.numElements;
		if (r->layout.segmented)
		{
			auto& table = index(r);
			table.offsets.data = const_cast<int*>(view.offsets);
			table.offsets.size_ = found ? view.numSegments + 1 : 0;
			table.slice = Range();
		}
	}
	/** Resolve an offline file or scoped child. */
	static void bind(Reader* r, const ExternalData* ed, int)
	{
		api::View view;
		update(r, ed->lookupAnalysisData(r->key, r->layout, view), view);
	}
	/** Resolve the already selected file without a second event lookup. */
	template <int Channels> static void refer(Reader* r, const SampleData<Channels>* sample)
	{
		api::View view;
		update(r, sample->referToAnalysisData(r->key, r->layout, view), view);
	}
	/** Distinguish an empty result from an absent result. */
	static int isValid(Reader* r) { return r->valid; }
	/** Return the number of complete segments. */
	static int size(Reader* r) { return r->valid ? index(r).offsets.size_ - 1 : 0; }
	/** Borrow a slice until the next call. Value assignments copy only the descriptor. */
	static Range* segment(Reader* r, int i)
	{
		auto& table = index(r);
		auto& slice = table.slice;
		slice = Range();
		if (i >= 0 && i < size(r))
		{
			const auto start = table.offsets[i];
			slice.size_ = table.offsets[i + 1] - start;
			if (slice.size_ > 0)
				slice.data = r->elements.data + (size_t)start * r->layout.elementSize;
		}

		return &slice;
	}

	int key;
	api::Layout layout;
	int valid;
	alignas(16) Range elements;
};
}
}
