namespace snex::cli
{
namespace comparison
{
struct Metrics
{
	double maximum = 0.0, sumSquares = 0.0;
	int64 count = 0;
	int firstChannel = -1, firstSample = -1;
	bool finite = true;

	void add(double reference, double actual, double tolerance, int channel, int sample)
	{
		const auto delta = actual - reference;
		const auto magnitude = std::abs(delta);
		if ((firstSample < 0 || sample < firstSample) && (!std::isfinite(delta) || magnitude > tolerance))
		{
			firstChannel = channel;
			firstSample = sample;
		}
		++count;
		if (!std::isfinite(delta))
			finite = false;
		else
		{
			maximum = jmax(maximum, magnitude);
			sumSquares += delta * delta;
		}
	}

	void measure(const AudioSampleBuffer& ref, const AudioSampleBuffer& actual, double tolerance)
	{
		for (int c = 0; c < ref.getNumChannels(); ++c)
		{
			const auto* a = ref.getReadPointer(c);
			const auto* b = actual.getReadPointer(c);
			for (int n = 0; n < ref.getNumSamples(); ++n)
				add(a[n], b[n], tolerance, c, n);
		}
	}

	String publish(DynamicObject& report) const
	{
		String text;
		if (finite)
		{
			const auto rms = count <= 1 ? maximum : std::sqrt(sumSquares / (double)count);
			report.setProperty("maxError", maximum);
			report.setProperty("rmsError", rms);
			text << "max=" << maximum << " RMS=" << rms;
		}
		else
		{
			report.setProperty("nonFinite", true);
			text = "non-finite result";
		}
		if (firstSample >= 0)
		{
			String where = firstChannel < 0 ? String("function result")
				: "channel " + String(firstChannel) + " sample " + String(firstSample);
			report.setProperty("firstMismatch", where);
			text << " first mismatch: " << where;
		}
		return text;
	}
};

static bool writeWave(const File& path, const AudioSampleBuffer& audio, double rate)
{
	if (path.getParentDirectory().createDirectory().failed())
		return false;
	TemporaryFile temp(path);
	auto stream = temp.getFile().createOutputStream();
	if (!stream)
		return false;
	WavAudioFormat format;
	std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(), rate,
	                                        (unsigned int)audio.getNumChannels(), 32, {}, 0));
	if (!writer)
		return false;
	stream.release(); // The writer owns the stream on success.
	if (!writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()) || !writer->flush())
		return false;
	writer.reset();
	return temp.overwriteTargetFileWithTemporary();
}
}

