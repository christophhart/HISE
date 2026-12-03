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
			bl.uri = cd.rootDirectory.getChildFile(cd.uri).getFullPathName();
			return bl.withSubId(cd.instanceId);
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
			SnexSession(getLocation(cd).processorId,
				std::unique_ptr<CodeProvider>(new BackendCodeProvider(getMainController(), getLocation(cd))))
		{
			auto jp = dynamic_cast<JavascriptProcessor*>(cd.owner);
			setExternalDataHolder(jp);
			jp->addSnexSession(this);

			auto& provider = static_cast<BackendCodeProvider&>(getCodeProvider());
			jp->addFileWatcher(provider.file->getFile());
		}

		void clearRuntimeCallables() override
		{
			SnexSession::clearRuntimeCallables();

			for(auto s: hiseRuntimeClasses)
				getGlobalScope().deregisterObject(s);

			hiseRuntimeClasses.clear();

			runtimeCallablesFinalised = false;
		}

		void finaliseRuntimeCallables() override
		{
			if (runtimeCallablesFinalised)
				return;

			ReferenceCountedArray<HiseScriptFunctionClass> newClasses;

			if (!runtimeCallables.empty())
			{
				for (const auto& item : runtimeCallables)
				{
					auto id = NamespacedIdentifier(item.classId).getChildId(item.methodName);

					auto found = false;

					for (auto c : newClasses)
					{
						if (c->getClassName() == id.getParent())
						{
							c->registerCallable(item.methodName, item.callback);
							found = true;
							break;
						}
					}

					if (!found)
					{
						auto newClass = new HiseScriptFunctionClass(id.getParent());
						newClass->registerCallable(item.methodName, item.callback);
						newClasses.add(newClass);
					}
				}
			}

			for (auto c : newClasses)
			{
				hiseRuntimeClasses.add(c->getClassName());
				c->addToGlobalScope(getGlobalScope());
			}

			newClasses.clear();

			auto ok = compileFromSource();

			if (!ok.wasOk())
			{
				for(auto c: hiseRuntimeClasses)
					getGlobalScope().deregisterObject(c);

				hiseRuntimeClasses.clear();

				throw convertToUriError(ok);
			}

			runtimeCallablesFinalised = true;
		}

		void onUriBreakpointEvent(const UriBreakpoint& knownBreakpoint, const UriError& breakpointEvent)
		{
			SnexSession::onUriBreakpointEvent(knownBreakpoint, breakpointEvent);

			auto mc = getMainController();

			SafeAsyncCall::call<BackendSnexObject>(*this, [breakpointEvent, mc](BackendSnexObject& bso)
			{
				PopupIncludeEditor::gotoUriLocation(&bso, mc->getLastActiveEditor(), breakpointEvent);
			});
		};

		String createCppCode() const
		{
			using namespace snex::cppgen;

			auto classId = getCodeProvider().getInstanceId().toString();
			auto filePathUri = getCodeProvider().getUri();

			Base b(Base::OutputType::AddTabs);

			Array<NamespacedIdentifier> baseClass({ NamespacedIdentifier::fromString("snex::HardcodedSnexObject") });
			snex::jit::TemplateParameter::List empty;

			{
				b << "#pragma once";

				b.addEmptyLine();
				cppgen::Namespace ns(b, "snex2cpp", false);

				b.addEmptyLine();
				cppgen::UsingNamespace(b, NamespacedIdentifier::fromString("hise"));
				cppgen::UsingNamespace(b, NamespacedIdentifier::fromString("snex::Types"));
				b.addEmptyLine();

				b.addComment("C++ code for SNEX file " + classId, Base::CommentType::FillTo80);
				Struct classObject(b, Identifier(classId), baseClass, empty, true);

				Macro(b, "SN_CREATE_CALLABLE", { classId, filePathUri.quoted() }, true);
				b.addEmptyLine();
				b.addComment("Begin of copied SNEX code" + classId, Base::CommentType::FillTo80Light);

				b << getCodeProvider().getContent(filePathUri).second;

				b.addEmptyLine();
				b.addComment("End of copied SNEX code" + classId, Base::CommentType::FillTo80Light);

				

				for (auto cb : runtimeCallables)
				{
					String x;
					x << "SN_BEGIN_RUNTIME_CLASS(_" << cb.classId.toString() << ");";
					b << x;

					int numArgs = cb.callback.getNumArguments();
					auto isVoid = cb.callback.returnType == Types::ID::Void;

					String defName = "SN_RUNTIME_DISPATCH_";

					if (isVoid)
						defName << "VOID_";

					defName << String(numArgs);

					StringArray args;

					if (!isVoid)
						args.add(cb.callback.returnType == Types::ID::Block ?
							"snex::block" : Types::Helpers::getCppTypeName(cb.callback.returnType));

					args.add(cb.methodName.toString());

					for (int i = 0; i < numArgs; i++)
					{
						auto t = cb.callback.getArgumentTypes()[i];
						auto tid = t == Types::ID::Block ? "snex::block" : Types::Helpers::getCppTypeName(t);
						auto pn = Types::Helpers::getTypeCharAsString(t) + String(i + 1);

						args.add(tid);
						args.add(pn);
					}

					Macro(b, defName, args, true);

					x = "";
					x << "SN_END_RUNTIME_CLASS(" << cb.classId << ")";
					b << x;
					b.addEmptyLine();
				}

				b << "void registerCallbacks() override";

				StatementBlock sb(b);
				{
					//registerCallback<int, int>(SN_CALLABLE_THIS_1(funky));

					for (const auto& f : functionMap)
					{
						int numArgs = f.second.getNumArguments();
						auto isVoid = f.second.returnType == Types::ID::Void;

						String def;
						def << "registerCallback<";

						def << (f.second.returnType == Types::ID::Block ?
							"snex::block" : Types::Helpers::getCppTypeName(f.second.returnType));

						for (int i = 0; i < numArgs; i++)
							def << ", " << (f.second.getArgumentTypes()[i] == Types::ID::Block ?
								"snex::block" : Types::Helpers::getCppTypeName(f.second.getArgumentTypes()[i]));

						bool hasBlockArgument = false;

						for (int i = 0; i < numArgs; i++)
							hasBlockArgument |= f.second.getArgumentTypes()[i] == Types::ID::Block;

						if (hasBlockArgument)
						{
							StringArray arguments;

							for (int i = 0; i < numArgs; i++)
							{
								String a = "a.arguments[" + String(i) + "]";

								if (f.second.getArgumentTypes()[i] == Types::ID::Block)
									a = "snex::Callable::bufferToBlock(" + a + ")";

								arguments.add(a);
							}

							def << ">(\"" << f.first.toString() <<
								"\", [this](const var::NativeFunctionArgs& a) { ";

							if (isVoid)
								def << "this->" << f.first.toString() << "(" << arguments.joinIntoString(", ") <<
									"); return var(); });";
							else
								def << "return this->" << f.first.toString() << "(" <<
									arguments.joinIntoString(", ") << "); });";
						}
						else
						{
							def << ">(SN_CALLABLE_";
							def << (isVoid ? "VOID_" : "THIS_");
							def << String(numArgs);
							def << "(" << f.first.toString() << "));";
						}

						b << def;
					}
				}

			}

			return b.toString();

		}

	private:

		struct HiseScriptFunctionClass : public jit::JitCallableObject
		{
			HiseScriptFunctionClass(const NamespacedIdentifier& className) :
				JitCallableObject(className)
			{};

			void registerCallable(const Identifier& id, const Callable& f)
			{
				jassert(!finalised);

				auto i = new Item();
				i->callback = f;
				i->fData.id = getClassName().getChildId(id);
				i->fData.object = reinterpret_cast<uint8*>(i) + offsetof(Item, callback);
				i->fData.returnType = TypeInfo(f.returnType, false, false, true);

				switch (f.returnType)
				{
				case Types::ID::Integer:
					i->addVariadic<int>(f.getArgumentTypes(), f.getNumArguments());
					break;
				case Types::ID::Double:
					i->addVariadic<double>(f.getArgumentTypes(), f.getNumArguments());
					break;
				case Types::ID::Float:
					i->addVariadic<float>(f.getArgumentTypes(), f.getNumArguments());
					break;
				case Types::ID::Block:
					i->addVariadic<void*>(f.getArgumentTypes(), f.getNumArguments());
					break;
				case Types::ID::Void:
					i->addVariadic<void>(f.getArgumentTypes(), f.getNumArguments());
					break;
				}

				items.add(i);
			}

			void registerAllObjectFunctions(GlobalScope* gs) override
			{
				for (const auto& i : items)
				{
					addFunction(new FunctionData(i->fData));
				}
			}

			void addToGlobalScope(GlobalScope& gs)
			{
				if (auto blockType = gs.getBlockType())
				{
					for (auto i : items)
						i->fData.replaceBlockWithDynType(blockType);
				}

				gs.registerObjectFunction(this);
				finalised = true;
			}

		private:

			struct Item
			{
				template <typename RT, typename... Ts> void addVariadic(const Types::ID* args, int numArgs)
				{
					if constexpr (sizeof...(Ts) > Callable::NumMaxArguments)
						return;
					else
					{
						if (numArgs == 0)
						{
							fData.function = (void*)Callable::callStatic<RT, Ts...>;
							return;
						}

						auto firstType = args[0];
						jit::Symbol a;
						a.id = NamespacedIdentifier("a" + String(numArgs));
						a.typeInfo = TypeInfo(firstType);
						a.resolved = true;
						fData.args.add(a);

						switch (firstType)
						{
						case Types::ID::Integer:
							addVariadic<RT, Ts..., int>(args + 1, numArgs - 1);
							break;
						case Types::ID::Double:
							addVariadic<RT, Ts..., double>(args + 1, numArgs - 1);
							break;
						case Types::ID::Float:
							addVariadic<RT, Ts..., float>(args + 1, numArgs - 1);
							break;
						case Types::ID::Block:
							addVariadic<RT, Ts..., void*>(args + 1, numArgs - 1);
							break;
						}
					}
				}

				Callable callback;
				FunctionData fData;
			};

			bool finalised = false;
			OwnedArray<Item> items;
		};

		bool runtimeCallablesFinalised = false;
		Array<NamespacedIdentifier> hiseRuntimeClasses;

		JUCE_DECLARE_WEAK_REFERENCEABLE(BackendSnexObject);
	};

	void registerTypes() override
	{
		registerType<BackendSnexObject>();
	}

	struct CppCodeCollection
	{
		struct Item
		{
			String filePathUri;
			String classId;
			String content;
		};

		std::pair<String, String> includeFile;
		std::vector<Item> generatedFiles;

		String dump() const
		{
			String s;
			String nl = "\n";
			s << "###### " << includeFile.first << " - content: #########################" << nl;
			s << includeFile.second << nl;

			for (auto f : generatedFiles)
			{
				s << "###### " << f.filePathUri << " - content: ############################" << nl;
				s << f.content << nl;
			}

			return s;
		}

		bool writeToFiles(const File& baseDirectory) const
		{
			auto ic = baseDirectory.getChildFile(includeFile.first);
			ic.replaceWithText(includeFile.second);

			for (auto f : generatedFiles)
			{
				auto gf = baseDirectory.getChildFile(f.filePathUri);
				gf.replaceWithText(f.content);
			}
		}
	};

	CppCodeCollection createCppCode()
	{
		using namespace snex::cppgen;

		CppCodeCollection code;

		code.includeFile.first = "snex_objects.cpp";
		Base b(Base::OutputType::AddTabs);

		StringArray createdUris;

		for (auto o : createdObjects)
		{
			if (auto bo = dynamic_cast<BackendSnexObject*>(o))
			{
				auto uri = bo->getCodeProvider().getUri();

				if (createdUris.contains(uri))
					continue;

				bo->finaliseRuntimeCallables();

				CppCodeCollection::Item f;

				f.filePathUri = uri;
				f.classId = bo->getCodeProvider().getInstanceId().toString();
				f.content = bo->createCppCode();

				code.generatedFiles.push_back(f);
				createdUris.add(uri);
			}
		}

		b << "#pragma once";
		b << "#include <JuceHeader.h>";

		b.addEmptyLine();
		b.addComment("Includes", Base::CommentType::FillTo80);

		for (const auto& f : code.generatedFiles)
		{
			String l;
			l << "#include " << String(f.filePathUri).quoted();
			b << l;
		}

		b.addEmptyLine();
		b.addComment("Factory Definition", Base::CommentType::FillTo80);

		{
			Struct ff(b, "FrontendFactory", { NamespacedIdentifier::fromString("SnexCallableObjectBase::Factory") }, {}, true);

			b << "void registerTypes() override";

			StatementBlock sb(b);
			{
				for (auto f : code.generatedFiles)
				{
					String def;
					def << "registerType<snex2cpp::" << f.classId << ">()";
					b << def;
				}
			}
		}

		b << "GET_FRONTEND_FACTORY;";

		code.includeFile.second = b.toString();

		return code;
	}
};


} // namespace hise