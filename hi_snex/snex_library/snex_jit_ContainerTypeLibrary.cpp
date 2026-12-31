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

ContainerNodeBuilder::ContainerNodeBuilder(Compiler& c, const Identifier& id, int numChannels_) :
	TemplateClassBuilder(c, NamespacedIdentifier("container").getChildId(id)),
	numChannels(numChannels_)
{
	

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
	addFunction(Helpers::constructorFunction);

	addPostFunctionBuilderInitFunction(TemplateClassBuilder::Helpers::redirectProcessCallbacksToFixChannel);
	
	for (int i = 1; i < numChannels + 1; i++)
	{
		auto prototypes = Types::ScriptnodeCallbacks::getAllPrototypes(&c, i);

		for (auto& c : prototypes)
			callbacks.add(c);
	}

	for (auto& cf : callbacks)
		cf.inliner = Inliner::createHighLevelInliner(cf.id, Helpers::defaultForwardInliner);
}

void ContainerNodeBuilder::addHighLevelInliner(const Identifier& functionId, const Inliner::Func& inliner)
{
	jassert(isScriptnodeCallback(functionId));

	for (auto& cf : callbacks)
	{
		if (cf.id.id == functionId)
		{
			cf.inliner = Inliner::createHighLevelInliner(id.getChildId(functionId), inliner);
			break;
		}
	}
}

void ContainerNodeBuilder::deactivateCallback(const Identifier& id)
{
	addHighLevelInliner(id, [](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			d->target = new Operations::Noop(d->location);
			return Result::ok();
		});
}

void ContainerNodeBuilder::flush()
{
	description << "\n#### Template Parameters:\n";
	description << "- **ParameterClass**: a class template (parameter::xxx) that defines the parameter connections\n";
	description << "- **ProcessorTypes**: a dynamic list of nodes that are processed.\n";

	/** TODO

		- fix get<0>() offset
		- make setParameter() && connect work.
		- add integer template parameter to connect
	*/

	jassert(numChannels != -1);


	
	for (auto cf : callbacks)
	{
		addFunction([cf](StructType* st)
		{
			return cf;
		});
	}


	TemplateClassBuilder::flush();
}

bool ContainerNodeBuilder::isScriptnodeCallback(const Identifier& id) const
{
	for (auto f : callbacks)
	{
		if (f.id.id == id)
			return true;
	}

	return false;
}

snex::jit::FunctionData ContainerNodeBuilder::Helpers::constructorFunction(StructType* st)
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

juce::Result ContainerNodeBuilder::Helpers::defaultForwardInliner(InlineData* b)
{
	auto d = b->toSyntaxTreeData();
	auto st = TemplateClassBuilder::Helpers::getStructTypeFromInlineData(b);
	auto id = getFunctionIdFromInlineData(b);

	constexpr int ParameterOffset = 1;

	d->target = TemplateClassBuilder::VariadicHelpers::callEachMember(d, st, id, ParameterOffset);
	return Result::ok();
}

juce::Identifier ContainerNodeBuilder::Helpers::getFunctionIdFromInlineData(InlineData* b)
{
	auto d = b->toSyntaxTreeData();
	return Operations::as<Operations::FunctionCall>(d->expression)->function.id.id;
}


}

namespace Types {
Result ContainerLibraryBuilder::registerTypes()
{
	ContainerNodeBuilder chain(c, "chain", numChannels);
	chain.setDescription("Processes all nodes serially");

	SET_SNEX_DOCS(&chain, container::chain);
	chain.flush();

	// Offline controls participate in preparation and reset but never process the audio stream.
	ContainerNodeBuilder offline(c, "offline", numChannels);
	offline.setDescription("Holds parameter-driven controls outside the audio path");
	for (auto id : { ScriptnodeCallbacks::ProcessFunction, ScriptnodeCallbacks::ProcessFrameFunction,
	                 ScriptnodeCallbacks::HandleEventFunction })
		offline.deactivateCallback(ScriptnodeCallbacks::getPrototype(&c, id, numChannels).id.id);
	offline.flush();

	ContainerNodeBuilder split(c, "split", numChannels);
	split.setDescription("Copies the signal, processes all nodes parallel and sums up the processed signal at the end");
	SET_SNEX_DOCS(&split, container::split);
	split.flush();

	return Result::ok();
}

}

}