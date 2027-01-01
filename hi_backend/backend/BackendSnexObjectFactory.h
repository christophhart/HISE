/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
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
*   Commercial licenses for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hise.audio/
*
*   HISE is based on the JUCE library,
*   which must be separately licensed for closed source applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace hise {

using namespace juce;


struct BackendSnexObjectFactory : public SnexCallableObjectBase::Factory
{
	struct BackendCodeProvider : public SnexSession::CodeProvider,
								 public ControlledObject
	{
		BackendCodeProvider(MainController* mc, const UriLocation& baseLocation_) :
			ControlledObject(mc),
			baseLocation(baseLocation_)
		{
			// must be resolved to a full path already
			jassert(File::isAbsolutePath(baseLocation.uri));

			File f(baseLocation.uri);
			file = getMainController()->getExternalScriptFile(f, true);
		};

		String getUri() const override 
		{
			return baseLocation.uri;
		}

		std::pair<bool, String> getContent(const String& uri) const override
		{
			return { true, file->getFileDocument().getAllContent() };
		}

		bool saveCode(const String&) override 
		{
			file->saveFile();
			return true;
		}

		Identifier getInstanceId() const override
		{
			auto instanceId = baseLocation.processorId.fromLastOccurrenceOf("/", false, false);

			// must not be empty;
			jassert(instanceId.isNotEmpty());

			// an instance ID must be a valid C++ identifier before it arrives here...
			jassert(Types::Helpers::getValidCppVariableName(instanceId) == instanceId);

			return Identifier(instanceId);
		}

		UriLocation baseLocation;

		ExternalScriptFile::Ptr file;
	};

	struct BackendSnexObject : public ControlledObject,
							   public SnexSession
	{
		static UriLocation getLocation(const CreateData& cd)
		{
			auto jp = dynamic_cast<JavascriptProcessor*>(cd.owner);
			jassert(jp != nullptr);

			UriLocation bl;
			bl.processorId << jp->getUriProcessorId();
			bl.uri = cd.rootDirectory.getChildFile(cd.getUri()).getFullPathName();
			return bl.withSubId(cd.getInstanceId());
		}

		static SnexCallableObjectBase::Ptr create(const CreateData& cd)
		{
			auto jp = dynamic_cast<JavascriptProcessor*>(cd.owner);
			auto bl = getLocation(cd);

			if (auto existing = jp->getSnexSession(bl))
			{
				if (auto backend = dynamic_cast<BackendSnexObject*>(existing.get()))
				{
					// Shadow parsing may have cleared this watcher before onInit.
					auto& provider = static_cast<BackendCodeProvider&>(backend->getCodeProvider());
					jp->addFileWatcher(provider.file->getFile());
					return backend;
				}

				auto error = UriError::fail("SNEX session identity is already used by a different session type");
				error.fillLocation(bl);
				throw error;
			}

			return new BackendSnexObject(cd);
		}

		BackendSnexObject(const CreateData& cd) :
			ControlledObject(dynamic_cast<Processor*>(cd.owner)->getMainController()),
			SnexSession(cd, std::unique_ptr<CodeProvider>(new BackendCodeProvider(getMainController(), getLocation(cd))))
		{
			auto jp = dynamic_cast<JavascriptProcessor*>(cd.owner);
			setExternalDataHolder(jp);
			jp->addSnexSession(this);
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
			libraryWatches = jp->getLibraryWatches();
#endif

			auto& provider = static_cast<BackendCodeProvider&>(getCodeProvider());
			jp->addFileWatcher(provider.file->getFile());
		}

#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
		std::weak_ptr<JavascriptProcessor::LibraryWatches> libraryWatches;

		snex::jit::SourceLibraries::Provider::Ptr getSourceLibraries() override
		{
			// Sessions can outlive a project switch. Resolve the host root for each analysis.
			const auto root = getMainController()->getCurrentFileHandler().getRootFolder();
			if (root == File()) return nullptr;
			auto watches = libraryWatches.lock();
			return new snex::jit::SourceLibraries::Provider(root, watches ? watches->dependencyCallback() : nullptr);
		}
#endif

		void onUriBreakpointEvent(const UriBreakpoint& knownBreakpoint, const UriError& breakpointEvent)
		{
			SnexSession::onUriBreakpointEvent(knownBreakpoint, breakpointEvent);

			auto mc = getMainController();

			SafeAsyncCall::call<BackendSnexObject>(*this, [breakpointEvent, mc](BackendSnexObject& bso)
			{
				PopupIncludeEditor::gotoUriLocation(&bso, mc->getLastActiveEditor(), breakpointEvent);
			});
		};

		JUCE_DECLARE_WEAK_REFERENCEABLE(BackendSnexObject);
	};

	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("snex"); }

	void registerTypes() override
	{
		registerType<BackendSnexObject>();
	}
};


} // namespace hise