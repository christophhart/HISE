"""Build a temporary Debug CLI without migrated API docs. Never publish it to Zed."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import buildandtest
import test_lsp


def build_stripped(folder):
    command, executable = buildandtest.debug_build()
    output = folder / "bin"
    objects = folder / "obj"
    define = "-DHISE_INCLUDE_SNEX_API_DOCS=0 -DHISE_INCLUDE_SCRIPTNODE_DOCS=0"
    env = os.environ.copy()
    if sys.platform == "win32":
        command.extend([f"/p:OutDir={output}\\", f"/p:IntDir={objects}\\"])
        env["_CL_"] = (env.get("_CL_", "") + " " + define).strip()
    else:
        command = [arg for arg in command if not arg.startswith("CONFIGURATION_BUILD_DIR=")]
        command.extend([f"CONFIGURATION_BUILD_DIR={output}", f"OBJROOT={objects}",
                        f"OTHER_CPLUSPLUSFLAGS=$(inherited) {define}"])
    subprocess.run(command, cwd=buildandtest.COMPILER, env=env, check=True)
    return output / executable.name


def check_stripped(executable):
    # Select only the non-documentation checks from the shared protocol harness.
    class Stripped(test_lsp.Lifecycle):
        @classmethod
        def setUpClass(cls):
            cls.executable = executable

        def test_no_catalogue(self):
            path = executable.parent / "unexpected.json"
            result = subprocess.run([executable, "--export-api", path], capture_output=True, timeout=test_lsp.TIMEOUT)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(path.exists())
            image = executable.read_bytes()
            for marker in ("--export-api", "SNEX API (preview)", "Accesses the current voice.",
                           "High-frequency absorption in the reverb tail.", "Applies the JUCE reverb without mixing",
                           "Distributes fade coefficients across multiple outputs", "Starts a scriptnode graph block",
                           "Reads the pending modulation value and clears the change flag.",
                           "The host passes `PrepareSpecs`", "Match a note-off to its note-on by ID",
                           "Smooth a `float` parameter", "Use this double-precision linear ramp",
                           "A successful lock does not guarantee", "Get a frame iterator from",
                           "An oscillator receives a mono output buffer", "View the same block through",
                           "Use `ProcessDataDyn` in `process()`", "Use `ProcessData` in `process()`",
                           "A fixed array that stores its elements inline", "A borrowed view of contiguous elements",
                           "An owning array. Declare it as a member", "All member defaults must be zero",
                           "Never call this on the audio thread, even", "Set nonzero values after `setSize()`",
                           "The FFT wrapper passes the current frame", "The host supplies a resource through",
                           "The channels borrow the resource's audio", "not a stereo mixdown",
                           "Read both channels at one position", "Optimized implementation using ",
                           "Fill the block with a linear ramp", "Include both endpoints of the fade",
                           "Steps are multiples of", "Convert bipolar audio to unipolar modulation",
                           "Round to the nearest integer using float precision", "Use a wrapped integer index",
                           "Only present when `IndexType`", "Use four neighbouring samples for cubic Hermite",
                           "Radians in half a cycle", "Channel count configured at compile time",
                           "One borrowed sample block per configured channel", "Bind a reference to a host callback",
                           "The host supplies this opaque table", "Iterating over a processing block yields",
                           "Zero-based host slot to forward.", "Drive several targets from one control.",
                           "Bind controls in the constructor: parameter slots", "Apply custom settings when the node",
                           "Modify incoming audio in the frequency domain", "Advances the cursor without resizing.",
                           "Use this range when a parameter already receives normalised values"):
                for encoding in ("ascii", "utf-16le"):
                    self.assertTrue(marker.encode(encoding) not in image, marker)

        def test_native_calls(self):
            self.start_documents()
            uri = "untitled:stripped-registration"
            source = """#include <fx>
#include <parameter>
#include <data>
#include <sample_analysis>
parameter::empty unusedControl;
data::external::table<0> slot;
void advance(AnalysisWriter<float, 0, 0>& writer)
{
    writer.flushElements();
}
fx::reverb verb;
void applyReverb(ProcessData<2>& data)
{
    verb.setDamping(0.5);
    verb.process(data.as<ProcessData<1>>());
    verb.process(data);
}
ModValue mod;
PolyData<float, 2> voices;
span<float, 4> buffer;
dyn<float> view;
heap<float> scratch;
void prepare(PrepareSpecs specs)
{
    scratch.makeCopyOf(buffer);
    scratch.setSize(specs.blockSize);
}
sfloat gain;
sdouble frequency;
void process(ProcessDataDyn& data)
{
    if (data.getNumChannels() == 2)
    {
        auto& stereo = data.as<ProcessData<2>>();
        auto frame = stereo.toFrameData();
        while (frame.next())
            frame[1] = frame[0];
    }
}
using Phase = index::normalised<float, index::wrapped<0>>;
float readTable(block& table, float phase)
{
    if (table.size() == 0)
        return 0.0f;
    index::lerp<Phase> i;
    i = phase;
    return table[i];
}
int loopLength()
{
    index::unscaled<double, index::looped<8>> i;
    i.setLoopRange(2, 6);
    return i.length;
}
double cycle(double phase)
{
    return ranges::Identity::to0To1(phase) * 2.0 * Math.PI;
}
void sendCount(ExternalFunction& target, ExternalFunctionMap& callbacks)
{
    target.init(callbacks, 0);
    target.ping(NumChannels);
}
double mapControl(double value)
{
    double shaped = ranges::from0To1Skew(0.0, 100.0, 0.5, value);
    return Math.max(0.0, ranges::to0To1Step(0.0, 100.0, 2.0, shaped));
}
float vectorEnergy(block& data)
{
    Math.vramp(data, 0.0f, 0.25f);
    Math.vwrapphase(data);
    return Math.venergy(data);
}
double binStep(const FFTInfo& info)
{
    return info.getExpectedPhaseAdvance(1) + info.getFrequencyResolution();
}
int selectAudio(ExternalData& audio, const HiseEvent& event)
{
    MonoSample mono;
    StereoSample stereo;
    if (!audio.getMonoSample(mono, event) || mono.isEmpty())
        return 0;
    return audio.getStereoSample(stereo, event);
}
void render(OscProcessData& oscillator)
{
    oscillator.uptime += oscillator.delta;
}
int test(double& output, PrepareSpecs specs, HiseEvent& event, ExternalData& data)
{
    DataReadLock lock(data);
    gain.prepare(specs.sampleRate, 20.0);
    gain.set(1.0f);
    gain.reset();
    if (event.isNoteOn())
        frequency.set(event.getFrequency());
    if (lock.isLocked())
        output = frequency.advance();
    view.referTo(buffer, buffer.size());
    scratch.copyFrom(view);
    scratch.copyTo(buffer);
    index::wrapped<4> index;
    mod.setModValueIfChanged(0.5);
    voices.get() = 0.5f;
    return mod.getChangedValue(output);
}"""
            self.server.send(test_lsp.open_document(uri, 1, source) + test_lsp.save(uri))
            self.assertEqual(self.diagnostics(uri, 1), [])
            self.stop_documents()

    suite = unittest.TestSuite(Stripped(name) for name in ("test_no_catalogue", "test_native_calls",
                                                           "test_polydata_visibility"))
    return unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="snex-stripped-") as temp:
        sys.exit(not check_stripped(build_stripped(Path(temp))))
