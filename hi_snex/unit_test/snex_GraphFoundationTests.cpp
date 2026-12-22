namespace snex::jit
{
#define TEST_CURSOR_KEYWORDS(X) X(graph, "graph")
#define TEST_CURSOR_OPERATORS(X) X(longArrow, "->>")
struct CursorTestTokens : public hise::BaseToken
{
	HISE_TOKEN_VOCABULARY(TEST_CURSOR_KEYWORDS, TEST_CURSOR_OPERATORS)
};
#undef TEST_CURSOR_OPERATORS
#undef TEST_CURSOR_KEYWORDS

struct GraphFoundationTests : public FilterableUnitTest
{
	GraphFoundationTests() : FilterableUnitTest("graph_foundation", "snex_integration") {}

	void runTest() override
	{
		if (shouldRunTest("Shared token vocabulary"))
		{
			/** Setup: A second vocabulary extends a common operator.
			 *  Scenario: Copy and seek a cursor across similar prefixes, a comment and literals.
			 *  Expected: Canonical tokens, longest match and lazy character locations.
			 */
			using T = CursorTestTokens;
			hise::TokenIterator<T> p("graph graphical /* skip */ : :: - -> ->> 42 1.5");
			hise::UriLocation origin;
			origin.uri = "cursor.snex";
			origin.processorId = "test";
			auto pos = p.location.createUriLocation(origin);
			expect(pos.charIndex == 0 && pos.line == -1 && pos.col == -1 && pos.sameUriAndProcessorId(origin));
			expect(p.matchIf(T::graph));
			auto lookahead = p;
			expect(lookahead.parseIdentifier().toString() == "graphical");
			p.seek(lookahead);
			expect(p.matchIf(T::colon) && p.matchIf(JitTokens::double_colon));
			expect(p.matchIf(T::minus) && p.matchIf(JitTokens::pointer_) && p.matchIf(T::longArrow));
			expect((int)p.currentValue == 42 && p.matchIf(T::literal));
			expect((double)p.currentValue == 1.5 && p.matchIf(T::literal) && p.isEOF());
			try
			{
				hise::TokenIterator<T> invalid("@");
				expect(false);
			}
			catch (const hise::TokenLocation::Error& e) { expect(e.charIndex == 0); }
		}

		if (shouldRunTest("Nested cursor boundaries"))
		{
			/** Setup: Nested arguments with quoted punctuation, adjacent closers and angle brackets.
			 *  Scenario: Extract arguments and delimited text, then resume at an operator.
			 *  Expected: Only outer separators count. Angles are contextual and closers consumed once.
			 */
			using T = CursorTestTokens;
			using Cursor = hise::TokenIterator<T>;
			Cursor args("f(a, \"),\"), [x,y], {a,b}, x < y, z)");
			expect(args.skipToParameterBoundary() == "f(a, \"),\")");
			expect(args.skipToParameterBoundary() == "[x,y]");
			expect(args.skipToParameterBoundary() == "{a,b}");
			expect(args.skipToParameterBoundary() == "x < y");
			expect(args.skipToParameterBoundary() == "z" && args.matchesWithoutSkip(T::closeParen));

			Cursor types("A<B<C,D>,E>, rest");
			expect(types.skipToParameterBoundary(Cursor::AnglePolicy::Templates) == "A<B<C,D>,E>");
			expect(types.parseIdentifier().toString() == "rest");
			Cursor nested("(((x))) -> y");
			nested.match(T::openParen);
			expect(nested.skipToCloseChar(T::openParen, T::closeParen) == "((x))");
			expect(nested.matchIf(T::arrow));
			Cursor term("bad(a -> b) + c");
			term.skipToBoundary({ T::arrow, T::plus });
			expect(term.matchesWithoutSkip(T::plus));
		}

		if (shouldRunTest("Statement recovery and offsets"))
		{
			/** Setup: A bad token, nested delimiters, a scope boundary and a trailing broken comment.
			 *  Scenario: Recover repeatedly using the same cursor and measure source offsets.
			 *  Expected: No stalls or stale tokens, scope ownership respected, valid statements retained.
			 */
			using T = CursorTestTokens;
			using Cursor = hise::TokenIterator<T>;
			String source = "bad @ @ f({x;y;}); } graph valid; broken /*";
			Cursor p(source);
			try { p.skip(); expect(false); }
			catch (const hise::TokenLocation::Error& e) { expect(e.charIndex == 4); }
			int end = -1;
			p.skipToStatementBoundary(&end);
			expect(end == source.indexOf("; }"));
			p.skipToStatementBoundary(nullptr, Cursor::BracePolicy::Keep);
			expect(p.matchesWithoutSkip(T::closeBrace));
			p.skipToStatementBoundary();
			expect(p.getOffset() == source.indexOf("graph") && p.matchIf(T::graph));
			p.skipToStatementBoundary();
			expect(p.getOffset() == source.indexOf("broken"));
			p.skipToStatementBoundary();
			expect(p.isEOF() && p.getOffset() == source.length());

			Cursor unicode(String::fromUTF8("x /*\xc3\xa9*/ y"));
			expect(unicode.getOffset() == 0);
			unicode.skip();
			expect(unicode.getOffset() == 8 && unicode.getOffset() == 8);
			ParserHelpers::TokenIterator snexCursor("bad @ @; int x;");
			snexCursor.skipToStatementBoundary<ParserHelpers::Error>();
			expect(snexCursor.matchesWithoutSkip(JitTokens::int_));
		}

#if HISE_INCLUDE_SNEX_PREPROCESSOR
		if (shouldRunTest("Resolved graph blocks"))
		{
			/** Setup: Two active blocks and one inactive block with invalid DSL.
			 *  Scenario: Substitute a shorter macro and collect both bodies without parsing them.
			 *  Expected: Only active blocks are collected and original positions are retained.
			 */
			const String source = "#include <math>\n#if 0\n#graph\ninvalid\n#endgraph\n#endif\n"
				"#graph\n#define FACTOR 4\n#if 0\nwrong\n#elif 1\nfirst FACTOR after\n#endif\n#endgraph\n"
				"#graph <Other>\nsecond\n#endgraph\n";
			Preprocessor pp(source);
			pp.setCurrentFileName("test.snex");
			pp.preserveDirectives = true;
			pp.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
			const auto out = pp.process();
			expect(pp.authoringSource.contains("#include <math>") && !out.contains("#graph") && !out.contains("#include"));
			expect(pp.blocksFound.size() == 2);
			if (pp.blocksFound.size() == 2)
			{
				const auto& first = pp.blocksFound.front();
				expect(first.name.isEmpty() && first.source.trim() == "first 4 after");
				expect(first.originalIndices[first.source.indexOf("after")] == source.indexOf("after"));
				expect(pp.blocksFound.back().name == "Other");
			}
		}
#endif

		if (shouldRunTest("Parameter blocks"))
		{
			/** Setup: A file-scoped interface before its wrapped node.
			 *  Scenario: Extract the block and resolve its diagnostic declaration and namespace constants.
			 *  Expected: Stable indices, snapped midpoint, correct converter and no XML input.
			 */
			const String code = "#parameters\nconst range Db { -100 .. -6 .. 0 $db };\n"
				"export { Level[Db]; AttackTime[0 .. 10 $ms, ID:\"Attack Time\", DefaultValue:2]; };\n"
				"#endparameters\ntemplate <int NV> struct Filter { SNEX_NODE(Filter);\n"
				"template <int P> void setParameter(double v) {} };";
			Preprocessor pp(code);
			UriLocation base;
			base.uri = "Filter.snex";
			String processed;
			auto report = Diagnostics::prepare({ code, base }, pp, processed);
			expect(!processed.contains("enum Parameters") && !processed.contains("struct Parameters"));
			for (const auto& issue : report->blockIssues) expect(issue.errorType != UriError::Error, issue.errorMessage);
			expect(report->blockIssues.size() == 1);
			expect(report->parameterEnums["Filter"].joinIntoString(",") == "Level,AttackTime");
			const auto& params = report->interfaces["Filter"].parameters;
			expect(params.size() == 2 && params[0].unit == scriptnode::metadata::Unit::Db
			       && std::abs(params[0].info.defaultValue + 6.0f) < 0.001f
			       && params[1].info.getId() == "Attack Time");
			auto note = hise::ValueToTextConverter::createForMode("NormalizedMidiNote");
			expect(note.getTextForValue(60.0 / 127.0) == "C3" && note.getValueForText("C3") == 60.0 / 127.0);
		}

		if (shouldRunTest("Graph discovery order"))
		{
			/** Setup: The graph precedes a wrapped node and an inactive invalid declaration.
			 *  Scenario: Inspect two instances, an unused import and a conditional parameter row.
			 *  Expected: One instantiated descriptor, exact static metadata and no synthetic source.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "Example.snex";
			source.code = "#graph\nimport Filter; import Idle; export Filter -> Filter;\n#endgraph\n"
				"#if 0\nSNEX_NODE(Filter);\n#parameters <Bad>\ninvalid\n#endparameters\n#endif\n"
				"template <int NV> struct Idle { SNEX_NODE(Idle); };\n"
				"template <int NV> struct Filter { SNEX_NODE(Filter); static constexpr int NumTables = 2;\n"
				"static constexpr bool isModNode() { return true; }\n"
				"template <int P> void setParameter(double v) {} };\n"
				"#parameters <Filter>\n#define MAXIMUM 4\nexport { Gain[0 .. MAXIMUM $gain, DefaultValue:1]; };\n"
				"#endparameters\n";
			auto report = Diagnostics::createReport(source);
			for (const auto& issue : report->blockIssues) expect(issue.errorType != UriError::Error, issue.errorMessage);
			expect(report->blockIssues.size() == 1 && report->blockIssues[0].errorMessage == "unused import Idle");
			auto& node = report->embeddedNodes["Filter"];
			expect(node.externalSlots["Tables"] == 2 && node.modulationOutput);
			expect(node.parameters.size() == 1 && node.parameters[0].info.max == 4);
			expect(!report->graphs.empty() && report->graphs.back().graphId == "Example" &&
			       report->graphs.back().instantiated.joinIntoString(",") == "Filter");
		}

		if (shouldRunTest("Cable findings"))
		{
			/** Setup: A catalogue with an additional MIDI-only, non-compilable node.
			 *  Scenario: Analyse incompatible contexts and typed fan-out without emitting a network.
			 *  Expected: Structured proposals survive grouping and never turn into hard errors.
			 */
			namespace d = scriptnode::metadata;
			using Graph = scriptnode::dsl::Compiler;
			using F = Graph::Finding;
			d::Catalogue catalogue;
			expect(d::Catalogue::createBuiltin(catalogue).wasOk());
			d::Node midi;
			midi.factoryPath = "test.midi";
			midi.needsMidiParent = true;
			midi.compilation = d::Node::Support::No;
			expect(catalogue.add(midi).wasOk());
			auto analyse = [&](String text)
			{
				Graph::Input input;
				input.graphId = "N";
				input.source = text;
				auto output = Graph::analyse(input, catalogue);
				expect(output.errors.isEmpty(), output.errors.isEmpty() ? String() : output.errors[0].errorMessage);
				return output;
			};
			auto model = analyse("export { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime; }; };");
			expect(model.model.cables.size() == 1 && model.model.cables[0].input == d::Unit::Hz
			       && model.model.cables[0].expected == d::Unit::Ms && model.model.cables[0].warning.isNotEmpty());
			Graph::Input editing;
			editing.graphId = "N";
			editing.source = "export { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime;"
			                 " Broken => { $hz -> } => @d.FadeTime; }; };";
			auto partial = Graph::analyse(editing, catalogue);
			expect(!partial.errors.isEmpty() && partial.model.cables.size() == 1);
			auto* symbol = partial.model.symbolAt(editing.source.indexOf("@d.DelayTime") + 1);
			expect(symbol && symbol->declaration.getStart() == editing.source.indexOf("@d]") + 1);
			auto context = analyse("export { AllowCompilation:true; AllowPolyphonic:false; Graph:test.midi; };");
			expect(context.findings.size() == 2 && context.findings[0].action == F::WrapMidiChain
			       && context.findings[1].code == F::CompilationForbidden);
			expect(analyse("export { Graph:test.midi; };").warnings.isEmpty());
			auto live = analyse("export { Graph:math.expr[Code:\"input * 2\"]; };");
			expect(live.findings.size() == 1 && live.findings[0].code == F::CompilationRequired);
			auto groups = analyse("using Bad { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime; }; };"
			                      "export { Graph:Bad[@a] -> Bad[@b]; };");
			expect(groups.findings.size() == 2 && groups.findings[0].argument == "Freq2Ms"
			       && groups.warnings.size() == 2 && groups.warnings[0].callstack.size() == 1);
			auto nested = analyse("template Ratio<T> = control.pma => T.FreqRatio; template Outer<X> = Ratio<X>;"
			                      "export { Graph:Outer<@player> -> core.file_player[@player]; };");
			expect(nested.errors.isEmpty());
			Graph::Input bad;
			bad.graphId = "N";
			bad.source = "template Ratio<T> = control.pma => T.FreqRatio; template Outer<X> = Ratio<X>;"
			             "export { Graph:Outer<@d> -> core.fix_delay[@d]; };";
			auto issue = Graph::analyse(bad, catalogue).errors;
			expect(issue.size() == 1 && issue[0].charIndex == bad.source.indexOf("@d")
			       && issue[0].callstack.size() == 2 && issue[0].callstack.back().first == "Ratio");
			auto pma = analyse("export { Graph:control.pma_unscaled[@p] => @d.DelayTime -> core.fix_delay[@d];"
			                   "Parameters:{ Offset[$hz] => @p.Add; Value => @p; }; };");
			expect(pma.findings.size() == 1 && pma.findings.front().target == "d");
			auto match = analyse("export { Graph:core.fix_delay[@d] -> math.add[@a, Unit:hz];"
			                     "Parameters:{ Fade <=> @d.FadeTime; }; };");
			expect(match.findings.empty());
		}

		if (shouldRunTest("Structural catalogue pilot"))
		{
			/** Setup: Builtins plus a fixture with mixed template and setter configuration.
			 *  Scenario: Reload JSON, resolve aliases, inspect a modulation target and reject bad records.
			 *  Expected: No shared instance state, order and indices survive, invalid loads are atomic.
			 */
			namespace d = scriptnode::metadata;
			d::Catalogue catalogue;
			auto created = d::Catalogue::createBuiltin(catalogue);
			expect(created.wasOk(), created.getErrorMessage());
			if (created.failed()) return;
			d::Node colour;
			colour.factoryPath = "test.colour";
			colour.kind = d::Node::Wrapper;
			using A = d::ConfigurationArgument;
			using L = d::ConfigurationLayer;
			auto& c = colour.configuration;
			c.arguments = { { "amount", A::Number, {}, true }, { "mode", A::Enum, { "Soft" } }, { "quality" } };
			c.cpp.type = "test::colour";
			c.cpp.childIndex = 1;
			c.cpp.arguments = { { "quality", L::TemplateParameter, 0 }, { "mode", L::BeforePrepare, -1, "setMode" },
				{ "amount", L::BeforePrepare, -1, "setAmount" } };
			c.cpp.arguments[1].translations.set("Soft", "Mode::Soft");
			expect(catalogue.add(colour).wasOk());
			expect(catalogue.add(colour).failed());
			colour.factoryPath = "test.invalid";
			c.cpp.childIndex = 0;
			expect(catalogue.add(colour).failed());
			auto text = JSON::toString(catalogue.toJSON());
			d::Catalogue loaded;
			auto result = loaded.load(JSON::parse(text));
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			expect(JSON::toString(loaded.toJSON()) == text);
			auto record = loaded.find("test.colour");
			if (record == nullptr) { expect(false); return; }
			const auto& target = record->configuration.cpp;
			expect(target.childIndex == 1 && target.arguments[1].translations["Soft"].toString() == "Mode::Soft");
			expect(target.arguments[2].setter == "setAmount" && target.arguments[2].layer == L::BeforePrepare);
			NamedValueSet named, positional;
			expect(record->configuration.resolve(JSON::parse(R"({"quality":2,"mode":"Soft","amount":0.25})"), named).wasOk());
			expect(record->configuration.resolve(JSON::parse("[0.25,\"Soft\",2]"), positional).wasOk());
			expect(named == positional && named.size() == 3);
			d::BoundConfiguration bound;
			expect(target.bind(named, "core::gain<NV>", bound).wasOk());
			expect(bound.templateArguments.size() == 2 && (int)bound.templateArguments[0] == 2
				&& bound.templateArguments[1].toString() == "core::gain<NV>");
			expect(bound.setters.size() == 2 && bound.setters[0].method == "setMode"
				&& bound.setters[0].value.toString() == "Mode::Soft" && bound.setters[1].method == "setAmount");
			expect(record->configuration.snex.bind(named, "core::gain<NV>", bound).failed());
			expect(record->configuration.resolve(JSON::parse("[0.25,\"Bad\",2]"), positional).failed());
			auto xfader = loaded.find("control.xfader");
			expect(xfader && xfader->findParameter("Value") && xfader->propertyValues("Mode").contains("RMS"));
			if (xfader)
			{
				expect(xfader->hasSwitchOutputs() && xfader->outputCountProperty == "NumParameters");
				expect(xfader->controlNode == d::Node::Support::Yes && xfader->polyphonic == d::Node::Support::No);
				auto mode = xfader->findProperty("Mode");
				expect(mode && mode->defaultValue.toString() == "Linear");
				if (mode)
				{
					StringArray expected{ "switcher", "linear", "overlap", "squared", "rms", "cosine",
					                      "cosine_half", "harmonics", "threshold" };
					expect(mode->choices.size() == expected.size());
					for (int i = 0; i < expected.size(); ++i)
					{
						auto type = "faders::" + expected[i];
						expect(mode->cppTypeFor(mode->choices[i]) == type);
						expect(mode->nameForCppType(type) == mode->choices[i]);
					}
					var choice = "CosineHalf";
					expect(mode->resolve(choice).wasOk() && choice.toString() == "Cosine Half");
					choice = "NotAMode";
					expect(mode->resolve(choice).failed());
				}
				auto count = xfader->findProperty(xfader->outputCountProperty);
				expect(count && count->minimum == 2 && count->maximum == 8 && (int)count->defaultValue == 2);
				auto invalid = *xfader;
				invalid.outputCountProperty = "Mode";
				expect(d::Catalogue().add(invalid).failed());
				invalid = *xfader;
				invalid.properties.back().cppTypes.set(0, "faders::linear");
				expect(d::Catalogue().add(invalid).failed());
				expect(d::Choices::index({ "A B", "AB " }, "AB") == -1);
				expect(d::Choices::index({ "A B", "AB" }, "AB") == 1);
				expect(xfader->documentation.summary.isNotEmpty() == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(scriptnode::docs::markdown(*xfader).isNotEmpty() == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
			}
			auto envelope = loaded.find("envelope.ahdsr");
			expect(envelope && envelope->findParameter("Gate") && envelope->outputNames.size() == 2
				&& envelope->outputNames[0] == "CV" && envelope->outputNames[1] == "Gate");
			if (envelope && xfader)
			{
				using Support = d::Node::Support;
				expect(envelope->controlNode == Support::Yes && envelope->polyphonic == Support::Yes);
				expect(envelope->processesAudio == Support::Yes && envelope->processesEvents == Support::Yes);
				expect(envelope->outsideSignalPath == Support::No && !envelope->canAutoPlace());
				for (auto id : { d::Callback::Prepare, d::Callback::Reset, d::Callback::Process,
				                 d::Callback::ProcessFrame, d::Callback::HandleHiseEvent })
					expect(envelope->hasCallback(id));
				expect(xfader->canAutoPlace());
				auto unknown = *xfader;
				unknown.processesEvents = Support::Unknown;
				expect(!unknown.canAutoPlace());
				auto invalid = *envelope;
				invalid.callbacks.clear();
				expect(d::Catalogue().add(invalid).failed());
				invalid = *envelope;
				invalid.documentation.members.push_back({ d::Documentation::OutputHelp, "Attack", "Bad output" });
				expect(d::Catalogue().add(invalid).failed());
				auto other = *envelope;
				other.factoryPath = "test.ahdsr";
				other.documentation = {};
				other.outputNames = StringArray{ "Left", "Right" };
				d::Catalogue isolated;
				expect(isolated.add(*envelope).wasOk() && isolated.add(other).wasOk());
				expect(isolated.find("envelope.ahdsr")->outputNames[1] == "Gate");
				expect(isolated.find("test.ahdsr")->outputNames[1] == "Right");
			}
			auto crossover = loaded.find("jdsp.jlinkwitzriley");
			expect(crossover && crossover->findParameter("Frequency") && crossover->findParameter("Type"));
			auto peak = loaded.find("core.peak");
			auto mul = loaded.find("math.mul");
			expect(peak && peak->modulationOutput && peak->needsModulationWrapper);
			expect(mul && mul->findParameter("Value") && mul->findParameter("Value")->info.index == 0);
			expect(mul && mul->configuration.resolve(JSON::parse("[]"), positional).wasOk());
			auto wrapper = loaded.find("wrap.oversample");
			expect(wrapper && wrapper->configuration.resolve(JSON::parse("[4]"), positional).wasOk());
			if (wrapper)
			{
				const auto& os = wrapper->oversampling;
				expect(os.dynamicFactory == "container.oversample" && os.xmlParameter == "Oversampling");
				expect(os.exponent(4) == 2 && os.exponent(3) == -1 && os.fixedFactories[1] == "container.oversample4x");
				auto factor = wrapper->findParameter("Factor");
				expect(factor && factor->names == StringArray{ "None", "2x", "4x", "8x", "16x" });
				auto invalid = *wrapper;
				invalid.oversampling.fixedFactories.remove(0);
				expect(d::Catalogue().add(invalid).failed());
			}
			expect(wrapper && wrapper->configuration.resolve(JSON::parse(R"({"Factor":4})"), named).wasOk());
			expect(named == positional);
			expect(wrapper && wrapper->configuration.cpp.bind(named, "math::mul<NV>", bound).wasOk());
			expect(bound.setters.empty() && (int)bound.templateArguments[0] == 4);
			auto toggle = loaded.find("control.input_toggle");
			expect(toggle && toggle->parameters.size() == 3 && toggle->parameters[1].unscaled
				&& toggle->parameters[2].unscaled && !toggle->parameters[0].unscaled);
			if (mul)
			{
				auto duplicate = *mul;
				duplicate.factoryPath = "test.duplicate";
				duplicate.parameters.push_back(duplicate.parameters.front());
				expect(loaded.add(duplicate).failed());
			}
			using Help = d::Documentation;
			auto reverb = loaded.find("fx.reverb");
			expect(reverb && reverb->illegalPoly && reverb->findParameter("Width") && reverb->findParameter("Damping"));
			if (reverb)
			{
				expect(reverb->snexInclude == "fx" && reverb->configuration.snex.type == "fx::reverb");
				expect(reverb->documentation.get(Help::ParameterHelp, "Width").isEmpty());
				expect(reverb->documentation.get(Help::ParameterHelp, "Damping").isNotEmpty()
				       == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(reverb->documentation.get(Help::CallbackHelp, "process").isNotEmpty()
				       == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(reverb->documentation.empty() == (HISE_INCLUDE_SCRIPTNODE_DOCS == 0));
				auto copy = *reverb;
				copy.documentation.members = { { Help::ParameterHelp, "Dampening", "Invalid" } };
				expect(d::Catalogue().add(copy).failed());
				copy.documentation.members = { { Help::CallbackHelp, "process", "A" },
				                               { Help::CallbackHelp, "process", "B" } };
				expect(d::Catalogue().add(copy).failed());
			}
			// Check optional help round trips even in the structural-only playground.
			d::Node sample;
			sample.factoryPath = "test.documented";
			sample.callbacks.push_back({ d::Callback::Reset });
			sample.documentation.summary = "Test";
			sample.documentation.members.push_back({ Help::CallbackHelp, "reset", "Test callback" });
			d::Catalogue documented, restored;
			expect(documented.add(sample).wasOk());
			auto json = JSON::toString(documented.toJSON());
			expect(restored.load(JSON::parse(json)).wasOk());
			expect(JSON::toString(restored.toJSON()) == json);
			// Setup: raw input, automatable bounds. Scenario: cross and collapse the bounds.
			// Expected: clamped output, reversed direction and an invertible threshold.
			scriptnode::control::multilogic::minmax2norm rangeNode;
			rangeNode.setParameter<2>(12);
			rangeNode.setParameter<0>(6);
			expectEquals(rangeNode.getValue(), 0.5);
			rangeNode.setParameter<0>(15);
			expectEquals(rangeNode.getValue(), 1.0);
			rangeNode.setParameter<1>(16);
			expectEquals(rangeNode.getValue(), 0.25);
			rangeNode.setParameter<1>(12);
			rangeNode.setParameter<0>(12);
			expectEquals(rangeNode.getValue(), 1.0);
			rangeNode.setParameter<5>(1);
			expectEquals(rangeNode.getValue(), 0.0);
			auto retired = loaded.toJSON();
			expect((int)retired["schemaVersion"] == 3);
			expect(loaded.find("core.fix_delay")->findParameter("FadeTime")->unit == d::Unit::Samples);
			expect(loaded.find("filters.svf")->findParameter("Frequency")->unit == d::Unit::Hz);
			expect(loaded.find("control.pma_unscaled")->unitGroup.joinIntoString(",") == "Value,Add");
			auto converter = loaded.find("control.converter");
			expect(converter->conversions.size() == 14 && converter->conversion(d::Unit::MidiNorm, d::Unit::Hz));
			retired.getDynamicObject()->setProperty("schemaVersion", 2);
			expect(loaded.load(retired).failed() && loaded.find("fx.reverb") == reverb);
			auto bad = loaded.toJSON();
			bad.getDynamicObject()->setProperty("unexpected", 1);
			expect(loaded.load(bad).failed() && loaded.find("fx.reverb") != nullptr);
		}
	}
};
}
