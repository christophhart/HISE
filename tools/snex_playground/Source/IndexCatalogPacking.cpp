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

// Offline developer tool. Uses the repository's bundled Zstd, not a system codec.
namespace indexCatalogPacking
{
using namespace juce;
using namespace hise;


Result pack(const File& input, const File& output)
{
	try
	{
		if (input.getSize() > 4 * 1024 * 1024)
			return Result::fail("Index packing input limit");
		auto document = JSON::parse(input);
		auto values = document["fragments"].getArray();
		if (values == nullptr || values->isEmpty() || values->size() > 4096)
			return Result::fail("Invalid index snippet corpus size");
		Array<MemoryBlock> samples;
		for (const auto& value : *values)
		{
			if (!value.isString())
				return Result::fail("Expected snippet text");
			auto text = value.toString();
			if (text.isEmpty() || text.getNumBytesAsUTF8() > 32768)
				return Result::fail("Index snippet size limit");
			samples.add(MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8()));
		}
		auto training = zstd::DictionaryHelpers::getTrainingData(samples);
		if (training.sampleSizes.size() != samples.size())
			return Result::fail("Incomplete dictionary training corpus");
		using Context = zstd::PointerTypes::CompressionContext;
		std::unique_ptr<Context, void (*)(Context*)> context(zstd::DictionaryHelpers::createCompressorContext(),
															 zstd::DictionaryHelpers::freeCompressorContext);
		if (context == nullptr)
			return Result::fail("Cannot create index compression context");
		MemoryBlock bestDictionary;
		Array<MemoryBlock> bestFrames;
		int64 bestSize = std::numeric_limits<int64>::max();
		Array<var> candidates;
		for (int capacity : {0, 1024, 2048, 4096, 8192, 16384, 32768})
		{
			MemoryBlock dictionary((size_t)capacity);
			if (capacity != 0)
			{
				auto size = zstd::DictionaryHelpers::train(dictionary.getData(), dictionary.getSize(), training);
				zstd::DictionaryHelpers::checkResult(size);
				dictionary.setSize(size);
			}
			zstd::ZRawDictionaryPtr compressedDictionary;
			if (capacity != 0)
				compressedDictionary = new zstd::ZDictionary<MemoryBlock>(dictionary, true, 19);
			Array<MemoryBlock> frames;
			int64 size = (int64)dictionary.getSize();
			for (const auto& sample : samples)
			{
				MemoryBlock frame;
				auto written = zstd::DictionaryHelpers::compressWithOptionalDictionary(
					context.get(), frame, sample,
					compressedDictionary != nullptr ? compressedDictionary->getRawDictionaryForCompression() : nullptr,
					19);
				frame.setSize(written);
				size += (int64)frame.getSize();
				frames.add(std::move(frame));
			}
			auto candidate = new DynamicObject();
			candidate->setProperty("dictionary_bytes", (int)dictionary.getSize());
			candidate->setProperty("total_bytes", size);
			candidates.add(var(candidate));
			if (size < bestSize)
			{
				bestSize = size;
				bestDictionary = std::move(dictionary);
				bestFrames.swapWith(frames);
			}
		}
		// Independently decompress every selected frame using the chosen dictionary.
		using DContext = zstd::PointerTypes::DecompressionContext;
		std::unique_ptr<DContext, void (*)(DContext*)> decoder(zstd::DictionaryHelpers::createDecompressorContext(),
															   zstd::DictionaryHelpers::freeDecompressorContext);
		if (decoder == nullptr)
			return Result::fail("Cannot create index decompression context");
		zstd::ZRawDictionaryPtr dictionary;
		if (bestDictionary.getSize() != 0)
			dictionary = new zstd::ZDictionary<MemoryBlock>(bestDictionary, false);
		Array<var> frames;
		for (int i = 0; i < samples.size(); ++i)
		{
			MemoryBlock roundTrip;
			if (zstd::DictionaryHelpers::getDecompressedSize(bestFrames[i]) != samples[i].getSize())
				return Result::fail("Index frame size mismatch");
			zstd::DictionaryHelpers::decompressWithOptionalDictionary(
				bestFrames[i], bestFrames[i].getSize(), roundTrip, decoder.get(),
				dictionary != nullptr ? dictionary->getRawDictionaryForDecompression() : nullptr);
			if (roundTrip != samples[i])
				return Result::fail("Index frame content mismatch");
			frames.add(String::toHexString(bestFrames[i].getData(), (int)bestFrames[i].getSize(), 0));
		}
		auto result = new DynamicObject();
		result->setProperty("dictionary",
							String::toHexString(bestDictionary.getData(), (int)bestDictionary.getSize(), 0));
		result->setProperty("frames", var(frames));
		result->setProperty("candidates", var(candidates));
		result->setProperty("total_bytes", bestSize);
		result->setProperty("uncompressed_bytes", (int64)training.flatData.getSize());
		return output.replaceWithText(JSON::toString(var(result), true))
				   ? Result::ok()
				   : Result::fail("Cannot write packed index catalog");
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}
/** Decodes saved catalog frames for offline diagnostics using the application's Zstd.
    Input supplies a hex dictionary and hex frames with their expected decoded sizes.
    No MIR is compiled or executed, and the production loader is not involved.
*/
Result unpack(const File& input, const File& output)
{
	try
	{
		if (input.getSize() > 4 * 1024 * 1024)
			return Result::fail("Index unpacking input limit");

		auto document = JSON::parse(input);
		auto values = document["frames"].getArray();
		auto dictionaryText = document["dictionary"].toString();

		const auto isHex = [](const String& text)
		{
			return text.length() % 2 == 0 && text.containsOnly("0123456789abcdefABCDEF");
		};

		if (values == nullptr || values->isEmpty() || values->size() > 4096 ||
		    dictionaryText.length() > 65536 || !isHex(dictionaryText))
			return Result::fail("Invalid index unpacking request");

		MemoryBlock dictionaryBytes;

		dictionaryBytes.loadFromHexString(dictionaryText);

		zstd::ZRawDictionaryPtr dictionary;

		if (dictionaryBytes.getSize() != 0)
			dictionary = new zstd::ZDictionary<MemoryBlock>(dictionaryBytes, false);

		using Context = zstd::PointerTypes::DecompressionContext;
		std::unique_ptr<Context, void (*)(Context*)> context(zstd::DictionaryHelpers::createDecompressorContext(),
		                                                  zstd::DictionaryHelpers::freeDecompressorContext);

		if (context == nullptr)
			return Result::fail("Cannot create index decompression context");

		Array<var> fragments;
		int64 totalBytes = 0;

		for (const auto& value : *values)
		{
			auto text = value["data"].toString();
			auto expected = (int)value["raw_size"];

			if (text.isEmpty() || !isHex(text) || expected <= 0 || expected > 32768 ||
			    (totalBytes += expected) > 4 * 1024 * 1024)
				return Result::fail("Invalid index frame description");

			MemoryBlock frame, raw;

			frame.loadFromHexString(text);

			if (zstd::DictionaryHelpers::getDecompressedSize(frame) != (size_t)expected)
				return Result::fail("Index frame size mismatch");

			auto written = zstd::DictionaryHelpers::decompressWithOptionalDictionary(
			    frame, frame.getSize(), raw, context.get(),
			    dictionary != nullptr ? dictionary->getRawDictionaryForDecompression() : nullptr);

			if (written != (size_t)expected)
				return Result::fail("Decoded index frame size mismatch");

			for (size_t i = 0; i < raw.getSize(); ++i)
			{
				auto byte = static_cast<const unsigned char*>(raw.getData())[i];

				if (byte > 126 || (byte < 32 && byte != '\n' && byte != '\r' && byte != '\t'))
					return Result::fail("Index frame is not ASCII MIR text");
			}

			fragments.add(String::fromUTF8(static_cast<const char*>(raw.getData()), (int)raw.getSize()));
		}

		auto result = new DynamicObject();

		result->setProperty("fragments", var(fragments));
		return output.replaceWithText(JSON::toString(var(result), true))
		           ? Result::ok() : Result::fail("Cannot write decoded index catalog");
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}
} // namespace indexCatalogPacking
