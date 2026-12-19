/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic startup code for a JUCE application.

  ==============================================================================
*/

#include "../JuceLibraryCode/JuceHeader.h"
#include "MainComponent.h"

#if HISE_MINIMAL_SNEX_RUNTIME
#include "../../../hi_snex/snex_mir/snex_MirBuilder.h"
#include "IndexCatalogPacking.cpp"
#endif


#include "static_include_tests.h"

using namespace juce;
using namespace hise;

//==============================================================================
class jit_playgroundApplication  : public JUCEApplication
{
public:
    //==============================================================================
    jit_playgroundApplication() {}

    const String getApplicationName() override       { return ProjectInfo::projectName; }
    const String getApplicationVersion() override    { return ProjectInfo::versionString; }
    bool moreThanOneInstanceAllowed() override       { return true; }

    void throwErrorAndQuit(const String& message)
    {
        log(message);
        quit();
    }

    void log(const String& message)
    {
        DBG(message);
        std::cout << message << "\n";
    }

#if HISE_MINIMAL_SNEX_RUNTIME
    File resolveCliFile(const String& name, bool isInput) const
    {
        File file = File::isAbsolutePath(name) ? File(name)
            : File::getCurrentWorkingDirectory().getChildFile(name);
        if (file.existsAsFile() || !isInput || File::isAbsolutePath(name))
            return file;

        auto exec = File::getSpecialLocation(File::currentExecutableFile);
        auto root = File(exec.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true));
        return root.getChildFile("test_files/regression").getChildFile(name);
    }

    static Result dumpMirText(snex::jit::Compiler& compiler, const File& output)
    {
        if (compiler.getCompileResult().failed())
            return compiler.getCompileResult();
        // Reuse the resolved shared input, independent of the assembly-display build setting.
        auto input = snex::mir::MirCompiler::createLoweringInput(compiler.getAST(),
            compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
        snex::mir::MirBuilder builder(input);
        if (auto result = builder.parse(); result.failed()) return result;
        return output.replaceWithText(builder.getMirText()) ? Result::ok()
            : Result::fail("Cannot write MIR text: " + output.getFullPathName());
    }

    void compileBinary(const StringArray& tokens)
    {
        const bool dumpOnly = tokens[0] == "--dump-mir";
        String inputName, outputName, astOutput;
        StringArray optimizations;
        int channels = 2;
        for (auto t : tokens)
        {
            if (t != "--compile" && t != "--dump-mir" && !t.startsWith("--input:") && !t.startsWith("--output:")
                && !t.startsWith("--ast-output:") && !t.startsWith("--channels:") && !t.startsWith("--O:"))
            {
                setApplicationReturnValue(2);
                throwErrorAndQuit("Unknown compile option: " + t);
                return;
            }
            if (t.startsWith("--input:")) inputName = t.fromFirstOccurrenceOf("input:", false, false).trim();
            if (t.startsWith("--output:")) outputName = t.fromFirstOccurrenceOf("output:", false, false).trim();
            if (t.startsWith("--ast-output:")) astOutput = t.fromFirstOccurrenceOf("ast-output:", false, false).trim();
            if (t.startsWith("--channels:")) channels = t.fromFirstOccurrenceOf("channels:", false, false).getIntValue();
            if (t.startsWith("--O:"))
                optimizations = StringArray::fromTokens(t.fromFirstOccurrenceOf("O:", false, false), ",", "");
        }
        if (inputName.isEmpty() || outputName.isEmpty() || channels < 1 || (dumpOnly && astOutput.isNotEmpty()))
        {
            setApplicationReturnValue(2);
            throwErrorAndQuit("Use --compile|--dump-mir --input:file.snex --output:file [--channels:2] [--O:Pass]");
            return;
        }

        auto input = resolveCliFile(inputName, true);
        if (!input.existsAsFile())
        {
            setApplicationReturnValue(2);
            throwErrorAndQuit("Input does not exist: " + input.getFullPathName());
            return;
        }

        snex::jit::GlobalScope scope;
        scope.clearOptimizations();
        optimizations.trim();
        optimizations.removeEmptyStrings();
        for (const auto& optimization : optimizations)
        {
            if (!snex::jit::OptimizationIds::Helpers::getAllIds().contains(optimization))
            {
                setApplicationReturnValue(2);
                throwErrorAndQuit("Invalid optimization: " + optimization);
                return;
            }
            scope.addOptimization(optimization);
        }

        snex::jit::Compiler compiler(scope);
        compiler.setUseInterpreter(false);
        auto source = input.loadFileAsString();
        auto libraries = snex::Types::SnexObjectDatabase::parseIncludes(compiler, channels, source, false);
        snex::Types::SnexObjectDatabase::registerObjects(compiler, channels, libraries);
        StringArray libraryIds;
        for (auto* library : libraries)
            libraryIds.add(library->getFactoryId().toString());
        auto object = compiler.compileJitObject(source);
        if (compiler.getCompileResult().failed())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit(compiler.getCompileResult().getErrorMessage());
            return;
        }

        if (dumpOnly)
        {
            auto result = dumpMirText(compiler, resolveCliFile(outputName, false));
            if (result.failed())
            {
                setApplicationReturnValue(1);
                throwErrorAndQuit(result.getErrorMessage());
                return;
            }
            log("Wrote MIR text " + resolveCliFile(outputName, false).getFullPathName());
            quit();
            return;
        }

        MemoryBlock artifact;
        auto result = snex::mir_runtime::PortableMirExporter::write(compiler, object, source,
            scope.getOptimizationPassList(), libraryIds, channels, artifact);
        if (result.failed())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit(result.getErrorMessage());
            return;
        }

        auto output = resolveCliFile(outputName, false);
        if (!output.replaceWithData(artifact.getData(), artifact.getSize()))
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit("Cannot write artifact: " + output.getFullPathName());
            return;
        }
        if (astOutput.isNotEmpty())
        {
            snex::mir_runtime::PortableMirArtifact::Metadata header;
            MemoryBlock payload;
            result = snex::mir_runtime::PortableMirArtifact::read(artifact, header, payload);
            if (result.failed() || header.formatVersion != 4 || !resolveCliFile(astOutput, false).replaceWithData(
                payload.getData(), payload.getSize()))
            {
                setApplicationReturnValue(1);
                throwErrorAndQuit("Cannot write portable AST diagnostic payload");
                return;
            }
        }
        log("Wrote " + output.getFullPathName());
        quit();
    }

    void runBinary(const StringArray& tokens, const String& fileName)
    {
        for (const auto& t : tokens)
        {
            if (t != "--run" && !t.startsWith("--file:") && !t.startsWith("--entry:")
                && !t.startsWith("--args:") && !t.startsWith("--channels:") && !t.startsWith("--source:"))
            {
                setApplicationReturnValue(2);
                throwErrorAndQuit("Unknown run option: " + t);
                return;
            }
        }
        auto file = resolveCliFile(fileName, true);
        MemoryBlock artifact;
        FileInputStream stream(file);
        if (!file.existsAsFile() || !stream.openedOk())
        {
            setApplicationReturnValue(2);
            throwErrorAndQuit("Cannot read artifact: " + file.getFullPathName());
            return;
        }

        if (auto io = snex::mir_runtime::PortableMirArtifact::readStream(stream, artifact); io.failed())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit(io.getErrorMessage());
            return;
        }
        snex::mir_runtime::PortableMirArtifact::Metadata header;
        MemoryBlock binary;
        auto result = snex::mir_runtime::PortableMirArtifact::read(artifact, header, binary);
        if (result.failed())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit(result.getErrorMessage());
            return;
        }

        int channels = (int)header.numChannels;
        for (auto t : tokens)
        {
            if (t.startsWith("--channels:"))
                channels = t.fromFirstOccurrenceOf("channels:", false, false).getIntValue();
            if (t.startsWith("--source:"))
            {
                auto source = resolveCliFile(t.fromFirstOccurrenceOf("source:", false, false).trim(), true);
                if (!source.existsAsFile() || snex::mir_runtime::PortableMirArtifact::hashSource(
                    source.loadFileAsString()) != header.sourceHash)
                {
                    setApplicationReturnValue(1);
                    throwErrorAndQuit("SNOB source hash mismatch: " + source.getFullPathName());
                    return;
                }
            }
        }

        snex::mir_runtime::PortableMirRuntime runtime;
        result = runtime.load(artifact, channels);
        if (result.failed())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit(result.getErrorMessage());
            return;
        }

        String name;
        for (const auto& token : tokens)
            if (token.startsWith("--entry:"))
                name = token.fromFirstOccurrenceOf("entry:", false, false).trim();
        if (name.isEmpty())
            for (const auto& function : header.functions)
                if (function.id == "test" || (function.id == "main" && name.isEmpty()))
                    name = function.id;
        if (name.isEmpty())
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit("Can't find test() or main() in SNOB artifact");
            return;
        }

        String signature;
        for (const auto& function : header.functions)
            if (function.id == name) signature = function.abiSignature;
        auto callable = snex::Callable::parseSignature(signature);
        if (!callable || runtime.findFunction(name) == nullptr)
        {
            setApplicationReturnValue(1);
            throwErrorAndQuit("Unsupported SNOB entry signature: " + signature);
            return;
        }

        snex::jit::FunctionData function;
        function.id = snex::NamespacedIdentifier(name);
        function.returnType = snex::jit::TypeInfo(callable.returnType);
        function.function = runtime.findFunction(name);
        for (int i = 0; i < callable.getNumArgs(); ++i)
            function.addArgs("arg" + String(i), snex::jit::TypeInfo(callable.args[i]));

        Array<snex::VariableStorage> args;
        for (auto t : tokens)
            if (t.startsWith("--args:"))
                for (auto a : StringArray::fromTokens(t.fromFirstOccurrenceOf("args:", false, false), ",", ""))
                {
                    auto value = a.trim();
                    if (value.isEmpty())
                        continue;
                    auto type = snex::Types::Helpers::getTypeFromStringValue(value);
                    args.add(snex::VariableStorage(type, var(value)));
                }
        if (args.size() != callable.getNumArgs())
        {
            setApplicationReturnValue(2);
            throwErrorAndQuit("SNOB argument count does not match " + signature);
            return;
        }
        for (int i = 0; i < args.size(); ++i)
            if (args[i].getType() != callable.args[i])
            {
                setApplicationReturnValue(2);
                throwErrorAndQuit("SNOB argument type does not match " + signature);
                return;
            }

        if (callable.returnType == snex::Types::ID::Void)
        {
            function.callVoidDynamic(args.getRawDataPointer(), args.size());
            log("test() executed OK");
        }
        else
        {
            auto value = function.callDynamic(args.getRawDataPointer(), args.size());
            log("Result: " + snex::Types::Helpers::getCppValueString(value));
        }
        quit();
    }
