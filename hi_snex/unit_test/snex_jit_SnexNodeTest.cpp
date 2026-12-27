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
using namespace hise;
using namespace juce;
using namespace scriptnode;

void SnexNodeTests::testParameterCreation()
{
	if (!shouldRunTest("create-data-parameters"))
		return;

	ScriptnodeCodeBuilder nb(*this, "simple");

	nb.addInitCode("float gain = 0.0f");
	nb.addInitCode("float reverb = 0.0f");
	nb.addInitCode("float getReverb() { return reverb; }");
	nb.addParameter("Gain", "gain = (float)$p0;");
	nb.addParameter("Reverb Mix", "reverb = (float)$p0");
	nb.setBody(CallbackId::reset, "Console.print(reverb)");

	auto node = nb.compile(*this);

	node->prepare(PrepareSpecs());

	ParameterDataList data;
	node->createParameters(data);

	expectEquals(data.size(), 2, "two callbacks");
	expectEquals(data[0].info.getId(), String("Gain"), "first parameter is gain");

	auto* unresolved = reinterpret_cast<void*>(&ParameterCall::unresolved);

	expect(data[0].callback.getFunction() != unresolved, "first callback resolved");
	expect(data[1].callback.getFunction() != unresolved, "second callback resolved");

	data[1].callback.call(2.12);
	auto rv = (double)node->obj->call("getReverb", var::NativeFunctionArgs(var(), nullptr, 0));
	expectWithinAbsoluteError<double>(rv, 2.12, 0.001, "reverb setter works");
}

/** Setup: Export a two-parameter node and discard its source-side parameter definitions.
 *  Scenario: Load the bytes, use the second setter, then replace the owned wrapper.
 *  Expected: Embedded definitions bind in order and replacement releases the wrapper.
 */
void SnexNodeTests::testSnobParameters()
{
#if HISE_INCLUDE_SNOB
	if (!shouldRunTest("snob-embedded-parameters"))
		return;

	ScriptnodeCodeBuilder nb(*this, "embedded_parameters");
	nb.addInitCode("double level = 0.0;");
	nb.addInitCode("double getLevel() { return level; }");
	nb.addParameter("Gain", "level = $p0;");
	nb.addParameter("Mix", "level = 2.0 * $p0;");
	auto cd = nb.makeCreateData();
	cppgen::SnexCppConverter exporter(cd, nb.makeCodeProvider());
	auto [result, bytes] = exporter.createSnob();
	expect(result.wasOk(), result.toMessageWithLocation());
	if (!result.wasOk())
		return;

	cd.parameters.clear();
	SnexCallableObjectBase::Ptr obj = new snex::snob::CallableObject(cd, bytes);
	obj->finaliseRuntimeCallables();
	auto loaded = obj->getLastCompileResult();
	expect(loaded.wasOk(), loaded.getErrorMessage());
	if (loaded.failed())
		return;

	auto wrapper = std::make_unique<SnexCallableObjectNode>();
	wrapper->setObject(obj);
	OpaqueNode node;
	node.create(std::move(wrapper));
	expectEquals(node.numParameters, 2);
	if (node.numParameters != 2)
		return;

	ParameterDataList data;
	node.createParameters(data);
	expectEquals(data[0].info.getId(), String("Gain"));
	expectEquals(data[1].info.getId(), String("Mix"));
	data[1].callback.call(0.25);
	auto value = (double)obj->call("getLevel", var::NativeFunctionArgs(var(), nullptr, 0));
	expectWithinAbsoluteError(value, 0.5, 0.001);
	expectEquals(obj->getUsedCounter(), 1);
	node.create<math::clear<1>>();
	expect(!node.ownsSnexNode());
	expectEquals(obj->getUsedCounter(), 0);
#endif
}

