namespace snex::system_tests
{
class LibraryParity : public jit::FilterableUnitTest
{
	using Node = scriptnode::metadata::Node;
	using Catalogue = scriptnode::metadata::Catalogue;
	using NativeMap = scriptnode::NativeNodeFunctionMap;

public:
	LibraryParity() : FilterableUnitTest("snex_library_parity", "snex_system") {}

	void runTest() override
	{
		if (shouldRunTest("Parity checker"))
			checkDetector();

		Catalogue catalogue;
		auto result = Catalogue::createBuiltin(catalogue);
		if (result.failed())
		{
			beginTest("Builtin catalogue");
			expect(false, result.getErrorMessage());
			return;
		}

		if (shouldRunTest("Exclusion metadata"))
		{
			Catalogue loaded;
			auto status = loaded.load(catalogue.toJSON());
			expect(status.wasOk(), status.getErrorMessage());
			for (const auto& entry : catalogue.entries())
			{
				auto* n = loaded.find(entry.first);
				expect(n != nullptr && n->snexExclusion == entry.second.snexExclusion
				       && n->compilation == entry.second.compilation && validReview(*n), entry.first);
			}
		}

		if (shouldRunTest("Configuration domains"))
		{
			auto* fader = catalogue.find("control.xfader");
			expect(fader != nullptr);
			if (fader != nullptr)
			{
				auto cases = structuralCases(*fader);
				expectEquals(cases.size(), 63);
				expect(cases.contains("control.xfader/Linear/2"));
				expect(cases.contains("control.xfader/Threshold/8"));
			}
			auto* branch = catalogue.find("control.branch_cable");
			expect(branch != nullptr && structuralCases(*branch).contains("control.branch_cable/0"));
		}

		StringArray templates, types;
		if (shouldRunTest("Implementation strategies"))
		{
			collectTypes(templates, types);
			checkStrategies(catalogue, types);
		}
		if (shouldRunTest("Native bindings"))
		{
			if (types.isEmpty()) collectTypes(templates, types);
			checkNativeBindings(catalogue, templates);
		}
		if (shouldRunTest("SNEX registrations"))
		{
			if (types.isEmpty()) collectTypes(templates, types);
			checkRegistrations(catalogue, types, templates);
		}

		StringArray passed;
		if (shouldRunTest("Behavioural coverage") || getTestFilter() == "matrix")
		{
			checkMatrix(passed);
			if (getTestFilter() != "matrix")
				checkEvidence(catalogue, passed);
		}
	}

private:
	static StringArray differences(const StringArray& required, const StringArray& actual)
	{
		StringArray failures;
		for (const auto& id : required)
			if (!actual.contains(id))
				failures.add("Missing: " + id);
		for (const auto& id : actual)
			if (!required.contains(id))
				failures.add("Unexpected: " + id);
		return failures;
	}

	static bool validReview(const Node& n)
	{
		const auto approved = scriptnode::metadata::Factory::declaration(n.factoryPath);
		return n.snexExclusion == approved.snexExclusion
		    && (n.compilation != Node::Support::No || approved.snexExclusion != Node::SnexExclusion::None)
		    && (n.snexExclusion == Node::SnexExclusion::None || n.compilation == approved.compilation);
	}

	static bool excluded(const Node& n)
	{
		return n.snexExclusion != Node::SnexExclusion::None && validReview(n);
	}

	static bool close(double actual, double reference, double absolute, double relative)
	{
		return std::isfinite(actual) && std::isfinite(reference)
		    && std::abs(actual - reference) <= absolute + relative * std::abs(reference);
	}

