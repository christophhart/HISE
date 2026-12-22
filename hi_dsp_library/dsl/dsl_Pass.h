#pragma once

namespace scriptnode
{
namespace dsl
{
struct PassBase
{
	using ErrorBuilder = std::function<void(UriError&, int)>;

	Array<UriError> getErrors(const ErrorBuilder& f) const
	{
		Array<UriError> list;

		for (const auto& e : errors)
		{
			auto error = UriError::fail("sn_graph error: " + e.errorMessage);
			f(error, e.charIndex);
			error.sourceType = UriError::SourceType::Compilation;
			list.add(error);
		}

		return list;
	}

	bool wasOk() const { return processed && errors.empty(); }

protected:

	bool processed = false;
	std::vector<TokenLocation::Error> errors;
};
} // namespace dsl
} // namespace scriptnode