void SnexNodeTests::testOpaqueNode()
{
	if (!shouldRunTest("opaque-node-wrapper"))
		return;

	ScriptnodeCodeBuilder nb(*this, "opaque");

	nb.addParameter("Value", "Console.log($p0)");

	for (int i = 1; i < (int)CallbackId::numCallbacks; i++)
	{
		if (i == (int)CallbackId::handleModulation)
			nb.setBody((CallbackId)i, "$p0 = 900.0; Console.log(" + String(i) + "); return 1;");
		else
			nb.setBody((CallbackId)i, "Console.log(" + String(i) + ")");
	}

	scriptnode::OpaqueNode on;
	on.create(nb.compile(*this));

	on.prepare(PrepareSpecs());
	span<float, 2> sd;
	on.processFrame(sd);
	HiseEvent e;
	on.handleHiseEvent(e);
	double v;
	auto ok = on.handleModulation(v);
	expect(ok, "handleMod called");
	expectEquals(v, 900.0, "handleMod works");
	ExternalData ed;
	on.setExternalData(ed, 0);
	on.connectToRuntimeTarget(true, hise::runtime_target::connection());
	ParameterDataList data;
	on.createParameters(data);
	data[0].callback.call(9000.0);

	nb.expectLogged(String((int)CallbackId::prepare));
	nb.expectLogged(String((int)CallbackId::reset));
	nb.expectLogged(String((int)CallbackId::processFrame2));
	nb.expectLogged(String((int)CallbackId::handleHiseEvent));
	nb.expectLogged(String((int)CallbackId::setExternalData));
	nb.expectLogged(String((int)CallbackId::connectToRuntimeTarget));
	nb.expectLogged(String((int)CallbackId::handleModulation));
	nb.expectLogged("9000.0");

	OpaqueNode on2;
	on2.create<math::clear<1>>();
	on2.prepare({});
	sd = { 1.0f, 1.0f };
	on2.processFrame(sd);
	expectWithinAbsoluteError(sd[0], 0.0f, 0.001f, "normal mode still works");
}

void SnexNodeTests::testConstExprProperties()
{
	if (!shouldRunTest("static-constexpr-properties"))
		return;

	ScriptnodeCodeBuilder nb(*this, "opaque_properties");
	nb.polyHandler.setEnabled(true);

	StaticNodeProperties defaultValues;

#define ADD_INIT(x) nb.addInitCode("static constexpr bool " + String(#x) + "() { return " + (defaultValues.x ? "false" : "true") + "; };");
	ADD_INIT(isModNode);
	ADD_INIT(isPolyphonic);
	ADD_INIT(hasTail);
	ADD_INIT(isSuspendedOnSilence);
	ADD_INIT(isProcessingHiseEvent);
	ADD_INIT(isNormalisedModulation);
#undef ADD_INIT

	nb.addInitCode("static constexpr int getFixChannelAmount() { return 13; };");
	nb.addInitCode("static constexpr int NumTables = 1;");
	nb.addInitCode("static constexpr int NumSliderPacks = 2;");
	nb.addInitCode("static constexpr int NumAudioFiles = 3;");
	nb.addInitCode("static constexpr int NumFilters = 4;");
	nb.addInitCode("static constexpr int NumDisplayBuffers = 5;");

	OpaqueNode on;
	on.create(nb.compile(*this));

#define EXPECT_INIT(x) expect(on.properties.x != defaultValues.x, #x);
	EXPECT_INIT(isModNode);
	EXPECT_INIT(isPolyphonic);
	EXPECT_INIT(hasTail);
	EXPECT_INIT(isSuspendedOnSilence);
	EXPECT_INIT(isProcessingHiseEvent);
	EXPECT_INIT(isNormalisedModulation);
#undef EXPECT_INIT

	expectEquals(on.properties.getFixChannelAmount, 13, "getFixChannelAmount");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::Table], 1, "NumTables");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::SliderPack], 2, "NumSliderPacks");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::AudioFile], 3, "NumAudioFiles");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::FilterCoefficients], 4, "NumFilters");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::DisplayBuffer], 5, "NumDisplayBuffers");

}