int CommandLineRunner::compare()
{
	const bool function = hasOption(Options::Function);
	if (function && !scenarios.isEmpty())
		throw UriError::fail("scenarios require audio comparison");
	if (getInputUri().endsWithIgnoreCase(".snob"))
		throw UriError::fail("compare requires source input, not a SNOB artifact");
	var number;
	if (!parseDefinitionNumber(getOption(Options::Tolerance, "1e-6"), number) || (double)number < 0.0)
		throw UriError::fail("--tolerance requires a finite non-negative number");
	const auto tolerance = (double)number;
	auto names = StringArray::fromTokens(getOption(Options::Backends, SNEX_CLI_EMBEDDED ? "jit,cpp" : "jit,debug"),
	                                    ",", "");
	names.trim();
	if (names.size() < 2)
		throw UriError::fail("--backends requires at least two distinct backends");

	// Keep the runner (logger, poly handler and definitions) alive as long as its compiled session.
	struct Backend
	{
		Backend(const File& directory, const ProjectContext& context) : runner(directory, &context) {}
		CommandLineRunner runner;
		ScenarioBindings bindings;
		Capture result;
		bool available = false, writeDifference = false;
	};
	std::vector<std::unique_ptr<Backend>> programs;
	for (int i = 0; i < names.size(); ++i)
	{
		if (names[i] == "interpreter")
			names.set(i, "debug");
		const auto name = names[i];
		if (name != "jit" && name != "debug" && !(SNEX_CLI_EMBEDDED && name == "cpp"))
			throw UriError::fail("Unavailable comparison backend: " + name);
		if (names.indexOf(name) != i)
			throw UriError::fail("Duplicate comparison backend: " + name);
		auto& program = *programs.emplace_back(std::make_unique<Backend>(workingDirectory, project));
		auto& child = program.runner;
		child.selectedMode = getHelp(function ? Action::Run : Action::Process);
		child.options = options;
		child.renderSuffix = renderSuffix;
		child.expandedInput = true;
		child.options[Options::Backend] = name;
		child.launchSource = launchSource;
		child.scenarios = scenarios;
		child.metadataDefinitions = metadataDefinitions;
		if (name == "cpp")
			child.options.erase(Options::Optimizations);
		else
			child.preprocessors = preprocessors.clone();
		child.capture = &program.result;
	}

	output->setProperty("reference", names[0]);
	output->setProperty("tolerance", tolerance);
	Array<var> cases;
	bool failed = false;
	for (int s = 0; s < jmax(1, scenarios.size()); ++s)
	{
		bool mismatch = false, compilationFailed = false;
		Array<var> reports;
		if (!scenarios.isEmpty())
			logMessage("Comparing scenario " + String(s));
		for (int i = 0; i < names.size(); ++i)
		{
			auto& program = *programs[(size_t)i];
			auto& child = program.runner;
			auto& result = program.result;
			result = Capture();
			program.writeDifference = false;
			child.resetReport();
			const int code = scenarios.isEmpty() ? child.performAction() : child.runScenario(program.bindings, s);
			compilationFailed |= program.bindings.compileFailed;
			auto& report = *child.output;
			report.setProperty("backend", names[i]);
			report.setProperty("definitions", child.preprocessors);
			report.setProperty("exitCode", code);
			String summary = names[i] + " definitions=" + JSON::toString(child.preprocessors, true);
			if (hasOption(Options::Profile))
			{
				report.setProperty("executionMs", result.elapsedMs);
				summary << " execution=" << String(result.elapsedMs, 6) << " ms";
			}
			const auto& value = result.value;
			program.available = function ? (value.isInt() || value.isInt64() || value.isDouble() || value.isBool())
			                             : result.audio.getNumChannels() > 0 && result.audio.getNumSamples() > 0;
			bool ok = code == 0 && program.available;
			if (function && program.available)
			{
				const bool finite = std::isfinite((double)value);
				report.setProperty("value", finite ? value : var(value.toString()));
				ok &= finite;
				summary << " result=" << value.toString();
			}
			if (!function && program.available)
			{
				report.setProperty("sampleRate", result.sampleRate);
				report.setProperty("numChannels", result.audio.getNumChannels());
				report.setProperty("numSamples", result.audio.getNumSamples());
			}
			if (!program.available)
				summary << (function ? " missing numeric result" : " missing audio render");
			else if (i > 0 && programs.front()->available)
			{
				const auto& ref = programs.front()->result;
				comparison::Metrics metrics;
				if (function)
					metrics.add((double)ref.value, (double)value, tolerance, -1, 0);
				else if (ref.sampleRate != result.sampleRate || ref.audio.getNumChannels() != result.audio.getNumChannels()
				         || ref.audio.getNumSamples() != result.audio.getNumSamples())
				{
					report.setProperty("shapeMismatch", true);
					summary << " audio shape mismatch";
					ok = false;
				}
				else
				{
					metrics.measure(ref.audio, result.audio, tolerance);
					program.writeDifference = metrics.firstSample >= 0;
				}
				if (metrics.count != 0)
					summary << " " << metrics.publish(report);
				ok &= metrics.firstSample < 0;
			}
			report.setProperty("passed", ok);
			reports.add(&report);
			if (!hasOption(Options::Agent))
				consoleOutput << child.finish(code).consoleOutput;
			if (ok)
				logMessage(summary);
			else
				logError(summary);
			mismatch |= !ok;
		}

		if (!function && !hasOption(Options::NoOutput) && (mismatch || hasOption(Options::OutputFile)))
		{
			const auto pattern = getOption(Options::OutputFile, "default");
			for (int i = 0; i < names.size(); ++i)
			{
				auto& program = *programs[(size_t)i];
				if (!program.available)
					continue;
				auto path = program.runner.getProcessOutputFile(program.result.specs, pattern);
				String suffix;
				if (pattern != "default" && !pattern.contains("{backend}"))
					suffix << "-" << names[i];
				if (!scenarios.isEmpty() && !pattern.contains("{scenario}"))
					suffix << "-" << s;
				auto save = [&](const AudioSampleBuffer& signal, const String& extra, const Identifier& key)
				{
					const auto file = path.getSiblingFile(path.getFileNameWithoutExtension() + suffix + extra + ".wav")
					                      .getNonexistentSibling();
					if (!comparison::writeWave(file, signal, program.result.sampleRate))
					{
						logError("Cannot write " + file.getFullPathName());
						mismatch = true;
						return;
					}
					program.runner.output->setProperty(key, file.getFullPathName());
					logMessage("Wrote " + file.getFullPathName());
				};
				save(program.result.audio, {}, "outputFile");
				if (program.writeDifference)
				{
					// The candidate is no longer needed. Reuse its storage rather than keeping N extra renders.
					auto& diff = program.result.audio;
					for (int c = 0; c < diff.getNumChannels(); ++c)
						diff.addFrom(c, 0, programs.front()->result.audio, c, 0, diff.getNumSamples(), -1.0f);
					save(diff, "-diff", "differenceFile");
				}
			}
		}
		if (scenarios.isEmpty())
			output->setProperty("backends", reports);
		else
		{
			DynamicObject::Ptr item = new DynamicObject();
			item->setProperty("scenario", s);
			item->setProperty("backends", reports);
			item->setProperty("exitCode", mismatch ? 1 : 0);
			cases.add(item.get());
		}
		failed |= mismatch;
		if (compilationFailed || (mismatch && hasOption(Options::FailFast)))
			break;
	}
	if (!scenarios.isEmpty())
		output->setProperty("scenarios", cases);
	output->setProperty("passed", !failed);
	return failed ? 1 : 0;
}
}
