// Included only by the compiler's CLI unity translation unit.
namespace snex::cli::project
{
static const char* const mainSource = R"snex(#include <iostream>
#include <JuceHeader.h>
#include <hi_snex/snex_cli/snex_Cli.cpp>
#include "EmbeddedData.h"

namespace snex2cpp
{
std::unique_ptr<snex::SnexCallableObjectBase::Factory> createFactory();
}

namespace snex
{
std::unique_ptr<SnexCallableObjectBase::Factory> SnexCallableObjectBase::Holder::getSnexCallableObjectFactory()
{
	return snex2cpp::createFactory();
}
}

int main(int argc, char** argv)
{
	juce::StringArray args;
	for (int i = 1; i < argc; ++i)
		args.add(juce::String::fromUTF8(argv[i]));
	const auto result = snex::cli::perform(args);
	std::cout << result.consoleOutput;
	std::cerr << result.errorOutput;
	if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
	{
		mm->runDispatchLoopUntil(30);
		mm->stopDispatchLoop();
		juce::MessageManager::deleteInstance();
	}
	return result.exitCode;
}
)snex";

// Derived from tools/snex_compiler/snex_compiler.jucer. Populate repeated paths and project-specific
// attributes through the XML writer rather than interpolating potentially unescaped filesystem names.
static const char* const projectXml = R"snex(<JUCERPROJECT id="SnRun1" projectType="consoleapp"
 cppLanguageStandard="17" displaySplashScreen="0" reportAppUsage="0" version="4.9.7"
 includeBinaryInAppConfig="1" jucerFormatVersion="1" defines="HI_RUN_UNIT_TESTS=0&#10;SNEX_CLI_EMBEDDED=1">
 <MAINGROUP id="SnMain">
  <GROUP id="SnSrc1" name="Source">
   <FILE id="SnEntr" name="Main.cpp" compile="1" resource="0" file="Source/Main.cpp"/>
   <FILE id="SnData" name="EmbeddedData.h" compile="0" resource="0" file="Source/EmbeddedData.h"/>
   <FILE id="SnObjs" name="snex_objects.cpp" compile="1" resource="0" file="Source/snex_objects.cpp"/>
  </GROUP>
 </MAINGROUP>
 <EXPORTFORMATS>
  <XCODE_MAC targetFolder="Builds/MacOSX" xcodeValidArchs="arm64"
   extraCompilerFlags="-Wno-reorder -Wno-inconsistent-missing-override -faligned-allocation -Wno-switch -ffp-contract=off">
   <CONFIGURATIONS>
    <CONFIGURATION isDebug="1" name="Debug" osxArchitecture="Native" macOSDeploymentTarget="10.15"
     osxCompatibility="10.15 SDK"/>
    <CONFIGURATION isDebug="0" name="Release" osxArchitecture="Native"/>
   </CONFIGURATIONS>
  </XCODE_MAC>
  <LINUX_MAKE targetFolder="Builds/LinuxMakefile">
   <CONFIGURATIONS>
    <CONFIGURATION name="Debug" isDebug="1" optimisation="1" linkTimeOptimisation="0"/>
    <CONFIGURATION name="Release" isDebug="0" optimisation="3" linkTimeOptimisation="1"/>
   </CONFIGURATIONS>
  </LINUX_MAKE>
  <VS2026 extraCompilerFlags="/bigobj /utf-8 /wd4100 /wd4661 /wd4456 /wd4244 /wd4457 /wd4458 /wd4127">
   <CONFIGURATIONS>
    <CONFIGURATION name="Debug" isDebug="1"/>
    <CONFIGURATION name="Release" isDebug="0"/>
   </CONFIGURATIONS>
  </VS2026>
 </EXPORTFORMATS>
 <MODULES/>
 <JUCEOPTIONS JUCE_LOAD_CURL_SYMBOLS_LAZILY="0" HI_EXPORT_DSP_LIBRARY="0" HISE_INCLUDE_RLOTTIE="0"
  SNEX_STANDALONE_PLAYGROUND="0" HISE_INCLUDE_SNEX="1" HISE_INCLUDE_RT_NEURAL="0"
  HISE_INCLUDE_SNOB="1" HISE_NO_GUI_TOOLS="1" HISE_INCLUDE_DIAGNOSTIC_TOOLS="1"
  HISE_INCLUDE_SCRIPTNODE_METADATA="1" HISE_INCLUDE_GRAPH_PREPROCESSOR="1"
  HISE_INCLUDE_SCRIPTNODE_DATABASE="0" JUCE_WASAPI="0" JUCE_DIRECTSOUND="0" JUCE_ALSA="0"
  JUCE_USE_ANDROID_OBOE="0" JUCE_USE_FLAC="1" JUCE_USE_OGGVORBIS="0" JUCE_USE_CURL="0"
  JUCE_USE_DIRECTWRITE="0" JUCE_WEB_BROWSER="0"/>
