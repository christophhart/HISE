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

SnexMetaFactory::~SnexMetaFactory()
{
	for (auto b : backends)
	{
		if (auto l = dynamic_cast<UriErrorLogger*>(b))
			l->removeListener(this);
	}
}

void SnexMetaFactory::registerCompilerBackends()
{
#if HISE_MINIMAL_SNEX_RUNTIME
	registerInternal(new mir_runtime::PortableMirSnexObject::Factory(optimizations));
#endif

#if HISE_INCLUDE_SNEX
	registerInternal(new SnexSession::Factory(false, optimizations));
	registerInternal(new SnexSession::Factory(true, optimizations));
#endif

	setCodeTransformers(transformers);
}

void SnexMetaFactory::setCodeTransformers(const jit::CodeTransformer::List& list)
{
	if (&list != &transformers)
		transformers = list;

	for (auto backend : backends)
	{
		if (auto sessionFactory = dynamic_cast<SnexSession::Factory*>(backend))
			sessionFactory->setCodeTransformers(transformers);
		if (auto snobFactory = dynamic_cast<mir_runtime::PortableMirSnexObject::Factory*>(backend))
			snobFactory->setCodeTransformers(transformers);
	}
}

Result SnexMetaFactory::addSourceToCompile(const UriLocation::WithExpression& url, const String& source, int numChannels)
{
	bool found = false;

	for (auto& existing : compiledSources)
	{
		if (existing.url == url)
		{
			existing.code = source;
			existing.numChannels = numChannels;
			found = true;
			break;
		}
	}

	if (!found)
		compiledSources.push_back({ url, source, numChannels });

	for (int i = backends.size() - 1; i >= 0; i--)
	{
		auto b = backends[i].get();

		if (!isActive(b))
			continue;

		if (auto cb = dynamic_cast<CompilerFactory*>(b))
		{
			backendErrors[b->getFactoryId()].clear();

			cb->setRuntimeCallables(callables);
			auto ok = cb->addSourceToCompile(url, source, numChannels);

			if (!ok.wasOk())
			{
				backendErrors[b->getFactoryId()].push_back(UriError::fromResult(ok, nullptr));
				String msg;
				msg << "error at " << b->getFactoryId() << ": " << ok.getErrorMessage();
				return Result::fail(msg);
			}
		}
	}

	return Result::ok();
}

std::pair<bool, String> SnexMetaFactory::createCppCode(const UriLocation::WithExpression& url) const
{
	using namespace snex::cppgen;

	String s;

	for (auto f : backends)
	{
		if (auto cb = dynamic_cast<CompilerFactory*>(f))
		{
			auto [ok, code] = cb->createCppCode(url);

			if (ok)
				s << code;
		}
	}

	return { true, s };
}

std::map<Identifier, SnexCallableObjectBase::Ptr> SnexMetaFactory::createForAllBackends(const SnexCallableObjectBase::CreateData& cd, bool finalise)
{
	std::map<Identifier, SnexCallableObjectBase::Ptr> returnList;

	SnexCallableObjectBase::List list;

	for (auto b : backends)
	{
		if (isActive(b))
		{
			if (auto p = b->create(cd))
				list.add(p);
		}
	}

	for (auto p : list)
	{
		for (const auto& cb : callables)
			p->addRuntimeCallable(cb);
	}

	if (finalise)
	{
		for (auto p : list)
		{
			currentBackend = p->getBackend();
			backendErrors[currentBackend].clear();

			if (auto l = dynamic_cast<SnexSession*>(p))
				l->errorProvider.addListener(this, false);

			try
			{
				if (auto m = dynamic_cast<mir_runtime::PortableMirSnexObject*>(p))
					m->setEnableDebugCalls(!optimizations.contains(OptimizationIds::NoDebugCalls));

				p->finaliseRuntimeCallables();

				auto ok = p->getLastCompileResult();

				if (!ok.wasOk())
					backendErrors[currentBackend].push_back(UriError::fromResult(ok, nullptr));
			}
			catch (UriError& e)
			{
				backendErrors[currentBackend].push_back(e);
			}
			

			if (auto l = dynamic_cast<SnexSession*>(p))
				l->errorProvider.removeListener(this);
		}
			
	}

	for (auto p : list)
	{
		returnList[p->getBackend()] = p;
	}

	return returnList;
}

bool SnexMetaFactory::setForceBackend(const Identifier& id)
{
	if (id.isNull() && !forcedBackend.isNull())
	{
		forcedBackend = id;
		rebuild();
		return true;
	}

	for (auto b : backends)
	{
		if (b->getFactoryId() == id)
		{
			forcedBackend = id;
			rebuild();
			return true;
		}
	}
	
	return false;
}

