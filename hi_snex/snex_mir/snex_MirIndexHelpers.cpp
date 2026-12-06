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

namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

struct IndexHelpers
{
	struct IndexDictionaryProvider : public zstd::DictionaryProviderBase<MemoryBlock>
	{
		IndexDictionaryProvider() : DictionaryProviderBase(nullptr) {}

		MemoryBlock createDictionaryData() override
		{
			return IndexHelperCatalog::getDictionaryData();
		}
	};

	static Result validateIndexRequest(const IndexHelperRequest& r)
	{
		using R = IndexHelperRequest;
		if ((r.policy != R::Policy::Wrapped && r.policy != R::Policy::Clamped) ||
		    (r.object != R::Object::Span && r.object != R::Object::Dyn) || (int)r.shape < (int)R::Shape::Integer ||
		    (int)r.shape > (int)R::Shape::HermiteNormalised)
			return Result::fail("Unknown sampled index configuration");
		if (r.checkOnAssign)
			return Result::fail("Portable indexes require CheckOnAssign=false");
		if (r.indexLimit < 0 || r.objectLimit < 0 || r.elementSize <= 0)
			return Result::fail("Invalid sampled index size or bound");
		if (r.object == R::Object::Dyn && (r.indexLimit != 0 || r.objectLimit != 0))
			return Result::fail("Dynamic views require dynamic index bounds");
		if (r.object == R::Object::Span && ((r.indexLimit == 0) != (r.objectLimit > 0)))
			return Result::fail("Span specialization must use exactly one index or object bound");
		if (r.shape == R::Shape::Integer ? r.indexScalar != Types::ID::Integer
		                                 : (r.indexScalar != Types::ID::Float && r.indexScalar != Types::ID::Double))
			return Result::fail("Invalid sampled index scalar type");

		if (r.isInterpolating())
		{
			// SNEX span frames have 16-byte-padded storage. The helper loops over logical
			// sample bytes but advances between input frames by the padded stride.
			const int scalarBytes = r.elementScalar == Types::ID::Float ? 4 : 8;
			const auto payload = (int64)r.frameElements * scalarBytes;
			if (r.elementScalar != r.indexScalar || r.frameElements < 0 || payload > 64 * 1024 * 1024 ||
			    r.elementSize != (r.frameElements == 0 ? scalarBytes : (int)((payload + 15) & ~int64(15))))
				return Result::fail("Interpolation element/index configuration is absent from the trusted catalog");
		}
		else if (r.elementScalar != Types::ID::Void || r.frameElements != 0)
			return Result::fail("Address-returning helpers specialize by stride, not element scalar type");
		return Result::ok();
	}
};

struct IndexHelperCatalog::State
{
	State() = default;

	zstd::ZCompressor<IndexHelpers::IndexDictionaryProvider> decoder{zstd::ZCompressorBase::DecompressOnly};
	std::map<String, String> fragments;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(State)
};

IndexHelperCatalog::IndexHelperCatalog() = default;
IndexHelperCatalog::~IndexHelperCatalog() = default;

MemoryBlock IndexHelperCatalog::getDictionaryData()
{
	static_assert(IndexCatalogData::indexDictionarySize <= sizeof(IndexCatalogData::indexDictionary),
	              "Invalid embedded dictionary size");
	return MemoryBlock(IndexCatalogData::indexDictionary, IndexCatalogData::indexDictionarySize);
}

bool IndexHelperRequest::isInterpolating() const
{
	return shape == Shape::LerpUnscaled || shape == Shape::LerpNormalised || shape == Shape::HermiteUnscaled ||
	       shape == Shape::HermiteNormalised;
}

String IndexHelperRequest::getCatalogKey() const
{
	String name;

	switch (shape)
	{
	case Shape::Integer:
		name = "integer";
		break;
	case Shape::Unscaled:
		name = "unscaled";
		break;
	case Shape::Normalised:
		name = "normalised";
		break;
	case Shape::LerpUnscaled:
		name = "lerp_unscaled";
		break;
	case Shape::LerpNormalised:
		name = "lerp_normalised";
		break;
	case Shape::HermiteUnscaled:
		name = "hermite_unscaled";
		break;
	case Shape::HermiteNormalised:
		name = "hermite_normalised";
		break;
	default:
		return {};
	}

	if (shape != Shape::Integer)
		name << (indexScalar == Types::ID::Float ? "_float" : "_double");
	if (frameElements > 0)
		name << "_frame";
	return String(policy == Policy::Wrapped ? "wrapped_" : "clamped_") + name +
	       (object == Object::Span ? "_span_" : "_dyn_") + (indexLimit > 0 ? "static_false" : "dynamic_false");
}

String IndexHelperRequest::getSpecializationKey() const
{
	return getCatalogKey() + "_n" + String(indexLimit) + "_c" + String(objectLimit) + "_stride" + String(elementSize) +
	       "_lanes" + String(frameElements);
}

String IndexHelperRequest::getMirLabel(unsigned int id) const
{
	// A leading dot cannot result from SNEX identifier mangling, so these names cannot
	// collide with user functions. Prototypes and branch labels use the same prefix.
	return ".snex_index_" + String(id) +
	       (frameElements > 0   ? "_vppp"
	        : isInterpolating() ? (indexScalar == Types::ID::Float ? "_fpp" : "_dpp")
	                            : "_ppp");
}