</JUCERPROJECT>)snex";

struct Settings
{
	File root, projucer;
	String name, config, vs = "2026";
	bool ipp = false;

	void load(const String& overrideRoot)
	{
#if JUCE_LINUX
		auto home = File::getSpecialLocation(File::userHomeDirectory).getChildFile(".hise");
#else
		auto home = File::getSpecialLocation(File::userApplicationDataDirectory);
#if JUCE_MAC
		home = home.getChildFile("Application Support");
#endif
		home = home.getChildFile("HISE");
#endif
		auto xml = XmlDocument::parse(home.getChildFile("compilerSettings.xml"));
		auto read = [&](const String& key) -> String
		{
			if (xml != nullptr)
				if (auto* setting = xml->getChildByName(key))
					return setting->getStringAttribute("value");
			return {};
		};
		const auto path = overrideRoot.isEmpty() ? read("HisePath") : overrideRoot;
		if (!File::isAbsolutePath(path))
			throw UriError::fail("Set an absolute --hise-path or configure HisePath in compilerSettings.xml");
		root = File(path);
		if (!root.getChildFile("hi_snex/snex_cli/snex_Cli.cpp").existsAsFile() ||
		    !root.getChildFile("JUCE/modules/juce_core/juce_core.h").existsAsFile())
			throw UriError::fail("Invalid HISE source root: " + path);
		const auto setting = read("UseIPP");
		ipp = setting.equalsIgnoreCase("Yes") || setting.equalsIgnoreCase("true") || setting == "1";
		const auto version = read("VisualStudioVersion");
		if (version.endsWith("2022"))
			vs = "2022";
#if JUCE_WINDOWS
		else if (version.isNotEmpty() && !version.endsWith("2026"))
			throw UriError::fail("Unsupported VisualStudioVersion: " + version);
#endif
#if JUCE_WINDOWS
		projucer = root.getChildFile("JUCE/Projucer/Projucer.exe");
#elif JUCE_MAC
		projucer = root.getChildFile("JUCE/Projucer/Projucer.app/Contents/MacOS/Projucer");
#else
		projucer = root.getChildFile("JUCE/Projucer/Projucer");
#endif
		if (!projucer.existsAsFile())
			throw UriError::fail("Missing Projucer: " + projucer.getFullPathName());
	}