Array<Identifier> SnexMetaFactory::getAvailableBackends(bool filterToForced) const
{
	Array<Identifier> ids;

	for (auto b : backends)
	{
		if (!filterToForced || isActive(b))
			ids.add(b->getFactoryId());
	}

	return ids;
}

void SnexMetaFactory::registerTypes()
{
	this->items.clear();

	for (auto b : backends)
	{
		if (isActive(b))
		{
			b->rebuild();

			this->items.push_back([b](const SnexCallableObjectBase::CreateData& cd)
			{
				return b->create(cd);
			});
		}
	}

	for (auto b : backends)
		b->rebuild();
}

std::vector<UriLocation::WithExpression> SnexMetaFactory::getCompiledSources() const 
{ 
	std::vector<UriLocation::WithExpression> list;

	for (const auto& cd : compiledSources)
		list.push_back(cd.url);

	return list;
}

bool SnexMetaFactory::isActive(Factory* f) const 
{ 
	return forcedBackend.isNull() || f->getFactoryId() == forcedBackend; 
}

bool snex::SnexMetaFactory::Diagnostics::checkParity(const BackendCollection& collection, UriErrorLogger* logger)
{
#if 0
	using CallSlot = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	std::map<Identifier, String> functions;
	std::map<Identifier, String> runtimeCallables;
	std::map<Identifier, std::vector<CallSlot>> callSlots;

	for (const auto& backend : collection)
	{
		StringArray signatures;

		backend.second->forEachFunction([&](const std::pair<Identifier, Callable>& f)
		{
			signatures.add(f.second.toSignature().getFunctionSignature(f.first));
			return false;
		});

		StringArray runtimes;

		backend.second->forEachRuntimeCallable([&](const SnexCallableObjectBase::RuntimeCallable& f)
		{
			runtimes.add(f.getFunctionSignature());
			return false;
		});

		std::vector<CallSlot> slots;

		backend.second->forEachScriptnodeFunction([&](const std::pair<CallSlot, void*>& f)
		{
			if (f.second != nullptr)
				slots.push_back(f.first);

			return false;
		});

		signatures.sort(false);
		runtimes.sort(false);

		functions[backend.first] = signatures.joinIntoString(";");
		callSlots[backend.first] = slots;
		runtimeCallables[backend.first] = runtimes.joinIntoString(";");
	}

	String lastReport = "init";
	auto ok = true;

	for (const auto& r : functions)
	{
		if (lastReport != "init")
		{
			if (lastReport != r.second)
			{
				if (logger != nullptr)
				{
					int idx = 0;

					for (auto& error : functions)
					{
						auto e = UriError::fail(error.first + " function map: " + error.second);
						e.uri = error.first.toString() + "_function_map";
						e.charIndex = idx++;
						logger->logUriError(UriErrorLogger::SourceType::Diagnostics, e);
					}
				}

				ok = false;
				break;
			}
		}

		lastReport = r.second;
	}

	lastReport = "init";

	for (const auto& r : runtimeCallables)
	{
		if (lastReport != "init")
		{
			if (lastReport != r.second)
			{
				if (logger != nullptr)
				{
					int idx = 0;

					for (auto& error : runtimeCallables)
					{
						auto e = UriError::fail(error.first + " runtime callables: " + error.second);
						e.uri = error.first.toString() + "_runtime_callables";
						e.charIndex = idx++;
						logger->logUriError(UriErrorLogger::SourceType::Diagnostics, e);
					}
				}

				ok = false;
				break;
			}
		}

		lastReport = r.second;
	}

	lastReport = "init";

	for (const auto& sc : callSlots)
	{
		auto s = SnexCallableObjectBase::FunctionCollection::getCallbackSignatureList(sc.second);

		if (lastReport != "init")
		{
			if (s != lastReport)
			{
				if (logger != nullptr)
				{
					int idx = 0;

					for (auto& error : callSlots)
					{
						auto es = SnexCallableObjectBase::FunctionCollection::getCallbackSignatureList(error.second);
						auto e = UriError::fail(error.first + " scriptnode callbacks: " + es);
						e.uri = error.first.toString() + "_scriptnode_callbacks";
						e.charIndex = idx++;
						logger->logUriError(UriErrorLogger::SourceType::Diagnostics, e);
					}
				}

				ok = false;
				break;
			}
		}

		lastReport = s;
	}

	return ok;
#endif
	return true;
}

} // namespace snex
