namespace snex::cli
{
/** Bind the compiled receivers once. Only the current instance may reference a JS engine. */
struct ScenarioBindings
{
	using Callbacks = SnexCallableObjectBase::RuntimeCallableList;
	// Release the snapshot before the session and its forwarding callbacks before their targets.
	Callbacks signatures, active;
	std::unique_ptr<CommandLineSession> compiler;
	jit::FunctionCollectionBase::InitialState initial;
	bool native = false;
	bool compiled = false;
	bool compileFailed = false;

	Result begin(const MetadataProviderBase& metadata)
	{
		active = metadata.getCallables();
		if (compiled)
		{
			if (active.size() != signatures.size())
				return Result::fail("Scenario changed runtime callable count");

			for (size_t i = 0; i < active.size(); ++i)
			{
				const auto& a = active[i];
				const auto& b = signatures[i];
				if (!(a == b) || a.isDebugCall != b.isDebugCall || a.realtimeSafe != b.realtimeSafe)
					return Result::fail("Scenario changed runtime callable: " + b.getFunctionSignature());
			}
			if (!native)
				return initial.beginInstance();
		}

		signatures = active;
		for (size_t i = 0; i < signatures.size(); ++i)
		{
			signatures[i].callback.callback = [this, i](const var::NativeFunctionArgs& args)
			{
				return active[i].callback.callback(args);
			};
		}

		compileFailed = true;
		auto* backend = compiler->selectedBackend.get();
		if (auto* session = dynamic_cast<SnexSession*>(backend))
			session->setInitialStateTarget(&initial);
		else if (auto* snob = dynamic_cast<snex::snob::CallableObject*>(backend))
			snob->setInitialStateTarget(&initial);
		else if (dynamic_cast<HardcodedSnexObject*>(backend) != nullptr)
			native = true; // Already compiled. Each adapter owns its own DSP state.
		else
			return Result::fail("Backend does not support sequential instances");

		if (!compiler->compile(signatures))
			return Result::fail("Scenario compilation failed");
		compiled = true;
		compileFailed = false;
		return Result::ok();
	}

	struct ScopedInstance
	{
		ScenarioBindings& bindings;
		~ScopedInstance()
		{
			if (bindings.native)
				bindings.compiler.reset();
			else
				bindings.initial.endInstance();
			bindings.active.clear();
		}
	};
};

int CommandLineRunner::runScenario(ScenarioBindings& bindings, int index)
{
	scenarioIndex = index;
	metadataDefinitions = scenarios[index];
	errorCode = 0;
	try
	{
		if (bindings.compiler == nullptr)
		{
			polyHandler.setEnabled(hasOption(Options::Polyphonic));
			bindings.compiler = createCompiler();
			if (bindings.compiler == nullptr)
				throw UriError::fail("Compiler creation failed");
		}
		auto metadata = createMetadataProvider();
		ScenarioBindings::ScopedInstance instance { bindings };
		auto* js = dynamic_cast<StockJavascriptRuntimeCallable*>(metadata.get());
		if (js == nullptr)
			logError("Process mode requires a Javascript metadata file");
		else if (errorCode == 0)
		{
			if (auto r = bindings.begin(*js); r.failed())
				logError(r.getErrorMessage());
			else if (processInstance(bindings.compiler.get(), js) != 0)
				errorCode = 1;
		}
	}
	catch (const UriError& error)
	{
		logError(error.errorMessage);
	}
	return errorCode;
}

int CommandLineRunner::performScenarios(std::unique_ptr<CommandLineSession> compiler)
{
	ScenarioBindings bindings;
	bindings.compiler = std::move(compiler);
	const auto input = getOption(Options::InputFile);
	Array<var> reports;
	int failed = 0;
	for (int i = 0; i < scenarios.size(); ++i)
	{
		const auto label = input + " scenario " + String(i);
		logMessage("Processing " + label);
		const auto firstMessage = messages.size();
		runScenario(bindings, i);

		if (errorCode != 0)
		{
			++failed;
			logError("Failed " + label);
		}
		DynamicObject::Ptr report = new DynamicObject();
		report->setProperty("input", input);
		report->setProperty("scenario", i);
		report->setProperty("exitCode", errorCode);
		Array<var> errors;
		for (size_t j = firstMessage; j < messages.size(); ++j)
			if (messages[j].errorType == UriError::Error)
				errors.add(messages[j].toJSON());
		report->setProperty("errors", errors);
		reports.add(report.get());
		if (bindings.compileFailed || (errorCode != 0 && hasOption(Options::FailFast)))
			break;
	}
	output->setProperty("scenarios", reports);
	errorCode = failed == 0 ? 0 : 1;
	return errorCode;
}
}
