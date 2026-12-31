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
namespace jit {
using namespace juce;


class ClassCompiler final : public BaseCompiler
{
public:

	ClassCompiler(BaseScope* parentScope_, NamespaceHandler& handler, const NamespacedIdentifier& classInstanceId = {}) :
		BaseCompiler(handler),
		instanceId(classInstanceId),
		parentScope(parentScope_),
		lastResult(Result::ok())
	{
		if (auto gs = parentScope->getGlobalScope())
		{
			const auto& optList = gs->getOptimizationPassList();

			if (!optList.isEmpty())
			{
				OptimizationFactory f;

				for (const auto& id : optList)
					addOptimization(f.createOptimization(id), id);
			}
		}

		newScope = new FrontendFunctionCollection(parentScope, classInstanceId);
	};

	virtual ~ClassCompiler()
	{
		syntaxTree = nullptr;
	}

	enum class Mode { Declarations, ValidateFunctions, Compile };
	Array<FunctionCollectionBase::NativeRoot> nativeRoots;
	bool deferNativeRoots = false;
	StringArray linkedNamespaces;
	int linkedNamespaceEnd = 0;

	FrontendFunctionCollection* compileAndGetScope(const ParserHelpers::CodeLocation& classStart, int length, Mode mode)
	{
		hise::UriErrorLogger::SimpleProfiler frontend("frontend compilation");
		ClassParser parser(this, classStart, length);
		parser.linkedNamespaces = linkedNamespaces;
		linkedNamespaceEnd = 0;

		nativeRoots.clearQuick();
		if (newScope == nullptr)
		{
			newScope = new FrontendFunctionCollection(parentScope, instanceId);
		}

		newScope->pimpl->handler = &namespaceHandler;

		try
		{
			parser.currentScope = newScope->pimpl;

			setCurrentPass(BaseCompiler::Parsing);

			NamespaceHandler::ScopedNamespaceSetter sns(namespaceHandler, Identifier());

			{
				hise::UriErrorLogger::SimpleProfiler parsing("class parsing");
				namespaceHandler.registerParameterEnum({});
				syntaxTree = parser.parseStatementList();
				if (parser.numLinked != linkedNamespaces.size())
					classStart.throwError("Missing linked namespace in compiler input");
				linkedNamespaceEnd = parser.linkedNamespaceEnd;
			}

			auto sTree = dynamic_cast<SyntaxTree*>(syntaxTree.get());

			executePass(ComplexTypeParsing, newScope->pimpl, sTree);

			newScope->pimpl->getRootData()->finalise();

			executePass(DataAllocation, newScope->pimpl, sTree);
			executePass(DataInitialisation, newScope->pimpl, sTree);
			executePass(PreSymbolOptimization, newScope->pimpl, sTree);
			executePass(ResolvingSymbols, newScope->pimpl, sTree);
			executePass(TypeCheck, newScope->pimpl, sTree);

			// Parsing establishes layout, but numeric defaults are written during DataInitialisation.
			if (mode == Mode::Declarations)
			{
				lastResult = namespaceHandler.validateHeapElements();
				return nullptr;
			}

			executePass(PostSymbolOptimization, newScope->pimpl, sTree);

			executePass(FunctionTemplateParsing, newScope->pimpl, sTree);
			executePass(FunctionParsing, newScope->pimpl, sTree);

			// Function bodies have now been resolved and type checked. Editor validation must
			// not compile functions, initialise native roots or call user constructors.
			if (mode == Mode::ValidateFunctions)
			{
				classStart.test(namespaceHandler.validateHeapElements());
				return nullptr;
			}

			executePass(FunctionCompilation, newScope->pimpl, sTree);

			if (lastResult.wasOk())
			{
				// Include specialisations created while parsing function bodies, before any root hooks run.
				classStart.test(namespaceHandler.validateHeapElements());
				auto deferred = deferNativeRoots ? &nativeRoots : nullptr;
				lastResult = newScope->pimpl->getRootData()->callRootConstructors(deferred);
			}
		}
		catch (ParserHelpers::Error& e)
		{
			syntaxTree = nullptr;
			if (mode == Mode::ValidateFunctions)
				throw; // Preserve the structured source location for the editor.

			auto m = e.toString(useCodeSnippetInErrorMessage() ? ParserHelpers::Error::Format::CodeExample : ParserHelpers::Error::Format::LineNumbers);

			logMessage(BaseCompiler::Error, m, (int)(e.location.location - e.location.program));
			lastResult = Result::fail(m);
		}

		// Only executable compilation transfers ownership. A failed declaration pass has no caller
		// to take the scope, just like a successful declaration pass above.
		return mode == Mode::Compile ? newScope.release() : nullptr;
	}

	FrontendFunctionCollection* compileAndGetScope(const juce::String& code, Mode mode = Mode::Compile)
	{


		ParserHelpers::CodeLocation loc(code.getCharPointer(), code.getCharPointer());

		return compileAndGetScope(loc, code.length(), mode);
	}

	Result getLastResult() { return lastResult; }

	ScopedPointer<FrontendFunctionCollection> newScope;



	Result lastResult;

	BaseScope* parentScope;
	NamespacedIdentifier instanceId;

	Operations::Statement::Ptr syntaxTree;
};



}
}