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
namespace cppgen {

String SnexSessionExporter::CppCodeCollection::dump() const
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

bool SnexSessionExporter::CppCodeCollection::writeToFiles(const File& baseDirectory) const
{
	auto ok = true;

	auto ic = baseDirectory.getChildFile(includeFile.first);
	ok &= ic.replaceWithText(includeFile.second);

	for (auto f : generatedFiles)
	{
		auto gf = baseDirectory.getChildFile(f.filePathUri);
		ok &= gf.replaceWithText(f.content);
	}

	return ok;
}

SnexSessionExporter::CppCodeCollection SnexSessionExporter::createCppCode(ReferenceCountedArray<SnexSession>& list)
{
	using namespace snex::cppgen;

	CppCodeCollection code;

	code.includeFile.first = "snex_objects.cpp";
	Base b(Base::OutputType::AddTabs);

	StringArray createdUris;

	for (auto session : list)
	{
		auto uri = session->getCodeProvider().getUri();

		if (createdUris.contains(uri))
			continue;

		session->finaliseRuntimeCallables();

		CppCodeCollection::Item f;

		f.filePathUri = uri;
		f.classId = session->getCodeProvider().getInstanceId().toString();
		f.content = createCppCode(session);

		code.generatedFiles.push_back(f);
		createdUris.add(uri);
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
				def << "registerType<snex2cpp::" << f.classId << ">();";
				b << def;
			}
		}

		b.addEmptyLine();
		b << "Identifier getFactoryId() const override { return \"cpp\"; }";
		b.addEmptyLine();
	}

	b << "GET_FRONTEND_FACTORY;";

	code.includeFile.second = b.toString();

	return code;
}

String SnexSessionExporter::createCppCode(SnexSession::Ptr session) const
{
	auto classId = session->getCodeProvider().getInstanceId().toString();
	auto filePathUri = session->getCodeProvider().getUri();

	Diagnostics::Source source;
	source.baseLocation = session->getBaseLocation();
	source.code = session->getCodeProvider().getContent(filePathUri).second;
	source.numChannels = session->getNumChannels();

	auto report = Diagnostics::createReport(source);
	Diagnostics::annotateFunctionCalls(report);

	SnexCallableObjectBase::RuntimeCallableList usedCallables;

	std::map<Identifier, SnexCallableObjectBase::RuntimeCallableList> allClasses, usedRuntimeClasses;

	session->forEachRuntimeCallable([&](const SnexCallableObjectBase::RuntimeCallable& cb) -> bool
	{
		allClasses[cb.classId].push_back(cb);
		return false;
	});

	report->rootScope->forEach([&](const UriLocationTree& item)
	{
		if (item.category == Identifier("call"))
		{
			SnexCallableObjectBase::RuntimeCallable rb;
			rb.classId = item.data->getProperty("objectId").toString();
			rb.methodName = item.id.toString().fromLastOccurrenceOf("::", false, false);

			for (auto& [classId, callables]: allClasses)
			{
				if (rb.classId == classId)
				{
					for (auto& cb : callables)
					{
						if (cb.methodName == rb.methodName)
						{
							usedRuntimeClasses[classId].push_back(cb);
							return false;
						}
					}

				}
			}
		}

		return false;
	});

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

		cppgen::SnexCppConverter converter(session->getBaseLocation(), source.code);

		b << converter.createCode();

		b.addEmptyLine();
		b.addComment("End of copied SNEX code" + classId, Base::CommentType::FillTo80Light);

		

		for(const auto& [classId, callables]: usedRuntimeClasses)
		{
			String x;
			x << "SN_BEGIN_RUNTIME_CLASS(_" << classId.toString() << ");";
			b << x;

			int idx = 0;

			for (const auto& cb : callables)
			{
				int numArgs = cb.callback.getNumArguments();
				auto isVoid = cb.callback.returnType == Types::ID::Void;

				String defName = "SN_RUNTIME_DISPATCH_";

				if (isVoid)
					defName << "VOID_";

				defName << String(numArgs);

				StringArray args;

				args.add(String(idx++));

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
			}

			x = "";
			x << "SN_END_RUNTIME_CLASS(" << classId << ");";
			b << x;
			b.addEmptyLine();
		};

		b.addComment("virtual registration overrides", Base::CommentType::FillTo80Light);
		b.addEmptyLine();

		b << "void registerCallbacks() override";
		{
			StatementBlock sb(b);

			//registerCallback<int, int>(SN_CALLABLE_THIS_1(funky));

			session->forEachFunction([&](const std::pair<Identifier, Callable>& f) -> bool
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
				;
				return false;
			});
		}

#if 0
		void finaliseRuntimeCallables() override
		{
			Runtime.buildIndexes({ "callTest" });
		}
#endif

		b.addEmptyLine();
		b << "void finaliseRuntimeCallables() override";
		{
			StatementBlock sb(b);

			b << "initialiseScriptnodeFunctions(*this);";
			
			if (!usedRuntimeClasses.empty())
				b.addEmptyLine();

			for (const auto& [classId, callables]: usedRuntimeClasses)
			{
				String s;
				s << classId << ".buildIndexes({ %ARGS% });";

				StringArray sa;

				for (auto cb : callables)
					sa.add(cb.methodName.toString().quoted());
					
				s = s.replace("%ARGS%", sa.joinIntoString(", "));
				b << s;
			}
		}

	}

	return b.toString();
}

} // namespace cppgen
} // namespace snex
