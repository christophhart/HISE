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

namespace snex {
namespace jit {
using namespace juce;


class ClassParser : public BlockParser
{
public:

	ClassParser(BaseCompiler* c, const juce::String& code);
	ClassParser(BaseCompiler* c, const ParserHelpers::CodeLocation& l, int codeLength);
	virtual ~ClassParser() {};

	TemplateParameter::List templateArguments;
	NamespacedIdentifier enclosingTemplate;

	// Only the root parser receives a linker-provided prefix. A later declaration with
	// the same name is still user source, not a continuation of that prefix.
	StringArray linkedNamespaces;
	int numLinked = 0, linkedNamespaceEnd = 0;
	bool inLinkedNamespace = false;

	void registerTemplateArguments(TemplateParameter::List& templateList, const NamespacedIdentifier& scopeId);

	StatementPtr addConstructorToComplexTypeDef(StatementPtr def, const Array<NamespacedIdentifier>& ids, bool matchSemicolon) override;

	StatementPtr parseStatement(bool mustHaveSemicolon) override;
	StatementPtr parseVariableDefinition();
	StatementPtr parseFunction(const Symbol& s) override;
	StatementPtr parseSubclass(NamespaceHandler::Visibility defaultVisibility);

	NamespaceHandler::Visibility parseVisibility();

	StatementPtr parseVisibilityStatement();

	StatementPtr parseTypeCastOverload();
};


}
}
