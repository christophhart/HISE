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

namespace snex::cppgen
{
String SnexSessionExporter::CppCodeCollection::dump() const
{
	if (result.failed())
		return result.getErrorMessage();
	String s;
	s << "// " << includeFile.first << "\n" << includeFile.second;
	for (const auto& f : generatedFiles)
		s << "\n// " << f.filePathUri << "\n" << f.content;
	return s;
}

bool SnexSessionExporter::CppCodeCollection::writeToFiles(const File& baseDirectory) const
{
	if (result.failed())
		return false;
	for (const auto& f : generatedFiles)
		if (!baseDirectory.getChildFile(f.filePathUri).replaceWithText(f.content))
			return false;
	return baseDirectory.getChildFile(includeFile.first).replaceWithText(includeFile.second);
}

SnexSessionExporter::CppCodeCollection SnexSessionExporter::createCppCode(ReferenceCountedArray<SnexSession>& list)
{
	CppCodeCollection code;
	StringArray uris;
	for (auto* session : list)
	{
		const auto uri = session->getCodeProvider().getUri();
		if (uris.contains(uri))
			continue;

		CppCodeCollection::Item item;
		// Neither the file name nor the C++ identifier should contain user-supplied path components.
		item.classId = "Object_" + String::toHexString(uri.hashCode64());
		item.filePathUri = item.classId + ".h";
		for (const auto& other : code.generatedFiles)
			if (other.classId == item.classId)
				code.result = Result::fail("Generated identifier collision: " + uri);
		try
		{
			if (code.result.wasOk())
				code.result = generate(*session, item);
		}
		catch (const UriError& error)
		{
			code.result = Result::fail(uri + ": " + error.errorMessage);
		}
		if (code.result.failed())
		{
			code.generatedFiles.clear();
			return code;
		}
		code.generatedFiles.push_back(std::move(item));
		uris.add(uri);
	}

	code.includeFile.first = "snex_objects.cpp";
	auto& cpp = code.includeFile.second;
	cpp << "#include <JuceHeader.h>\n";
	for (const auto& f : code.generatedFiles)
		cpp << "#include " << f.filePathUri.quoted() << "\n";
	cpp << "\nnamespace snex2cpp\n{\nstruct Factory final : snex::SnexCallableObjectBase::Factory\n{\n"
	    << "\tjuce::Identifier getFactoryId() const override { return \"cpp\"; }\n"
	    << "\tvoid registerTypes() override\n\t{\n";
	for (const auto& f : code.generatedFiles)
		cpp << "\t\tregisterType<" << f.classId << "::Entry>();\n";
	cpp << "\t}\n};\n\nstd::unique_ptr<snex::SnexCallableObjectBase::Factory> createFactory()\n{\n"
	    << "\tauto factory = std::make_unique<Factory>();\n\tfactory->rebuild();\n\treturn factory;\n}\n}\n";
	return code;
}

namespace
{
String nativeType(Types::ID type)
{
	return type == Types::ID::Block ? "snex::block" : Types::Helpers::getTypeName(type);
}

void emitProxies(String& out, SnexSession& session, StringArray& bindings)
{
	using Host = SnexCallableObjectBase;
	const bool strip = session.getGlobalScope().getOptimizationPassList().contains(jit::OptimizationIds::NoDebugCalls);
	std::map<Identifier, Host::RuntimeCallableList> classes;
	session.forEachRuntimeCallable([&](const Host::RuntimeCallable& cb)
	{
		if (session.getUsedRuntimeSignatures().contains(cb.getFunctionSignature()))
			classes[cb.classId].push_back(cb);
		return false;
	});

	for (const auto& entry : classes)
	{
		out << "SN_BEGIN_RUNTIME_CLASS(Proxy_" << entry.first << ")\n";
		for (const auto& cb : entry.second)
		{
			const bool noop = strip && cb.isDebugCall;
			const auto& f = cb.callback;
			StringArray args;
			args.add(noop ? String("unused") : String(bindings.size()));
			if (!noop)
				bindings.add(cb.getFunctionSignature().quoted());
			if (f.returnType != Types::ID::Void)
				args.add(nativeType(f.returnType));
			args.add(cb.methodName.toString());
			for (int i = 0; i < f.getNumArguments(); ++i)
			{
				args.add(nativeType(f.getArgumentTypes()[i]));
				args.add("arg" + String(i));
			}
			out << (noop ? "\tSN_RUNTIME_NOOP_" : "\tSN_RUNTIME_DISPATCH_");
			if (f.returnType == Types::ID::Void)
				out << "VOID_";
			out << f.getNumArguments() << "(" << args.joinIntoString(", ") << ")\n";
		}
		out << "SN_END_RUNTIME_CLASS(" << entry.first << ")\n\n";
	}
}

void emitFunctions(String& out, SnexSession& session)
{
	session.forEachFunction([&](const std::pair<Identifier, Callable>& item)
	{
		const auto& f = item.second;
		StringArray types, args;
		String locals;
		types.add(nativeType(f.returnType));
		for (int i = 0; i < f.getNumArguments(); ++i)
		{
			auto t = f.getArgumentTypes()[i];
			types.add(nativeType(t));
			auto arg = "a.arguments[" + String(i) + "]";
			auto local = "arg" + String(i);
			args.add(local);
			locals << "\t\t\tauto " << local << " = ";
			if (t == Types::ID::Block)
				locals << "snex::Callable::bufferToBlock(" << arg << ");\n";
			else
				locals << "static_cast<" << nativeType(t) << ">(" << arg << ");\n";
		}
		out << "\t\tregisterCallback<" << types.joinIntoString(", ") << ">(" << item.first.toString().quoted()
		    << ", [this](const juce::var::NativeFunctionArgs& a) -> juce::var\n\t\t{\n"
		    << "\t\t\tsnex::ScopedRuntimeContext<RequiresRuntimeContext> context(*this);\n" << locals << "\t\t\t";
		if (f.returnType != Types::ID::Void)
			out << "return ";
		out << "node." << item.first << "(" << args.joinIntoString(", ") << ");\n";
		if (f.returnType == Types::ID::Void)
			out << "\t\t\treturn {};\n";
		out << "\t\t});\n";
		return false;
	});
}
}

Result SnexSessionExporter::generate(SnexSession& session, CppCodeCollection::Item& item) const
{
	using Context = SnexCallableObjectBase::CreateData::Context;
	const auto cd = session.getCreateData();
	const auto uri = session.getCodeProvider().getUri();
	const auto name = session.getCodeProvider().getInstanceId();
	const bool wrapped = cd.context == Context::WrappedTemplateNode;
	session.finaliseRuntimeCallables();
	const bool raw = cd.context == Context::RawFunctions && !session.getCompiledNodeProperties().initialised;
	if (session.getLastResult().failed())
		return Result::fail(uri + ": " + session.getLastResult().getErrorMessage());
	if (session.isSnexExclusive())
		return Result::fail(uri + ": Remove #pragma snexclusive before C++ export");

	auto& out = item.content;
	out << "#pragma once\n\nnamespace snex2cpp::" << item.classId << "\n{\n"
	    << "using namespace hise;\nusing namespace snex;\nusing namespace snex::Types;\nusing namespace scriptnode;\n\n";
	StringArray bindings;
	emitProxies(out, session, bindings);

	if (session.getExportNamespaces().isNotEmpty())
	{
		auto provider = std::make_unique<SnexSession::RawStringProvider>(session.getExportNamespaces(), uri, name);
		SnexCppConverter library(cd, std::move(provider));
		out << library.createCode({}) << "\n";
	}

	SnexCppConverter converter(cd, std::make_unique<SnexSession::RawStringProvider>(session.getExportSource(), uri, name));
	if (!wrapped)
		out << "struct RawProgram\n{\n";
	out << converter.createCode(session.getParameterEnums()) << "\n";
	if (!wrapped)
		out << "};\n";

	out << "\ntemplate <int Voices> struct Adapter final : snex::HardcodedSnexObject\n{\n"
	    << "\tusing HardcodedSnexObject::HardcodedSnexObject;\n"
	    << "\tbool hasDebugCalls() const override { return "
	    << (session.getGlobalScope().getOptimizationPassList().contains(jit::OptimizationIds::NoDebugCalls)
	        ? "false" : "true") << "; }\n"
	    << "\tstatic constexpr bool RequiresRuntimeContext = " << (bindings.isEmpty() ? "false" : "true") << ";\n"
	    << "\t" << (wrapped ? name.toString() + "<Voices>" : String("RawProgram")) << " node {};\n"
	    << "\tvoid registerCallbacks() override\n\t{\n";
	if (raw)
		emitFunctions(out, session);
	out << "\t}\n\tvoid finaliseRuntimeCallables() override\n\t{\n"
	    << "\t\tlastCompileResult = buildIndexes({ " << bindings.joinIntoString(", ") << " });\n"
	    << "\t\tif (lastCompileResult.wasOk()) lastCompileResult = initialiseScriptnodeFunctions();\n"
	    << "\t\tif (lastCompileResult.failed()) throw hise::UriError::fail(lastCompileResult.getErrorMessage());\n"
	    << "\t}\n\tjuce::Result initialiseScriptnodeFunctions() override\n\t{\n";
	if (!raw)
	{
		const auto& p = session.getCompiledNodeProperties();
		out << "\t\tauto& properties = scriptnodeFunctions.nodeProperties;\n"
		    << "\t\tproperties.isModNode = " << (int)p.isModNode << ";\n"
		    << "\t\tproperties.isPolyphonic = " << (wrapped ? String("Voices > 1") : String((int)p.isPolyphonic)) << ";\n"
		    << "\t\tproperties.hasTail = " << (int)p.hasTail << ";\n"
		    << "\t\tproperties.isSuspendedOnSilence = " << (int)p.isSuspendedOnSilence << ";\n"
		    << "\t\tproperties.getFixChannelAmount = " << p.getFixChannelAmount << ";\n"
		    << "\t\tproperties.isProcessingHiseEvent = " << (int)p.isProcessingHiseEvent << ";\n"
		    << "\t\tproperties.isNormalisedModulation = " << (int)p.isNormalisedModulation << ";\n";
		for (size_t i = 0; i < p.externalDataSlots.size(); ++i)
			out << "\t\tproperties.externalDataSlots[" << (int)i << "] = " << p.externalDataSlots[i] << ";\n";
		out << "\t\tif (auto r = bindScriptnode(*this); r.failed()) return r;\n"
		    << "\t\tif (properties.channelMaskFromDefinedCallbacks != " << (int)p.channelMaskFromDefinedCallbacks << ")\n"
		    << "\t\t\treturn juce::Result::fail(\"Native channel mask differs from SNEX\");\n";
		for (int i = 0; i < (int)cd.parameters.size(); ++i)
		{
			out << "\t\tscriptnodeFunctions.parameterFunctions.emplace_back(" << i
			    << ", this, (void*)+[](void* obj, double value)\n\t\t{\n"
			    << "\t\t\tauto& self = *static_cast<Adapter*>(obj);\n"
			    << "\t\t\tsnex::ScopedRuntimeContext<RequiresRuntimeContext> context(self);\n"
			    << "\t\t\tself.node." << (wrapped ? "template setParameter<" + String(i) + ">" : "setParameter" + String(i))
			    << "(value);\n\t\t});\n";
		}
	}
	out << "\t\treturn juce::Result::ok();\n\t}\n};\n\nstruct Entry\n{\n"
	    << "\tusing Base = snex::SnexCallableObjectBase;\n\tstatic Base::Ptr create(const Base::CreateData& cd)\n\t{\n"
	    << "\t\tif (cd.getUri() != " << JSON::toString(var(uri), true) << ") return nullptr;\n";
	if (wrapped)
		out << "\t\tif (cd.isPolyphonic()) return new Adapter<NUM_POLYPHONIC_VOICES>(cd);\n";
	out << "\t\treturn new Adapter<1>(cd);\n\t}\n};\n}\n";
	return Result::ok();
}
}