#endif

    //==============================================================================
    void initialise (const String& commandLine) override
    {
        auto getTestFileDirectory = []()
        {
            auto exec = File::getSpecialLocation(File::SpecialLocationType::currentExecutableFile);
            auto sn = exec.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true);
            return File(sn).getChildFile("test_files");
        };

#if HISE_MINIMAL_SNEX_RUNTIME
        // Preserve argument boundaries, quoted paths, hyphens, and negative numeric values.
        const auto portableTokens = getCommandLineParameterArray();
        if (portableTokens[0] == "--pack-index-catalog" || portableTokens[0] == "--unpack-index-catalog")
        {
            const bool unpack = portableTokens[0] == "--unpack-index-catalog";
            String input, output;
            for (int i = 1; i < portableTokens.size(); ++i)
            {
                auto token = portableTokens[i];
                if (token.startsWith("--input:")) input = token.substring(8);
                else if (token.startsWith("--output:")) output = token.substring(9);
                else { throwErrorAndQuit("Unknown catalog tool option"); return; }
            }
            if (input.isEmpty() || output.isEmpty())
            {
                throwErrorAndQuit("Use --pack-index-catalog or --unpack-index-catalog "
                                  "with --input:file.json --output:file.json");
                return;
            }
            auto result = unpack
                ? indexCatalogPacking::unpack(resolveCliFile(input, true), resolveCliFile(output, false))
                : indexCatalogPacking::pack(resolveCliFile(input, true), resolveCliFile(output, false));
            if (result.failed()) { throwErrorAndQuit(result.getErrorMessage()); return; }
            log(unpack ? "Decoded trusted index catalog" : "Packed trusted index catalog");
            setApplicationReturnValue(0);
            quit();
            return;
        }
        if (portableTokens[0] == "--compile" || portableTokens[0] == "--dump-mir")
        {
            compileBinary(portableTokens);
            return;
        }
        if (portableTokens[0] == "--run")
        {
            for (auto t : portableTokens)
                if (t.startsWith("--file:"))
                {
                    auto name = t.fromFirstOccurrenceOf("file:", false, false).trim();
                    if (name.endsWithIgnoreCase(".snob"))
                    {
                        runBinary(portableTokens, name);
                        return;
                    }
                }
        }