bool IndexHelperRequest::operator==(const IndexHelperRequest& b) const
{
	return policy == b.policy && shape == b.shape && object == b.object && indexScalar == b.indexScalar &&
	       elementScalar == b.elementScalar && elementSize == b.elementSize && indexLimit == b.indexLimit &&
	       objectLimit == b.objectLimit && frameElements == b.frameElements && checkOnAssign == b.checkOnAssign;
}

Result validateIndexHelperUse(const IndexHelperRequest& r, const IndexHelperUse& use)
{
	if (auto result = IndexHelpers::validateIndexRequest(r); result.failed())
		return result;
	if (r.object != use.object || r.policy != use.policy || r.shape != use.shape || r.indexLimit != use.indexLimit ||
	    use.checkOnAssign || r.indexScalar != use.indexScalar || r.elementSize != use.elementSize ||
	    r.frameElements != use.frameElements)
		return Result::fail("Sampled index request does not match its actual operands");
	if (use.indexValueOffset != 0 || use.indexStorageSize < (r.indexScalar == Types::ID::Double ? 8 : 4))
		return Result::fail("Index operand does not contain its scalar representation");
	if (r.isInterpolating() && use.elementScalar != r.elementScalar)
		return Result::fail("Interpolation operand has the wrong element scalar type");

	if (r.object == IndexHelperRequest::Object::Span)
	{
		if (use.spanCapacity <= 0 || (r.indexLimit > 0 && r.indexLimit > use.spanCapacity) ||
		    (r.indexLimit == 0 && r.objectLimit != use.spanCapacity))
			return Result::fail("Sampled index bound does not fit its actual span");
	}
	else if (use.spanCapacity != 0)
		return Result::fail("Dynamic view cannot claim a static span capacity");
	return Result::ok();
}

Result IndexHelperCatalog::instantiate(const IndexHelperRequest& r, unsigned int id, IndexHelperCode& output)
{
	try
	{
		if (auto result = IndexHelpers::validateIndexRequest(r); result.failed())
			return result;
		if (id >= 4096)
			return Result::fail("Too many sampled index specializations");
		const auto key = r.getCatalogKey();

		// The unity aggregator supplies the catalog generated by sample_index_mir.py from
		// trusted SNEX sources and independent stride/bound probes. Frame helpers share
		// positions/alpha across lanes, then call scalar interpolation in a strided loop;
		// concatenating scalar buffer helpers would use the wrong stride and repeat work.
		// Function, prototype and branch names are already qualified. Only numeric
		// parameters are substituted here, never code supplied by the saved program.
		for (const auto& entry : IndexCatalogData::indexCatalog)
		{
			if (key != entry.key)
				continue;
			IndexHelperCode next;
			next.label = r.getMirLabel(id);
			next.imports = StringArray::fromTokens(entry.imports, ",", "");
			next.imports.removeEmptyStrings();
			if (entry.offset > sizeof(IndexCatalogData::indexCompressedData) || entry.compressedSize == 0 ||
			    entry.compressedSize > sizeof(IndexCatalogData::indexCompressedData) - entry.offset ||
			    entry.rawSize == 0 || entry.rawSize > 32768)
				return Result::fail("Invalid embedded index frame extent");
			if (state == nullptr)
				state = std::make_unique<State>();
			auto found = state->fragments.find(key);

			if (found == state->fragments.end())
			{
				MemoryBlock frame(IndexCatalogData::indexCompressedData + entry.offset, entry.compressedSize), raw;
				if (zstd::DictionaryHelpers::getDecompressedSize(frame) != entry.rawSize)
					return Result::fail("Embedded index frame size mismatch");
				if (auto result = state->decoder.expand(frame, raw); result.failed())
					return result;
				if (raw.getSize() != entry.rawSize)
					return Result::fail("Embedded index decompression size mismatch");

				for (size_t i = 0; i < raw.getSize(); ++i)
				{
					auto byte = static_cast<const unsigned char*>(raw.getData())[i];
					if (byte > 126 || (byte < 32 && byte != '\n' && byte != '\t' && byte != '\r'))
						return Result::fail("Invalid embedded index text");
				}

				found = state->fragments.emplace(key, String::fromUTF8((const char*)raw.getData(), (int)raw.getSize()))
				            .first;
			}

			next.fragment =
			    found->second.replace("%HELPER_ID%", String(id))
			        .replace("%ELEMENT_SIZE%", String(r.elementSize))
			        .replace("%INDEX_LIMIT%", String(r.indexLimit))
			        .replace("%OBJECT_LIMIT%", String(r.objectLimit))
			        .replace("%FRAME_BYTES%", String(r.frameElements * (r.elementScalar == Types::ID::Float ? 4 : 8)));
			if (next.fragment.containsChar('%'))
				return Result::fail("Unresolved trusted index marker");
			output = std::move(next);
			return Result::ok();
		}

		return Result::fail("Sampled index configuration is absent from the trusted catalog");
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

Result instantiateIndexHelper(const IndexHelperRequest& request, unsigned int id, IndexHelperCode& output)
{
	IndexHelperCatalog catalog;
	return catalog.instantiate(request, id, output);
}
} // namespace mir
} // namespace snex
