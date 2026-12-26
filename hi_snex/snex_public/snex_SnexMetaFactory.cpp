#include "snex_SnexMetaFactory.h"
#if SNEX_CLI_EMBEDDED
#include "../snex_cli/snex_EmbeddedData.h"
#endif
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

namespace snex {
using namespace juce;
using namespace hise;

struct MultiBackendFactory::SessionCreator
{
	using CreateData = SnexCallableObjectBase::CreateData;

	static std::unique_ptr<SnexSession::CodeProvider> fromString(const CreateData& cd, const String& source)
	{
		return std::make_unique<SnexSession::RawStringProvider>(source, cd.getUri(), Identifier(cd.getInstanceId()));
	}

	static SnexCallableObjectBase::Ptr create(const CreateData& cd, const String& source, bool useInterpreter)
	{
#if HISE_INCLUDE_SNEX
		std::unique_ptr<SnexSession::CodeProvider> cp;
#if SNEX_CLI_EMBEDDED
		const auto* input = cli::EmbeddedData::find(cd.getUri());
		if (input == nullptr)
			return nullptr;
		cp = fromString(cd, String::fromUTF8(input->source));
#else
		if (source.isNotEmpty())
			cp = fromString(cd, source);
		else
			cp.reset(new SnexSession::FileCodeProvider(File(cd.getUri())));
#endif
		auto session = new SnexSession(cd, std::move(cp));
		session->setUseInterpreter(useInterpreter);

		return session;
#else
		return nullptr;
#endif
	}
};

struct MultiBackendFactory::ErrorReporter
{
	struct ErrorObject : public SnexCallableObjectBase
	{
		ErrorObject(const CreateData& cd) :
		  SnexCallableObjectBase(cd)
		{
			lastCompileResult = Result::fail("No backend available");
		};

		Result initialiseScriptnodeFunctions() override { return lastCompileResult; }
		void registerCallbacks() override {}

		void setError(const Result& e)
		{
			lastCompileResult = e;
		}
	};

	static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd)
	{
		return new ErrorObject(cd);
	}
};

struct MultiBackendFactory::SnobCreator
{
	static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd, const String& source)
	{
#if HISE_INCLUDE_SNOB
		if (source.isNotEmpty())
			return new snex::snob::CallableObject(cd, SessionCreator::fromString(cd, source));

		File f(cd.getUri());

		if (f.hasFileExtension("snex;snexpanded;h"))
			return new snex::snob::CallableObject(cd);

		if (f.getFileExtension() == ".snob")
		{
			MemoryBlock mb;
			if (f.loadFileAsData(mb) && mb.getSize() > 0)
				return new snex::snob::CallableObject(cd, mb);
		}

#endif
		return nullptr;
	}
};

void MultiBackendFactory::registerTypes()
{
#if HISE_INCLUDE_SNEX
	const bool debug = getFactoryId() == Identifier("debug") || getFactoryId() == Identifier("interpreter");
	if (debug || getFactoryId() == Identifier("jit"))
		items.push_back([source = sourceOverride, debug](const auto& cd)
		{
			return SessionCreator::create(cd, source, debug);
		});
#endif

#if HISE_INCLUDE_SNOB
	if (getFactoryId() == Identifier("snob"))
		items.push_back([source = sourceOverride](const auto& cd) { return SnobCreator::create(cd, source); });
#endif

	registerType<ErrorReporter>();
}

MultiBackendFactory::Collection MultiBackendFactory::createForAllBackends(const SnexCallableObjectBase::CreateData& cd, SnexCallableObjectBase::Factory* frontendFactory)
{
	Collection c;

	std::vector<Identifier> ids;

#if HISE_INCLUDE_SNEX
	ids.push_back(Identifier("interpreter"));
	ids.push_back(Identifier("jit"));
#endif

#if HISE_INCLUDE_SNOB
	ids.push_back(Identifier("snob"));
#endif

	MultiBackendFactory bf;

	for (auto id : ids)
	{
		bf.setBackend(id);
		c.backends[id] = bf.create(cd);
	}

	if (frontendFactory != nullptr)
	{
		if (auto ptr = frontendFactory->create(cd))
			c.backends[frontendFactory->getFactoryId()] = ptr;
		else
			c.backends[frontendFactory->getFactoryId()] = new ErrorReporter::ErrorObject(cd);
	}

	return c;
}

std::map<Identifier, Result> MultiBackendFactory::Collection::finalise(const SnexCallableObjectBase::RuntimeCallableList& callables, bool initialiseScriptnode)
{
	for (auto& b : backends)
	{
		for (const auto& rb : callables)
			b.second->addRuntimeCallable(rb);

		try
		{
			b.second->finaliseRuntimeCallables();
		}
		catch (UriError& e)
		{
			// should be logged as lastCompileResult
			ignoreUnused(e);
		}
	}

	auto errors = getBackendErrors();

	if (!errors.empty())
	{
		finalisationErrors = errors;
		return errors;
	}

	if (initialiseScriptnode)
	{
		for (auto& b : backends)
		{
			auto ok = b.second->initialiseScriptnodeFunctions();

			if (!ok.wasOk())
				errors.insert_or_assign(b.first, ok);
		}
	}

	finalisationErrors = errors;
	return errors;
}

std::map<Identifier, Result> MultiBackendFactory::Collection::getBackendErrors() const
{
	std::map<Identifier, Result> errors = finalisationErrors;

	for (auto b : backends)
	{
		if (!b.second->getLastCompileResult().wasOk())
			errors.insert_or_assign(b.first, b.second->getLastCompileResult());
	}

	return errors;
}

} // namespace snex
