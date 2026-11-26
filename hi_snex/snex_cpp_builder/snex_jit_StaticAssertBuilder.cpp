namespace snex
{
namespace cppgen
{
namespace
{
void appendLayoutAssert(juce::String& code, const juce::String& expression,
	size_t expected, const juce::String& description)
{
	code << "static_assert(" << expression << " == " << juce::String((juce::int64)expected)
		 << ", \"SNEX ABI mismatch: " << description << "\");\n";
}
}

StaticAssertBuilder::StaticAssertBuilder(const jit::ComplexType* type_) :
	type(type_)
{}

juce::String StaticAssertBuilder::createCode() const
{
	if (type == nullptr || !type->isFinalised())
	{
		jassertfalse;
		return "#error StaticAssertBuilder requires a finalised SNEX struct\n";
	}

	auto st = dynamic_cast<const jit::StructType*>(type);
	if (st == nullptr)
	{
		jassertfalse;
		return "#error StaticAssertBuilder requires a SNEX struct\n";
	}

	const auto cppType = type->getActualTypeString();
	juce::String code;

	code << "static_assert(std::is_standard_layout<" << cppType
		 << ">::value, \"SNEX ABI requires a standard-layout class\");\n";

	appendLayoutAssert(code, "sizeof(" + cppType + ")", type->getRequiredByteSize(), cppType + " size");
	appendLayoutAssert(code, "alignof(" + cppType + ")", type->getRequiredAlignment(), cppType + " alignment");

	for (int i = 0; i < st->getNumMembers(); i++)
	{
		const auto name = st->getMemberName(i).toString();
		const auto member = cppType + "::" + name;
		appendLayoutAssert(code, "offsetof(" + cppType + ", " + name + ")",
			st->getMemberOffset(i), member + " offset");
		appendLayoutAssert(code, "sizeof(decltype(" + member + "))",
			st->getMemberTypeInfo(st->getMemberName(i)).getRequiredByteSize(), member + " size");
	}

	return code;
}
}
}