void SnexNodeTests::testOpaqueNodeWrapped()
{
	if (!shouldRunTest("static-constexpr-properties-wrapped"))
		return;

	ScriptnodeCodeBuilder nb(*this, "opaque_wrapped");
	nb.setWrapNodeTemplate(true);
	nb.polyHandler.setEnabled(true);

	StaticNodeProperties defaultValues;

#define ADD_INIT(x) nb.addInitCode("static constexpr bool " + String(#x) + "() { return " + (defaultValues.x ? "false" : "true") + "; };");
	ADD_INIT(isModNode);
	ADD_INIT(isPolyphonic);
	ADD_INIT(hasTail);
	ADD_INIT(isSuspendedOnSilence);
	ADD_INIT(isProcessingHiseEvent);
	ADD_INIT(isNormalisedModulation);
#undef ADD_INIT

	nb.addInitCode("static constexpr int getFixChannelAmount() { return 13; };");
	nb.addInitCode("static constexpr int NumTables = 1;");
	nb.addInitCode("static constexpr int NumSliderPacks = 2;");
	nb.addInitCode("static constexpr int NumAudioFiles = 3;");
	nb.addInitCode("static constexpr int NumFilters = 4;");
	nb.addInitCode("static constexpr int NumDisplayBuffers = 5;");

	OpaqueNode on;
	on.create(nb.compile(*this));

#define EXPECT_INIT(x) expect(on.properties.x != defaultValues.x, #x);
	EXPECT_INIT(isModNode);
	EXPECT_INIT(isPolyphonic);
	EXPECT_INIT(hasTail);
	EXPECT_INIT(isSuspendedOnSilence);
	EXPECT_INIT(isProcessingHiseEvent);
	EXPECT_INIT(isNormalisedModulation);
#undef EXPECT_INIT

	expectEquals(on.properties.getFixChannelAmount, 13, "getFixChannelAmount");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::Table], 1, "NumTables");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::SliderPack], 2, "NumSliderPacks");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::AudioFile], 3, "NumAudioFiles");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::FilterCoefficients], 4, "NumFilters");
	expectEquals(on.properties.externalDataSlots[(int)ExternalData::DataType::DisplayBuffer], 5, "NumDisplayBuffers");

#if HISE_INCLUDE_SNOB
	cppgen::SnexCppConverter exporter(nb.makeCreateData(), nb.makeCodeProvider());
	auto [ok, data] = exporter.createSnob();

	snex::snob::Runtime instance;

	auto loaded = instance.load(data, 2);

	if (auto m = instance.getMetadata())
	{
		expectEquals(m->nodeProperties.getFixChannelAmount, 13, "getFixChannelAmount");
		expectEquals(m->nodeProperties.externalDataSlots[(int)ExternalData::DataType::Table], 1, "NumTables");
		expectEquals(m->nodeProperties.externalDataSlots[(int)ExternalData::DataType::SliderPack], 2, "NumSliderPacks");
		expectEquals(m->nodeProperties.externalDataSlots[(int)ExternalData::DataType::AudioFile], 3, "NumAudioFiles");
		expectEquals(m->nodeProperties.externalDataSlots[(int)ExternalData::DataType::FilterCoefficients], 4, "NumFilters");
		expectEquals(m->nodeProperties.externalDataSlots[(int)ExternalData::DataType::DisplayBuffer], 5, "NumDisplayBuffers");
	}
	else
	{
		expect(false, "couldn't parse metadata");
	}

	SnexCallableObjectBase::Ptr snobj = new snex::snob::CallableObject(nb.makeCreateData(), data);

	snobj->finaliseRuntimeCallables();

	auto snode = std::make_unique<SnexCallableObjectNode>();
	snode->setObject(snobj);
	scriptnode::OpaqueNode son;
	son.create(std::move(snode));
	expect(snode == nullptr && son.ownsSnexNode());

#define EXPECT_INIT(x) expect(son.properties.x != defaultValues.x, #x);
	EXPECT_INIT(isModNode);
	EXPECT_INIT(isPolyphonic);
	EXPECT_INIT(hasTail);
	EXPECT_INIT(isSuspendedOnSilence);
	EXPECT_INIT(isProcessingHiseEvent);
	EXPECT_INIT(isNormalisedModulation);
#undef EXPECT_INIT

	expectEquals(son.properties.getFixChannelAmount, 13, "getFixChannelAmount");
	expectEquals(son.properties.externalDataSlots[(int)ExternalData::DataType::Table], 1, "NumTables");
	expectEquals(son.properties.externalDataSlots[(int)ExternalData::DataType::SliderPack], 2, "NumSliderPacks");
	expectEquals(son.properties.externalDataSlots[(int)ExternalData::DataType::AudioFile], 3, "NumAudioFiles");
	expectEquals(son.properties.externalDataSlots[(int)ExternalData::DataType::FilterCoefficients], 4, "NumFilters");
	expectEquals(son.properties.externalDataSlots[(int)ExternalData::DataType::DisplayBuffer], 5, "NumDisplayBuffers");