	/** Setup: Two equal-size inventories and an explicitly missing implementation.
	 *  Scenario: Swap an identity, omit a test or supply an invalid sample.
	 *  Expected: Neither counts, status labels nor non-finite arithmetic can mask gaps.
	 */
	void checkDetector()
	{
		const StringArray required { "core.gain", "core.oscillator" };
		expect(differences(required, required).isEmpty());
		auto swapped = differences(required, { "core.gain", "core.other" });
		expect(swapped.contains("Missing: core.oscillator"));
		expect(swapped.contains("Unexpected: core.other"));
		expect(differences(required, { "core.gain" }).contains("Missing: core.oscillator"));
		// A Missing declaration creates an obligation, not a result. Only successful runs enter passed.
		Node missing;
		missing.factoryPath = "core.new";
		expect(differences(structuralCases(missing), {}).contains("Missing: core.new"));
		missing.compilation = Node::Support::No;
		expect(!validReview(missing) && !excluded(missing));
		missing.snexExclusion = Node::SnexExclusion::DebugTool;
		expect(!validReview(missing) && !excluded(missing));
		auto legacy = scriptnode::metadata::Factory::declaration("core.snex_osc");
		expect(excluded(legacy) && legacy.compilation != Node::Support::No);
		expect(close(std::nextafter(1.0f, 2.0f), 1.0, 0.0, 1.2e-7));
		expect(!close(1.01, 1.0, 1.e-7, 1.e-6));
		expect(!close(std::numeric_limits<double>::infinity(), 1.0, 1.e-7, 1.e-6));
	}

	/** Setup: Builtin records and independently registered SNEX types.
	 *  Scenario: Round-trip each strategy and group the inventory by intended implementation.
	 *  Expected: Every applicable record is assigned, even when its implementation is missing.
	 */
	void checkStrategies(const Catalogue& catalogue, const StringArray& types)
	{
		using Strategy = Node::SnexImplementation;
		Catalogue loaded;
		auto result = loaded.load(JSON::parse(JSON::toString(catalogue.toJSON())));
		expect(result.wasOk(), result.getErrorMessage());
		const StringArray names { "Unassigned", "StandardLibrary", "Native", "NativeWithParameters", "Custom" };
		std::vector<StringArray> groups(names.size()), registered(names.size());
		StringArray exclusions, nativeMigrations;
		for (const auto& entry : catalogue.entries())
		{
			const auto& n = entry.second;
			const auto* copy = loaded.find(entry.first);
			expect(copy && copy->snexImplementation == n.snexImplementation, entry.first);
			expect(validReview(n), entry.first);
			if (excluded(n))
			{
				exclusions.add(entry.first);
				expect(n.snexImplementation == Strategy::Unassigned, entry.first);
				continue;
			}
			const int index = (int)n.snexImplementation;
			if (!isPositiveAndBelow(index, names.size()))
			{
				expect(false, "Unknown strategy: " + entry.first);
				continue;
			}
			groups[index].add(entry.first);
			if (types.contains(entry.first)) registered[index].add(entry.first);
			if (n.snexInclude.isNotEmpty() && n.snexImplementation != Strategy::Native)
				nativeMigrations.add(entry.first);
		}
		const auto& source = groups[(int)Strategy::StandardLibrary];
		expect(source.contains("math.mul") && source.contains("routing.matrix") && source.contains("control.random"));
		expect(groups[(int)Strategy::Native].contains("control.tempo_sync"));
		expect(groups[(int)Strategy::NativeWithParameters].contains("routing.global_cable"));
		expect(groups[(int)Strategy::Custom].contains("container.clone"));
		for (int i = 0; i < names.size(); ++i)
		{
			auto report = names[i] + ": " + String(groups[i].size()) + " (" + String(registered[i].size())
			            + " registered by name): " + groups[i].joinIntoString(", ");
			std::printf("SNEX PROFILE: %s\n", report.toRawUTF8());
			if (i == 0 && !groups[i].isEmpty()) expect(false, report);
		}
		std::printf("SNEX PROFILE: Excluded: %d: %s\n", exclusions.size(), exclusions.joinIntoString(", ").toRawUTF8());
		std::printf("SNEX PROFILE: Native imports targeting another strategy: %s\n",
		            nativeMigrations.joinIntoString(", ").toRawUTF8());

		// Older v4 snapshots have no strategy. Never infer one from registration or the current builtin map.
		auto json = catalogue.toJSON();
		auto& first = json["nodes"].getArray()->getReference(0);
		auto* record = first.getDynamicObject();
		record->removeProperty("snexImplementation");
		Catalogue legacy;
		expect(legacy.load(json).wasOk());
		auto* node = legacy.find(first["factoryPath"].toString());
		expect(node && node->snexImplementation == Strategy::Unassigned);
		for (var invalid : { var(-1), var(99), var("Native") })
		{
			record->setProperty("snexImplementation", invalid);
			Catalogue broken;
			expect(broken.load(json).failed());
		}
		record->setProperty("snexImplementation", (int)Strategy::Native);
		record->setProperty("snexExclusion", (int)Node::SnexExclusion::DebugTool);
		Catalogue contradictory;
		expect(contradictory.load(json).failed());
	}