	String makeProject() const
	{
		auto xml = XmlDocument::parse(String(projectXml));
		xml->setAttribute("name", name);
		xml->setAttribute("bundleIdentifier", "com.hise." + name);
		auto* main = xml->getChildByName("MAINGROUP");
		main->setAttribute("name", name);
		int index = 0;
		for (auto file : { "infoError.png", "infoInfo.png", "infoQuestion.png", "infoWarning.png", "logo_mini.png",
		                   "logo_new.png", "oxygen.bold.ttf", "oxygen.mono.regular.otf", "oxygen.regular.ttf" })
		{
			auto* image = main->createNewChildElement("FILE");
			image->setAttribute("id", "SnImg" + String(index++));
			image->setAttribute("name", file);
			image->setAttribute("compile", 0);
			image->setAttribute("resource", 1);
			image->setAttribute("file", root.getChildFile("hi_core/hi_images").getChildFile(file).getFullPathName());
		}
		auto* formats = xml->getChildByName("EXPORTFORMATS");
		auto* visual = formats->getChildByName("VS2026");
		visual->setTagName("VS" + vs);
		visual->setAttribute("toolset", vs == "2026" ? "v145" : "v143");
		visual->setAttribute("targetFolder", "Builds/VisualStudio" + vs);
		if (ipp)
			visual->setAttribute("IPP1ALibrary", "Static_Library");
		else
			visual->setAttribute("extraDefs", "USE_IPP=0");
		const StringArray modules { "hi_dsp_library", "hi_lac", "hi_rlottie", "hi_snex", "hi_tools", "hi_zstd",
			"juce_audio_basics", "juce_audio_devices", "juce_audio_formats", "juce_audio_processors", "juce_core",
			"juce_cryptography", "juce_data_structures", "juce_dsp", "juce_events", "juce_graphics", "juce_gui_basics",
			"juce_gui_extra", "juce_opengl", "juce_product_unlocking", "melatonin_blur" };
		for (const auto& id : modules)
		{
			auto* m = xml->getChildByName("MODULES")->createNewChildElement("MODULE");
			m->setAttribute("id", id);
			m->setAttribute("showAllCode", 1);
			m->setAttribute("useLocalCopy", 0);
			m->setAttribute("useGlobalPath", 0);
		}
		for (auto* format : formats->getChildIterator())
		{
			for (auto* c : format->getChildByName("CONFIGURATIONS")->getChildIterator())
				c->setAttribute("targetName", name);
			auto* paths = format->createNewChildElement("MODULEPATHS");
			for (const auto& id : modules)
			{
				auto* path = paths->createNewChildElement("MODULEPATH");
				path->setAttribute("id", id);
				path->setAttribute("path", (id.startsWith("juce_") ? root.getChildFile("JUCE/modules") : root).getFullPathName());
			}
		}
		return xml->toString();
	}

#if JUCE_WINDOWS
	const String scriptName = "build.bat";
	String script() const
	{
		String s = R"bat(@echo off
setlocal DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
set "PreferredToolArchitecture=x64"
set "VisualStudioVersion=@VS@"
if not defined SNEX_PROJUCER set "SNEX_PROJUCER=@PROJUCER@"
rem Projucer may normalize its input. Keep the export manifest valid for the next incremental run.
set "original=%TEMP%\snex-%RANDOM%-%RANDOM%.jucer"
if exist "%original%" exit /b 1
copy /y "@NAME@.jucer" "%original%" >nul || exit /b 1
call "%SNEX_PROJUCER%" --resave "@NAME@.jucer"
set "status=%errorlevel%"
fc /b "%original%" "@NAME@.jucer" >nul
if errorlevel 1 copy /y "%original%" "@NAME@.jucer" >nul || exit /b 1
del "%original%"
if not "%status%"=="0" exit /b %status%
if defined SNEX_MSBUILD goto compile
set "installer=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
if not exist "%installer%\vswhere.exe" goto fallback
pushd "%installer%" || exit /b 1
for /f "usebackq delims=" %%i in (`vswhere.exe -latest -products * -version "@RANGE@" -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "SNEX_MSBUILD=%%i"
popd
:fallback
if not defined SNEX_MSBUILD set "SNEX_MSBUILD=MSBuild.exe"
:compile
set "exe=Builds\VisualStudio@YEAR@\x64\@CONFIG@\ConsoleApp\@NAME@.exe"
set "backup=%TEMP%\snex-%RANDOM%-%RANDOM%.exe"
if exist "%backup%" exit /b 1
if exist "%exe%" (
  copy /y "%exe%" "%backup%" >nul || exit /b 1
)
call "%SNEX_MSBUILD%" "Builds\VisualStudio@YEAR@\@NAME@.sln" /p:Configuration=@CONFIG@ /p:Platform=x64 /verbosity:minimal
set "status=%errorlevel%"
if not "%status%"=="0" if exist "%backup%" (
  copy /y "%backup%" "%exe%" >nul || exit /b 1
)
if exist "%backup%" del "%backup%"
exit /b %status%
)bat";
		return s.replace("@NAME@", name).replace("@YEAR@", vs).replace("@CONFIG@", config)
			.replace("@VS@", vs == "2026" ? "18.0" : "17.0")
			.replace("@RANGE@", vs == "2026" ? "[18.0,19.0)" : "[17.0,18.0)")
			.replace("@PROJUCER@", projucer.getFullPathName().replace("%", "%%")).replace("\n", "\r\n");
	}
#else
	const String scriptName = "build.sh";
	String script() const
	{
		String s = R"sh(#!/bin/sh
set -eu
cd "$(dirname "$0")"
projucer='@PROJUCER@'
backup=$(mktemp -d)
trap 'rm -rf "$backup"' EXIT
cp -p '@NAME@.jucer' "$backup/project"
status=0
"${SNEX_PROJUCER:-$projucer}" --resave '@NAME@.jucer' || status=$?
if ! cmp -s "$backup/project" '@NAME@.jucer'; then cp -p "$backup/project" '@NAME@.jucer'; fi
if [ "$status" != 0 ]; then exit "$status"; fi
)sh";
#if JUCE_MAC
		s << R"sh(exe='Builds/MacOSX/build/@CONFIG@/@NAME@'
if [ -f "$exe" ]; then cp -p "$exe" "$backup/runner"; fi
"${SNEX_XCODEBUILD:-xcodebuild}" -project 'Builds/MacOSX/@NAME@.xcodeproj' -target '@NAME@ - ConsoleApp' \
    -configuration '@CONFIG@' "CONFIGURATION_BUILD_DIR=$PWD/Builds/MacOSX/build/@CONFIG@" build || {
    status=$?
    if [ -f "$backup/runner" ]; then cp -p "$backup/runner" "$exe"; fi
    exit "$status"
}
)sh";
#else
		s << "echo \"Makefile: $PWD/Builds/LinuxMakefile/Makefile\"\n";
#endif
		return s.replace("@NAME@", name).replace("@CONFIG@", config)
			.replace("@PROJUCER@", projucer.getFullPathName().replace("'", "'\\''"));
	}
#endif
};
}
