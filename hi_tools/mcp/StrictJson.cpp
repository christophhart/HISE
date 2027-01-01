#include <set>

namespace hise
{
namespace mcp
{
// JUCE accepts extensions, overwrites duplicate properties and stops at the first root.
static juce::Result parseWireJson(const juce::String& text, juce::var& result)
{
	struct Scanner
	{
		using Pointer = juce::String::CharPointerType;
		Pointer p, pending;
		juce::String wrapped { "[" };

		bool take(juce::juce_wchar c)
		{
			if (*p != c) return false;
			++p;
			return true;
		}

		void space()
		{
			while (take(' ') || take('\t') || take('\r') || take('\n')) {}
		}

		int hexUnit()
		{
			int n = 0;
			for (int i = 0; i < 4; ++i)
			{
				const int d = juce::CharacterFunctions::getHexDigitValue(*p);
				if (d < 0) return -1;
				n = n * 16 + d;
				++p;
			}
			return n;
		}

		bool string(juce::String* key = nullptr)
		{
			if (!take('"')) return false;
			while (!take('"'))
			{
				const auto start = p;
				auto c = *p;
				if (c < 32 || (c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) return false;
				++p;
				if (c == '\\')
				{
					if (!*p) return false;
					c = p.getAndAdvance();
					switch (c)
					{
						case '"': case '/': case '\\': break;
						case 'b': c = '\b'; break;
						case 'f': c = '\f'; break;
						case 'n': c = '\n'; break;
						case 'r': c = '\r'; break;
						case 't': c = '\t'; break;
						case 'u':
						{
							const int hi = hexUnit();
							// JUCE strings cannot represent embedded NUL.
							if (hi <= 0 || (hi >= 0xdc00 && hi <= 0xdfff)) return false;
							c = static_cast<juce::juce_wchar>(hi);
							if (hi >= 0xd800 && hi <= 0xdbff)
							{
								if (!take('\\') || !take('u')) return false;
								const int lo = hexUnit();
								if (lo < 0xdc00 || lo > 0xdfff) return false;
								// JUCE decodes each escape separately. Feed it a single scalar instead.
								c = static_cast<juce::juce_wchar>(0x10000 + (hi - 0xd800) * 1024 + lo - 0xdc00);
								wrapped.appendCharPointer(pending, start);
								wrapped << c;
								pending = p;
							}
							break;
						}
						default: return false;
					}
				}
				if (key != nullptr) *key << c;
			}
			return true;
		}

		bool digit() const { return *p >= '0' && *p <= '9'; }

		bool number()
		{
			const auto start = p;
			take('-');
			if (!digit()) return false;
			// JUCE accumulates the whole part in signed int64 even for floating-point tokens.
			if (!take('0'))
			{
				juce::int64 n = 0;
				while (digit())
				{
					const int d = static_cast<int>(p.getAndAdvance()) - '0';
					if (n > (std::numeric_limits<juce::int64>::max() - d) / 10) return false;
					n = n * 10 + d;
				}
			}
			if (take('.'))
			{
				if (!digit()) return false;
				while (digit()) ++p;
			}
			if (take('e') || take('E'))
			{
				if (!take('+')) take('-');
				if (!digit()) return false;
				int exponent = 0;
				while (digit())
				{
					exponent = exponent * 10 + static_cast<int>(p.getAndAdvance()) - '0';
					if (exponent > 999) return false;
				}
				if (*p > 127) return false;
				auto cursor = start;
				return std::isfinite(juce::CharacterFunctions::readDoubleValue(cursor));
			}
			return true;
		}

		bool value(int depth)
		{
			space();
			if (*p == '"') return string();
			if (*p != '{' && *p != '[')
			{
				const char* word = *p == 't' ? "true" : *p == 'f' ? "false" : *p == 'n' ? "null" : nullptr;
				if (word == nullptr) return number();
				while (*word) if (!take(*word++)) return false;
				return true;
			}

			if (depth >= 64) return false;
			const bool object = p.getAndAdvance() == '{';
			const auto end = object ? '}' : ']';
			space();
			if (take(end)) return true;
			std::set<juce::String> keys;
			do
			{
				if (object)
				{
					space();
					juce::String key;
					if (!string(&key) || key.isEmpty() || !keys.insert(key).second) return false;
					space();
					if (!take(':')) return false;
				}
				if (!value(depth + 1)) return false;
				space();
			} while (take(','));
			return take(end);
		}
	};

	Scanner scanner { text.getCharPointer(), text.getCharPointer() };
	const auto invalid = juce::Result::fail("Invalid JSON");
	if (!scanner.value(0)) return invalid;
	scanner.space();
	if (*scanner.p != 0) return invalid;

	// JSON::parse only accepts containers. Preserve scalar roots for envelope validation.
	scanner.wrapped.appendCharPointer(scanner.pending, scanner.p);
	scanner.wrapped << "]";
	juce::var root;
	if (juce::JSON::parse(scanner.wrapped, root).failed() || root.size() != 1) return invalid;
	result = root[0];
	return juce::Result::ok();
}
}
}