	/** Setup: Only ordinary native imports declare an include and channel mask.
	 *  Scenario: Compare concrete factory keys, including both voice variants, before resolving callbacks.
	 *  Expected: No undeclared, missing or empty function bindings.
	 */
	void checkNativeBindings(const Catalogue& catalogue, const StringArray& templates)
	{
		StringArray required;
		for (const auto& entry : catalogue.entries())
		{
			const auto& node = entry.second;
			if (excluded(node) || node.kind != Node::Leaf || node.snexInclude.isEmpty())
				continue;
			auto type = entry.first.replace(".", "::");
			// The native generator's voice argument is not the SNEX import's template arity.
			if (templates.contains(entry.first))
			{
				required.add(type + "<1>");
				required.addIfNotAlreadyThere(type + "<" + String(NUM_POLYPHONIC_VOICES) + ">");
			}
			else
				required.add(type);
		}
		const auto actual = NativeMap::getRegisteredNodeIds();
		for (const auto& issue : differences(required, actual))
			expect(false, "Native map: " + issue);
		NativeMap map;
		for (const auto& id : actual)
		{
			auto* info = NativeMap::getNodeInfo(id);
			expect(info != nullptr && !info->functions.empty() && map.registerNode(id), id);
			if (info == nullptr) continue;
			auto path = id.upToFirstOccurrenceOf("<", false, false).replace("::", ".");
			if (auto* node = catalogue.find(path))
			{
				int mask = 0;
				if (info->findFunction("process_vp_ProcessData_1_")) mask |= Node::Mono;
				if (info->findFunction("process_vp_ProcessData_2_")) mask |= Node::Stereo;
				if (info->findFunction("process_vp_ProcessDataDyn")) mask |= Node::Dynamic;
				expectEquals(mask, node->snexChannels, id + " channel mask");
			}
			for (const auto& function : info->functions)
			{
				auto found = map.getEntries().find(function.first);
				expect(found != map.getEntries().end() && found->second != nullptr
				       && found->second == function.second, id + ": " + function.first);
			}
		}
	}

	/** Setup: Load the compiler's own library list, not the native map's subset.
	 *  Scenario: Inspect public templates, concrete types and composition ingredients.
	 *  Expected: Missing types fail even when the exporter has an alternative implementation.
	 */
	static void collectTypes(StringArray& templates, StringArray& types)
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		StringArray names;
		for (auto id : Types::SnexObjectDatabase::getAvailableLibraryList())
			names.add(id.toString());
		auto libraries = Types::SnexObjectDatabase::resolveLibraries(compiler, 2, names);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto& handler = compiler.getNamespaceHandler();
		for (const auto& t : handler.getTemplateClassTypes())
			templates.addIfNotAlreadyThere(t.id.id.toString().replace("::", "."));
		types = templates;
		for (auto* t : handler.getComplexTypeList())
			types.addIfNotAlreadyThere(t->getActualTypeString().replace("::", "."));
	}

	void checkRegistrations(const Catalogue& catalogue, const StringArray& types, const StringArray& templates)
	{
		using Composition = scriptnode::metadata::ContainerComposition;
		StringArray families;
		for (const auto& entry : catalogue.entries())
			if (entry.second.kind != Node::Wrapper)
				families.addIfNotAlreadyThere(entry.first.upToFirstOccurrenceOf(".", false, false));
		// The wrap namespace also hosts standalone FFT types with no scriptnode factory.
		// Check the native scriptnode wrapper descriptors, not every unrelated compiler extension.
		for (const auto& descriptor : scriptnode::metadata::wrapper_signatures::all)
		{
			auto id = String(descriptor.type).replace("::", ".");
			auto* wrapper = catalogue.find(id);
			expect(wrapper != nullptr && wrapper->kind == Node::Wrapper, "Missing wrapper metadata: " + id);
			expect(templates.contains(id) == descriptor.registeredInSnex, "Stale wrapper registration: " + id);
		}
		// Concrete native imports are checked in both directions by the map test. Non-node
		// helpers such as control::xfader_logic are not public node registrations.
		for (const auto& id : templates)
			if (families.contains(id.upToFirstOccurrenceOf(".", false, false)))
				expect(catalogue.find(id) != nullptr, "Unexpected SNEX template: " + id);

		for (const auto& entry : catalogue.entries())
		{
			const auto& n = entry.second;
			expect(validReview(n), "Exclusion requires architectural review: " + entry.first);
			if (excluded(n)) continue;
			if (types.contains(entry.first)) continue;
			const auto& c = n.composition;
			if (n.kind == Node::Container && c.base == Composition::Serial
			    && types.contains("container.chain") && c.wrapper.isNotEmpty() && types.contains(c.wrapper))
				continue;
			expect(false, "Missing SNEX type or composition: " + entry.first);
		}
	}

