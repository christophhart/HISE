#pragma once

// Opt in only at resource consumers, not in the general hi_tools module header.
#include "../../hi_zstd/hi_zstd.h"
#include <map>
#include <set>

namespace hise::javadoc
{
/** Immutable catalogue resource. Construct lazily on the documentation thread. */
class Resource
{
public:
	static constexpr int version = 1;
	explicit Resource(const MemoryBlock& bytes) : result(load(bytes)) {}
	const Result& status() const { return result; }

	const Documentation* find(const String& kind, const String& id) const
	{
		auto it = index.find({ kind, id });
		return it == index.end() ? nullptr : &it->second;
	}

	/** Keep whitespace between words (eg. unsigned int), but not around punctuation. */
	static String signatureKey(const String& spelling)
	{
		String key;
		bool space = false;
		auto word = [](juce_wchar c) { return CharacterFunctions::isLetterOrDigit(c) || c == '_'; };
		for (auto c : spelling)
		{
			if (CharacterFunctions::isWhitespace(c)) { space = true; continue; }
			if (space && word(c) && word(key.getLastCharacter())) key << ' ';
			key << c;
			space = false;
		}
		return key;
	}

	Result resolveMethod(const String& signature, const Documentation*& doc) const
	{
		doc = nullptr;
		if (methods.empty()) return Result::ok();
		auto it = methods.find(signatureKey(signature));
		if (it == methods.end()) return Result::ok();
		if (it->second.isEmpty()) return Result::fail("Ambiguous @method " + signature);
		doc = find("method", it->second);
		return Result::ok();
	}

	bool containsTarget(const String& id) const { return targets.count(id) != 0; }

private:
	std::map<String, String> methods;
	std::set<String> targets;
	using Index = std::map<std::pair<String, String>, Documentation>;
	Index index;
	const Result result;

	Result load(const MemoryBlock& bytes)
	{
		auto invalid = [](const String& reason)
		{
			return Result::fail("Regenerate Javadoc with Hizywizard: " + reason);
		};
		MemoryBlock raw;
		zstd::ZDefaultCompressor compressor;
		if (auto r = compressor.expand(bytes, raw); r.failed()) return invalid(r.getErrorMessage());
		auto root = ValueTree::readFromData(raw.getData(), raw.getSize());
		if (!root.hasType("Javadoc") || root.getNumProperties() != 1 || !root["version"].isInt()
		    || (int)root["version"] != version)
			return invalid("invalid root or incompatible version");

		// JUCE can return a partial tree on EOF. Only accept the complete writer representation.
		MemoryOutputStream canonical;
		root.writeToStream(canonical);
		if (canonical.getMemoryBlock() != raw) return invalid("truncated or noncanonical tree");

		Index pending;
		auto schema = createSchema();
		for (auto entry : root)
		{
			if (!entry.hasType("Entry") || entry.getNumProperties() != 2 || entry.getNumChildren() != 1
			    || !entry[Keys::kind].isString() || !entry[Keys::id].isString())
				return invalid("malformed entry");
			auto kind = entry[Keys::kind].toString();
			auto id = entry[Keys::id].toString();
			if (kind.isEmpty() || id.isEmpty()) return invalid("missing identity");
			auto doc = entry.getChild(0);
			var checked;
			if (auto r = schema.readValueTree(checked, doc); r.failed()) return invalid(r.getErrorMessage());
			if (!pending.emplace(std::make_pair(kind, id), Documentation(doc)).second)
				return invalid("duplicate " + kind + " " + id);
		}
		for (const auto& pair : pending)
		{
			const auto& id = pair.first.second;
			targets.insert(id);
			if (pair.first.first != "method") continue;
			auto inserted = methods.emplace(signatureKey(id), id);
			if (!inserted.second) inserted.first->second.clear();
		}
		index.swap(pending);
		return Result::ok();
	}
};
}