#endif
        if (commandLine.startsWith("--run") || commandLine.startsWith("--benchmark"))
        {
            // Example: --run --file:process_data_member_call.h --process:one.wav --args:4 --O:Inlining --backend:interpreter

            // --run                 // starts this mode, must be first args
            // --args:4              // comma separated list of arguments
            // --O:Inlining          // add optimizations
            // --verbose             // dumps syntax tree & namespace
            // --backend:interpreter // selects backend interpreter|JIT
            // --code:               // quoted inline string, needs a test() function
            // --file:               // loads file code relative from test_files/regression
            // --process:            // uses an audio file and calls test with a matching ProcessData type

            auto tokens = StringArray::fromTokens(commandLine, "--", "");

            String codeToCompile;
            Array<VariableStorage> args;
            StringArray optimizations;
            auto useInterpreter = true;

            AudioSampleBuffer processBuffer;

            bool verbose = false;

            bool isBenchmark = false;

            UriLocation baseLocation;
            baseLocation.processorId = "cli --run";
            

            for (auto t : tokens)
            {
                if (t.startsWith("file:"))
                {
                    auto regFolder = getTestFileDirectory().getChildFile("regression");
                    auto fn = t.fromFirstOccurrenceOf("file:", false, false).trim();
                    auto f = regFolder.getChildFile(fn);

                    baseLocation.uri = fn;

                    if (!f.existsAsFile())
                    {
                        auto list = regFolder.getParentDirectory().findChildFiles(File::findFiles, true, "*.h");

                        for (auto existingFile : list)
                        {
                            if (existingFile.getFileName() == fn)
                            {
                                f = existingFile;
                                break;
                            }
                        }
                    }

                    if (!f.existsAsFile())
                    {
                        throwErrorAndQuit("File " + f.getFullPathName() + " does not exist.");
                        return;
                    }

                    codeToCompile = f.loadFileAsString();
                }
                if (t.startsWith("benchmark"))
                {
                    String code;
                    String nl = "\n";

                    code << "span<float, 4096> data = { 1.0f };" << nl;
                    code << "using IntType = index::wrapped<4096, false>;" << nl;
                    code << "using FloatType = index::normalised<float, IntType>;" << nl;
                    code << "using InterType = index::hermite<FloatType>;" << nl;

                    code << "float main(int input) {" << nl;
                    code << "    InterType idx;" << nl;
                    code << "    float sum = 0.0f;" << nl;
                    code << "    for(int i = 0; i < 4096 * 4; i++)" << nl;
                    code << "    {" << nl;
                    code << "        idx = (float)i * 0.25f;" << nl;
                    code << "        sum += data[idx];" << nl;
                    code << "    }" << nl;
                    code << "    return sum;" << nl;
                    code << "}";

                    codeToCompile = code;
                    isBenchmark = true;
                }
                if (t.startsWith("code:"))
                {
                    codeToCompile = t.fromFirstOccurrenceOf("code:", false, false).trim().unquoted();

                    baseLocation.uri = codeToCompile;
                }
                if (t.startsWith("args:"))
                {
                    auto args_ = t.fromFirstOccurrenceOf("args:", false, false).trim();
                    
                    for (const auto& a : StringArray::fromTokens(args_, ",", ""))
                    {
                        auto value = a.trim();
                        auto type = snex::Types::Helpers::getTypeFromStringValue(value);
                        args.add(VariableStorage(type, var(value)));
                    }
                }
                if (t.startsWith("O:"))
                {
                    auto args_ = t.fromFirstOccurrenceOf("O:", false, false).trim();
                    optimizations = StringArray::fromTokens(args_, ",", "");
                    optimizations.removeEmptyStrings();
                    optimizations.trim();

                    if (optimizations.contains("IndexShortcut"))
                    {
                        snex::interpreter::Engine::setEnableIndexShortcut();
                        optimizations.removeString("IndexShortcut");
                    }

                }
                if (t.startsWith("process:"))
                {
                    auto audioFolder = getTestFileDirectory().getChildFile("wave_files");
                    auto audioFile = audioFolder.getChildFile(t.fromFirstOccurrenceOf("process:", false, false).trim());

                    if (!audioFile.existsAsFile())
                    {
                        throwErrorAndQuit(audioFile.getFullPathName() + " does not exist");
                        return;
                    }

                    double unused, sr;
                    processBuffer = hlac::CompressionHelpers::loadFile(audioFile, unused, &sr);
                }
                if (t.startsWith("verbose"))
                    verbose = true;
                if (t.startsWith("backend:"))
                    useInterpreter = t.contains("interpreter");
            }

            if (codeToCompile.isEmpty())
            {
                throwErrorAndQuit("No code to compile");
                return;
            }
            
            snex::jit::GlobalScope gs;
            
            gs.clearOptimizations();

            auto allIds = OptimizationIds::Helpers::getAllIds();

            for (auto o : optimizations)
            {
                if(allIds.contains(o))
                    gs.addOptimization(o);
                else
                {
                    String msg;
                    msg << "Invalid optimization: " << o << ". Use: " << allIds.joinIntoString(",");
                    throwErrorAndQuit(msg);
                    return;
                }
            }

            snex::jit::Compiler c(gs);
            
            c.setUriErrorLogger(nullptr, baseLocation);
            gs.setUriClasses(nullptr, nullptr, baseLocation);

            c.setUseInterpreter(useInterpreter);

            auto numChannelsToUse = 2;

            if (processBuffer.getNumSamples() > 0)
            {
                numChannelsToUse = processBuffer.getNumChannels();

                String expectedSignature;
                expectedSignature << "test(ProcessData<" << String(numChannelsToUse);
                expectedSignature << ">&";

                if (!codeToCompile.contains(expectedSignature))
                {
                    expectedSignature << "...)";
                    throwErrorAndQuit("Process test mode needs signature " + expectedSignature.quoted());
                    return;
                }
            }

            auto syntaxTreeLogged = false;

            try
            {
                auto libraries = SnexObjectDatabase::parseIncludes(c, numChannelsToUse, codeToCompile, false);
                SnexObjectDatabase::registerObjects(c, numChannelsToUse, libraries);

                if (verbose)
                {
                    log(codeToCompile);
                }

                auto obj = c.compileJitObject(codeToCompile);

                if (verbose)
                {
                    
                    log(c.dumpSyntaxTree());
                    log(c.dumpNamespaceTree());

                    for (auto t : c.getNamespaceHandler().getTemplateClassTypes())
                        log("Template: " + t.id.toString());

                    syntaxTreeLogged = true;
                }

                if (c.getCompileResult().wasOk())
                {
                    log("Compiled OK");
                }
                else
                {
                    throwErrorAndQuit(c.getCompileResult().getErrorMessage());
                    return;
                }

                auto ids = obj.getFunctionIds();

                FunctionData f;

                if (ids.contains(NamespacedIdentifier("test")))
                    f = obj["test"];
                if (ids.contains(NamespacedIdentifier("main")))
                    f = obj["main"];

                if (!f.isResolved())
                {
                    throwErrorAndQuit("Can't find `test()` or `main()` method");
                    return;
                }

                if (processBuffer.getNumSamples() > 0)
                {
                    ProcessDataDyn pd(processBuffer.getArrayOfWritePointers(), processBuffer.getNumSamples(), processBuffer.getNumChannels());
                    auto ptr = reinterpret_cast<void*>(&pd);
                    VariableStorage d(ptr);
                    
                    auto result = f.callDynamic(&d, 1);
                    log("test() executed OK");
                    log("Result: " + Types::Helpers::getCppValueString(result));
                }
                else if (isBenchmark)
                {
                    std::vector<double> times;

                    for (int i = 0; i < 100; i++)
                    {
                        if (i % 10 == 0)
                            log(String(i) + "%");

                        auto now = Time::getMillisecondCounterHiRes();
                        
                        f.callDynamic(args.getRawDataPointer(), args.size());
                        
                        times.push_back(Time::getMillisecondCounterHiRes() - now);
                    }
                    
                    double sum = 0.0;
                    double max = 0.0;

                    for (auto s : times)
                    {
                        sum += s;
                        max = jmax(s, max);
                    }

                    log("MAX: " + String(max) + ", AVG: " + String(sum / (double)times.size()));

                    log("Done");
                    quit();
                    return;
                }
                else
                {
                    auto result = f.callDynamic(args.getRawDataPointer(), args.size());
                    log("test() executed OK");
                    log("Result: " + Types::Helpers::getCppValueString(result));
                }

                
            }
            catch (UriError& e)
            {
                if (verbose && !syntaxTreeLogged)
                {
                    log(c.dumpSyntaxTree());
                    log(c.dumpNamespaceTree());
                }

                throwErrorAndQuit(e.toFullCallStack());
                return;
            }
            catch (interpreter::Engine::CallError& e)
            {
                if (verbose && !syntaxTreeLogged)
                {
                    log(c.dumpSyntaxTree());
                    log(c.dumpNamespaceTree());
                }

                throwErrorAndQuit("Runtime error: " + e.e.toFullCallStack());
                return;
            }
            
            quit();
            return;
        }

        if ((commandLine.startsWith("--unittest")))
        {
            auto tokens = StringArray::fromTokens(commandLine, " \t\r\n", "\"'");

            std::map<String, String> args;

            for (auto t : tokens)
            {
                auto key = t.upToFirstOccurrenceOf(":", false, false).trim().trimCharactersAtStart("-").toLowerCase();
                auto value = t.fromFirstOccurrenceOf(":", false, false).trim();

                if (key.isNotEmpty() && value.isNotEmpty())
                    args[key] = value;
            }
             
            auto backend = args["backend"];

            auto oarg = args["o"];
            StringArray optimizations;

            if (oarg == "O1")
            {
                optimizations = OptimizationIds::Helpers::getDefaultIds();
            }
            else if (oarg == "O2" || oarg == "O3")
            {
                optimizations = OptimizationIds::Helpers::getAllIds();
            }
            else
            {
                optimizations = StringArray::fromTokens(oarg, ",", "");
            }

            optimizations.removeDuplicates(false);
            optimizations.removeEmptyStrings();

            if (backend.isNotEmpty())
            {
                if (backend != "JIT" && backend != "interpreter")
                {
                    setApplicationReturnValue(2);
                    throwErrorAndQuit("Unknown backend: " + backend + ". Use JIT or interpreter.");
                    return;
                }

                snex::jit::Compiler::testBackendOverride = { true, backend == "interpreter" };
            }

            auto test = args["test"];
            auto category = args["category"];
            auto solo = args["solo"];
            
            log("Optimizations: " + optimizations.joinIntoString(";"));

            snex::SnexUnitTestRunner snexRunner(optimizations);
            

            auto failures = snexRunner.run(test, category, solo);

			// The default JUCE logger only reaches the debugger on Windows.
			if (failures != 0 && !juce::juce_isRunningUnderDebugger())
			{
				for (int i = 0; i < snexRunner.getNumResults(); ++i)
				{
					auto* result = snexRunner.getResult(i);
					if (result->failures != 0)
						for (const auto& message : result->messages)
							std::cout << "SNEX FAIL: " << result->unitTestName << " / "
							          << result->subcategoryName << ": " << message << "\n";
				}
			}

            if (snexRunner.getNumResults() == 0)
            {
                setApplicationReturnValue(2);
                throwErrorAndQuit("FAILED!! No tests have been run. Check the filter args");
                return;
            }
            
            String resultMessage;
            resultMessage << "Number of test results: " << snexRunner.getNumResults();

            if (failures != 0)
            {
                resultMessage << " FAILED!! " << failures << " assertions failed";
                setApplicationReturnValue(2);
            }
            
            throwErrorAndQuit(resultMessage);
            return;



#if 0 // REENABLE AFTER REDESIGN
            snex::interpreter::Engine::setEnableIndexShortcut();
            runner.setAssertOnFailure(false);
            runner.setPassesAreLogged(false);

            auto testId = commandLine.fromFirstOccurrenceOf("--test:", false, false)
                .upToFirstOccurrenceOf(" ", false, false).trim();

            if (!commandLine.contains("--test:") && commandLine.contains("--parser"))
                testId = "parser";

            if (testId.isEmpty())
            {
                if (commandLine.contains("--test:"))
                {
                    setApplicationReturnValue(2);
                    throwErrorAndQuit("Missing test group. Use test_files, parser, parser_core, diagnostics, integration, or language.");
                    return;
                }

                runner.runTestsInCategory("snex");
            }
            else
            {
                String testName;

                if (testId == "test_files") testName = "SNEX test_files";
                else if (testId == "parser" || testId == "parser_core") testName = "SNEX parser";
                else if (testId == "diagnostics") testName = "SNEX diagnostic definition scan";
                else if (testId == "integration") testName = "SNEX integration";
                else if (testId == "language") testName = "SNEX language";

                Array<UnitTest*> selected;
                for (auto* test : UnitTest::getTestsInCategory("snex"))
                {
                    if (test->getName() == testName ||
                        (testId == "parser" && test->getName() == "SNEX diagnostic definition scan") ||
                        (testId == "integration" && test->getName() == "Production portable SNEX parity"))
                        selected.add(test);
                }

                if (testName.isEmpty() || selected.isEmpty())
                {
                    setApplicationReturnValue(2);
                    throwErrorAndQuit("Unknown test group: " + testId +
                        ". Use test_files, parser, parser_core, diagnostics, integration, or language.");
                    return;
                }

                runner.runTests(selected);
            }

            int failures = 0;
            for (int i = 0; i < runner.getNumResults(); ++i)
            {
                if (auto* result = runner.getResult(i))
                {
                    failures += result->failures;

                    if (result->failures != 0)
                    {
                        for (const auto& message : result->messages)
                        {
                            auto summary = message.upToFirstOccurrenceOf("\n", false, false).trim();
                            log("SNEX FAIL: " + result->unitTestName + " / "
                                + result->subcategoryName + ": " + summary);
                        }
                    }
                }
            }

            String resultMessage;
            resultMessage << "Number of test results: " << runner.getNumResults();
            if (failures != 0)
                resultMessage << " FAILED!! " << failures << " assertions failed";

            throwErrorAndQuit(resultMessage);
            return;
#endif
        }

		
		//runner.runTestsInCategory("node_tests");

        // This method is where you should put your application's initialisation code..

        mainWindow.reset (new MainWindow (getApplicationName()));
    }

    void shutdown() override
    {
        // Add your application's shutdown code here..

        mainWindow = nullptr; // (deletes our window)
    }

    //==============================================================================
    void systemRequestedQuit() override
    {
        // This is called when the app is being asked to quit: you can ignore this
        // request and let the app carry on running, or call quit() to allow the app to close.
        quit();
    }

    void anotherInstanceStarted (const String& commandLine) override
    {
        // When another instance of the app is launched while this one is running,
        // this method is invoked, and the commandLine parameter tells you what
        // the other instance's command-line arguments were.
    }

    //==============================================================================
    /*
        This class implements the desktop window that contains an instance of
        our MainComponent class.
    */
    class MainWindow    : public DocumentWindow
    {
    public:
        MainWindow (String name)  : DocumentWindow (name,
                                                    Desktop::getInstance().getDefaultLookAndFeel()
                                                                          .findColour (ResizableWindow::backgroundColourId),
                                                    DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);

           #if JUCE_IOS || JUCE_ANDROID
            setFullScreen (true);
           #else
            setResizable (true, true);
            centreWithSize (getWidth(), getHeight());
           #endif

            setVisible (true);
        }

        void closeButtonPressed() override
        {
            // This is called when the user tries to close this window. Here, we'll just
            // ask the app to quit when this happens, but you can change this to do
            // whatever you need.
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

        /* Note: Be careful if you override any DocumentWindow methods - the base
           class uses a lot of them, so by overriding you might break its functionality.
           It's best to do all your work in your content component instead, but if
           you really have to override any DocumentWindow methods, make sure your
           subclass also calls the superclass's method.
        */

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
	UnitTestRunner runner;
};

//==============================================================================
// This macro generates the main() routine that launches the app.
START_JUCE_APPLICATION (jit_playgroundApplication)
