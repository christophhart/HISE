/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic startup code for a JUCE application.

  ==============================================================================
*/

#include "../JuceLibraryCode/JuceHeader.h"
#include "MainComponent.h"


#include "static_include_tests.h"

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

    //==============================================================================
    void initialise (const String& commandLine) override
    {
        auto getTestFileDirectory = []()
        {
            auto exec = File::getSpecialLocation(File::SpecialLocationType::currentExecutableFile);
            auto sn = exec.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true);
            return File(sn).getChildFile("test_files");
        };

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
            auto backend = commandLine.fromFirstOccurrenceOf("--backend:", false, false)
                .upToFirstOccurrenceOf(" ", false, false).trim();

            if (commandLine.contains("--backend:"))
            {
                if (backend != "JIT" && backend != "interpreter")
                {
                    setApplicationReturnValue(2);
                    throwErrorAndQuit("Unknown backend: " + backend + ". Use JIT or interpreter.");
                    return;
                }

                snex::jit::Compiler::testBackendOverride = { true, backend == "interpreter" };
            }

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
                        (testId == "parser" && test->getName() == "SNEX diagnostic definition scan"))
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
