/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex
{

struct SnexMetaFactory : public Types::CompilerFactory,
						 public UriErrorLogger::Listener
{
	using BackendCollection = std::map<Identifier, SnexCallableObjectBase::Ptr>;

	SnexMetaFactory(const StringArray& optimizations_) :
	  CompilerFactory(optimizations_)
	{};

	~SnexMetaFactory();

	void registerCompilerBackends();
	void setCodeTransformers(const jit::CodeTransformer::List& list);

	template <typename FactoryType> void registerFrontendBackend()
	{
		// must be the first type to retain priority, 
		// call registerCompilerBackends() after that
		jassert(backends.isEmpty());
		registerInternal(new FactoryType());
	}

	void registerFrontendBackend(SnexCallableObjectBase::Holder& h)
	{
		// must be the first type to retain priority, 
		// call registerCompilerBackends() after that
		jassert(backends.isEmpty());

		if(auto p = h.getSnexCallableObjectFactory().release())
			registerInternal(p);
	}

	Result addSourceToCompile(const UriLocation::WithExpression& url, const String& source, int numChannels) override;

	virtual std::pair<bool, String> createCppCode(const UriLocation::WithExpression& url) const override;

	BackendCollection createForAllBackends(const SnexCallableObjectBase::CreateData& cd, bool finalise);

	template <typename T> T* getTypedBackend(const Identifier& id) const
	{
		for (auto b : backends)
		{
			if (b->getFactoryId() == id)
				return dynamic_cast<T*>(b);
		}

		return nullptr;
	}

	bool setForceBackend(const Identifier& id);

	Array<Identifier> getAvailableBackends(bool filterToForced) const;

	void registerTypes() override;

	Identifier getFactoryId() const override { return "meta"; }

	struct Diagnostics
	{
		static bool checkParity(const BackendCollection& collection, UriErrorLogger* logger);
	};

	struct CompileData
	{
		UriLocation::WithExpression url;
		String code;
		int numChannels;
		
	};

	std::vector<UriLocation::WithExpression> getCompiledSources() const;

	void onError(const UriError& e, int numOccurrences) override
	{
		backendErrors[currentBackend].push_back(e);
	}

	void onClear(UriError::SourceType s) override
	{
	};

	int getSourceTypeMask() const { return UriError::SourceType::Compilation; }

	std::vector<UriError> getErrorForBackend(const Identifier& id) const
	{
		if (backendErrors.find(id) != backendErrors.end())
			return backendErrors.at(id);

		return {};
	}

private:

	Identifier currentBackend;
	std::map<Identifier, std::vector<UriError>> backendErrors;

	std::vector<CompileData> compiledSources;
	jit::CodeTransformer::List transformers;

	template <typename F> void registerInternal(F* f)
	{
		static_assert(std::is_base_of<SnexCallableObjectBase::Factory, F>(), "must be a subclass of SnexCallableObjectBase::Factory");

		f->rebuild();
		backends.add(f);

		this->items.push_back([f](const SnexCallableObjectBase::CreateData& cd)
			{
				return f->create(cd);
			});
	}

	bool isActive(Factory* f) const;

	Identifier forcedBackend;
	ReferenceCountedArray<Factory> backends;
};

} // namespace snex