	/** Setup: A handwritten stereo frame probe, independent of graph lowering.
	 *  Scenario: Compare native math.mul with all three paths, including both reloaded runtimes.
	 *  Expected: Only the specific probe receives credit, never the entire node.
	 */
	void checkMatrix(StringArray& passed)
	{
		const String source = R"snex(#include <math>
math::mul<1> gain;
float test(float x)
{
	span<float, 2> frame = { 0.0f };
	frame[0] = x;
	gain.setParameter<0>(0.5);
	gain.processFrame(frame);
	return frame[0];
})snex";
		runMatrix("math.mul/stereo-frame", source, 2, passed, [this](auto function)
		{
			scriptnode::math::mul<1> gain;
			gain.setParameter<0>(0.5);
			bool ok = true;
			for (float x : { -1.0f, 0.0f, 0.5f, 2.0f })
			{
				span<float, 2> frame = { x, 0.0f };
				gain.processFrame(frame);
				auto actual = function.template call<float>(x);
				// One float epsilon at unity, with an absolute floor near zero.
				if (!close(actual, frame[0], 1.e-7, std::numeric_limits<float>::epsilon()))
				{
					expect(false, "Input " + String(x) + ": native=" + String(frame[0]) + ", actual=" + String(actual));
					ok = false;
				}
			}
			return ok;
		});
	}

	template <typename Compare>
	void runMatrix(const String& id, const String& source, int channels, StringArray& passed, Compare compare)
	{
		bool complete = true;
		for (auto config : { Configuration{ "interpreter", Backend::Interpreter },
		                     Configuration{ "mir", Backend::Mir }, Configuration{ "reload", Backend::Snob } })
		{
			beginTest(id + "/" + config.id);
			bool matched = false;
			auto result = SystemTests::runConfiguration(config, source, channels, {}, [&](auto first, auto second, int count)
			{
				if (!SystemTests::valid(first) || !SystemTests::valid(second)) return;
				matched = compare(first);
				if (count == 2) matched = compare(second) && matched;
			});
			expect(result.wasOk() && matched, result.failed() ? result.getErrorMessage() : "No matching result");
			complete = complete && result.wasOk() && matched;
		}
		if (complete) passed.add(id);
	}

	// Keep structural choices independent of fixture registration. Do not treat arbitrary
	// numerical parameters, source expressions or connection names as finite mode lists.
	static StringArray structuralCases(const Node& node)
	{
		StringArray cases { node.factoryPath };
		for (const auto& property : node.properties)
		{
			if (property.kind != Node::Property::Choice) continue;
			StringArray next;
			for (const auto& prefix : cases)
				for (const auto& name : property.choices)
					next.add(prefix + "/" + name);
			cases = std::move(next);
		}
		if (node.outputCountProperty.isNotEmpty())
		{
			auto* outputs = node.findProperty(node.outputCountProperty);
			if (outputs == nullptr || outputs->minimum < 0) return {};
			StringArray next;
			for (const auto& prefix : cases)
				for (int i = outputs->minimum; i <= outputs->maximum; ++i)
					next.add(prefix + "/" + String(i));
			cases = std::move(next);
		}
		return cases;
	}

	void checkEvidence(const Catalogue& catalogue, const StringArray& passed)
	{
		beginTest("Required full-matrix evidence");
		StringArray required { "math.mul/stereo-frame" };
		for (const auto& entry : catalogue.entries())
		{
			const auto& n = entry.second;
			if (excluded(n)) continue;
			auto cases = structuralCases(n);
			expect(!cases.isEmpty(), "Empty configuration domain: " + entry.first);
			required.addArray(cases);
		}
		for (const auto& issue : differences(required, passed))
			expect(false, "Behaviour: " + issue);
	}
};
}
