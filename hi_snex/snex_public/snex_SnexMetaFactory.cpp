#include "snex_SnexMetaFactory.h"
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
	template <bool UseInterpreter> static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd)
	{
#if HISE_INCLUDE_SNEX
		std::unique_ptr<SnexSession::CodeProvider> cp;
		cp.reset(new SnexSession::FileCodeProvider(File(cd.getUri())));
		auto session = new SnexSession(cd, std::move(cp));
		session->setUseInterpreter(UseInterpreter);

		return session;
#else
		return nullptr;
#endif
	}
};

struct MultiBackendFactory::InterpreterCreator
{
	static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd)
	{
		return SessionCreator::create<true>(cd);
	}
};

struct MultiBackendFactory::JitCreator
{
	static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd)
	{
		return SessionCreator::create<false>(cd);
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

struct MultiBackendFactory::PortableMirCreator
{
	static SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd)
	{
#if HISE_MINIMAL_SNEX_RUNTIME
		File f(cd.getUri());

		MemoryBlock mb;

		if (f.getFileExtension() == ".snob")
		{
			f.loadFileAsData(mb);
		}
		else if (f.getFileExtension() == ".snex" || f.getFileExtension() == ".h")
		{
			auto code = f.loadFileAsString();
			snex::cppgen::SnexCppConverter exporter(cd, nullptr);
			auto [ok, data] = exporter.createSnob();

			if (!ok.wasOk())
				return new mir_runtime::PortableMirSnexObject(cd, Result::fail(ok.toMessageWithLocation()));

			mb = std::move(data);
		}

		if (mb.getSize() > 0)
		{
			auto p = new mir_runtime::PortableMirSnexObject(cd, mb);
			return p;
		}

#endif
		return nullptr;
	}
};

void MultiBackendFactory::registerTypes()
{
#if HISE_INCLUDE_SNEX
	if (getFactoryId() == Identifier("jit"))
		registerType<JitCreator>();

	if (getFactoryId() == Identifier("debug") || getFactoryId() == Identifier("interpreter"))
		registerType<InterpreterCreator>();
#endif

#if HISE_MINIMAL_SNEX_RUNTIME
	if (getFactoryId() == Identifier("snob"))
		registerType<PortableMirCreator>();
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

#if HISE_MINIMAL_SNEX_RUNTIME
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