#endif
}

void snex::SnexNodeTests::testStaticChannelProperties()
{
	if (!shouldRunTest("testing-static-channel-properties"))
		return;

	auto testConfig = [this](const String& subTest, const String& errorMessage, const std::vector<CallbackId>& disabledIds, int fixAmount, CM expectedMask, const std::vector<bool>& channelTests)
	{
		ScriptnodeCodeBuilder nb(*this, "opaque_channeltest");

		nb.addInitCode("static constexpr int getFixChannelAmount() { return " + String(fixAmount) + ";}");

		for (auto& d : disabledIds)
			nb.setDisableBody(d);

		auto node = nb.compile(*this, errorMessage);
		OpaqueNode on;
		auto cm = node->getChannelConfigMask();
		on.create(std::move(node));
		on.prepare(PrepareSpecs());

		if (fixAmount == -1)
			expectEquals(cm, expectedMask, subTest + " mask matches");

		int index = 1;
		for (auto shouldMatch : channelTests)
		{
			expect(on.isSupportingChannelCount(index) == shouldMatch, subTest + " numChannel match with " + String(index));
			index++;
		}
	};

	auto justDynamic = { CallbackId::process1, CallbackId::process2, CallbackId::processFrame1, CallbackId::processFrame2 };
	auto noDynamic = { CallbackId::processDyn, CallbackId::processFrameDyn };
	auto justStereo = { CallbackId::process1, CallbackId::processDyn, CallbackId::processFrame1, CallbackId::processFrameDyn };
	auto justMono = { CallbackId::process2, CallbackId::processDyn, CallbackId::processFrame2, CallbackId::processFrameDyn };
	auto noCallbacks = { CallbackId::process1, CallbackId::process2, CallbackId::processDyn, CallbackId::processFrame1, CallbackId::processFrame2, CallbackId::processFrameDyn };
	auto all = std::vector<CallbackId>();

	testConfig("just dynamic with -1 fix channels", 
		{}, justDynamic, -1, CM::DynamicMask,
		{ true, true, true, true, true, true });

	testConfig("no dynamic with -1 fix channels", 
		{}, noDynamic, -1, CM::MonoStereoMask,
		{ true, true, false, false, false, false });

	testConfig("just stereo with -1 fix channels", 
		{}, justStereo, -1, CM::StereoMask,
		{ false, true, false, false, false });

	testConfig("just mono with -1 fix channels", 
		{}, justMono, -1, CM::MonoMask,
		{ true, false, false, false, false, false });

	testConfig("just stereo with 2 fix channels", 
		{}, justStereo, 2, CM::StereoMask,
		{ false, true, false, false, false, false });

	testConfig("just mono with 1 fix channels", 
		{}, justMono, 1, CM::MonoMask,
		{ true, false, false, false, false, false });

	testConfig("just mono with 2 fix channels", 
		"process callbacks doesn't match getFixChannelAmount() value", 
		justMono, 2, CM::UndefinedMask,
		{ false, false, false, false, false, false });

	testConfig("all with 2 fix channels", 
		{}, all, 2, CM::StereoMask,
		{ false, true, false, false, false, false });

	testConfig("all with 1 fix channels", 
		{}, all, 1, CM::MonoMask,
		{ true, false, false, false, false, false, false });

	testConfig("all with 6 fix channels", 
		{}, justDynamic, 6, CM::DynamicMask,
		{ false, false, false, false, false, true, false });

	testConfig("all with 0 fix channels", 
		"getFixChannelAmount must not be zero", 
		justDynamic, 0, CM::UndefinedMask,
		{ false, false, false, false, false, false, false });

	testConfig("no callbacks with -1 fix channels", 
		"no process / processFrame callback channel config found", 
		noCallbacks, -1, CM::UndefinedMask,
		{ false, false, false, false, false, false, false });

	testConfig("no callbacks with 1 fix channels", 
		"no process / processFrame callback channel config found", 
		noCallbacks, 1, CM::UndefinedMask,
		{ false, false, false, false, false, false, false });

	testConfig("no callbacks with 2 fix channels", 
		"no process / processFrame callback channel config found", 
		noCallbacks, 2, CM::UndefinedMask,
		{ false, false, false, false, false, false, false });
}

}