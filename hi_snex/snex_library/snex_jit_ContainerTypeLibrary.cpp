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

namespace jit
{

ContainerNodeBuilder::ContainerNodeBuilder(Compiler& c, int numChannels, bool offline) :
	TemplateClassBuilder(c, NamespacedIdentifier("container").getChildId(offline ? "offline" : "chain"))
{
	setDescription("Processes all nodes serially\n#### Template Parameters:\n"
	               "- **ParameterClass**: a class template (parameter::xxx) that defines the parameter connections\n"
	               "- **ProcessorTypes**: a dynamic list of nodes that are processed.\n");

	addTypeTemplateParameter("ParameterClass");
	addVariadicTypeTemplateParameter("ProcessorTypes");
	addFunction(TemplateClassBuilder::VariadicHelpers::getFunction);

	setInitialiseStructFunction([](const TemplateObject::ConstructData& cd, StructType* st)
	{
		auto pType = TemplateClassBuilder::Helpers::getSubTypeFromTemplate(st, 0);

		// Native nodes and SNEX_NODE declarations both supply IsNode.
		for (int i = 1; i < cd.tp.size(); i++)
		{
			auto type = cd.tp[i].type.getTypedComplexType<StructType>();

			if (!type->hasInternalProperty("IsNode"))
			{
				String s;
				s << type->toString() << " is not declared as node";

				*cd.r = Result::fail(s);
				return;
			}
		}

		// A handwritten node need not fix a channel count. Keep the chain overloads in that
		// case and resolve each child's callback against the actual block or frame type.
		auto first = cd.tp[1].type.getTypedComplexType<StructType>();
		st->setInternalProperty(WrapIds::NumChannels, first->getInternalProperty(WrapIds::NumChannels, 0));

		st->setInternalProperty(WrapIds::IsNode, 1);

		if (!ParameterBuilder::Helpers::isParameterClass(TypeInfo(pType)))
		{
			String s;
			s << "Expected parameter class at Index 0: " << pType->toString();
			*cd.r = Result::fail(s);
		}

		st->addMember("parameters", TypeInfo(pType, false, false), "Parameter connections for the child nodes.");
	});

	addInitFunction(TemplateClassBuilder::VariadicHelpers::initVariadicMembers<1>);
	
	addFunction(ParameterBuilder::Helpers::getParameterFunction);
	addFunction(ParameterBuilder::Helpers::setParameterFunction);
	addFunction(constructorFunction);

	using Callback = Types::ScriptnodeCallbacks;
	auto addCallback = [this, &c, offline](Callback::ID id, int channels)
	{
		auto f = Callback::getPrototype(&c, id, channels);
		// Offline controls participate in preparation and reset but never receive audio or events.
		if (offline && id != Callback::PrepareFunction && id != Callback::ResetFunction)
		{
			f.inliner = Inliner::createHighLevelInliner(f.id, [](InlineData* b)
			{
				auto d = b->toSyntaxTreeData();
				d->target = new Operations::Noop(d->location);
				return Result::ok();
			});
		}
		else
			f.inliner = Inliner::createHighLevelInliner(f.id, defaultForwardInliner);
		addFunction([f](StructType*) { return f; });
	};

	jassert(numChannels != -1);
	addCallback(Callback::PrepareFunction, numChannels);
	addCallback(Callback::ResetFunction, numChannels);
	addCallback(Callback::HandleEventFunction, numChannels);

	for (int channels = 1; channels <= numChannels; ++channels)
	{
		addCallback(Callback::ProcessFunction, channels);
		addCallback(Callback::ProcessFrameFunction, channels);
	}

	addPostFunctionBuilderInitFunction(TemplateClassBuilder::Helpers::redirectProcessCallbacksToFixChannel);
}

FunctionData ContainerNodeBuilder::constructorFunction(StructType* st)
{
	if (st->hasConstructor())
	{
		FunctionData f;
		f.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor));
		f.returnType = TypeInfo(Types::ID::Void);
		f.inliner = Inliner::createHighLevelInliner(f.id, defaultForwardInliner);

		return f;
	}
	else
	{
		return {};
	}
}

juce::Result ContainerNodeBuilder::defaultForwardInliner(InlineData* b)
{
	auto d = b->toSyntaxTreeData();
	auto st = TemplateClassBuilder::Helpers::getStructTypeFromInlineData(b);
	auto id = Operations::as<Operations::FunctionCall>(d->expression)->function.id.id;

	constexpr int ParameterOffset = 1;

	d->target = TemplateClassBuilder::VariadicHelpers::callEachMember(d, st, id, ParameterOffset);
	return Result::ok();
}

}

namespace Types {
Result ContainerLibraryBuilder::registerTypes()
{
	ContainerNodeBuilder chain(c, numChannels);
	SET_SNEX_DOCS(&chain, container::chain);
	chain.flush();

	ContainerNodeBuilder offline(c, numChannels, true);
	offline.setDescription("Holds parameter-driven controls outside the audio path");
	offline.flush();

	return Result::ok();
}

}

}