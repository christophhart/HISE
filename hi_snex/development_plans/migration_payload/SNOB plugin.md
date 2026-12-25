# SNOB plugin

A VST / AU / AAX plugin that just loads a .snob file and creates a generic UI for quick prototyping.
The goal is to make this a AI-powered prototyping bench. From a single prompt:

```text
Read hise.dev/snob.md and build me a synthesiser plugin that recreates the provided sound "C4.wav" with a synthesiser. I need these parameters to be editable:

- cutoff frequency
- reverb size
- velocity curve
```

The AI then heads off, reads the provided MD guideline, downloads the latest release of the SNOB plugin which contains only the snex_compiler and the plugin and creates a self-contained SNOB file using the scriptnode DSL and SNEX code. No C++ compiler necessary, nothing. It uses the snex_compiler to completely develop & verify the DSP algorithm using a CLI-focussed test harness that the agent is native in (eg. Python or whatever). When it's done, it just compiles it to a .SNOB file and presents the user:

```text
I've compiled a SNOB file that recreates the sound you provided. Please load the SNOB player into a DAW and drop the file "C4.snob" to use it.
```

This also acts as entry point for developers into the HISE ecosystem: If you want to turn that SNOB into a real plugin that you might want to sell, just install HISE, load the SNOB in there, create your interface using HiseScript & done!

Advantages over "native" C++ plugin development:

- faster iteration cycle: download the prebuilt release that contains the compiler & the plugin, read the agent instructions and let's go.
- guard rails & ready-to-use building blocks. The snex_compiler is narrowly scoped to create DSP code that cannot crash or allocate.
- codesigning is solved. Compiling a plugin is one thing. Making sure it loads across OS etc. is another. The presigned plugin executables can run on any system.
- CLI-friendly test harness. The DSP algorithm can be developed completely on the CLI without touching live audio processing until it's ready. No need to spawn a plugin host and load it in there.

# Brainstorm:

- what should the guidelines contain? Ideally I want to strike a good balance to leave the user the freedom of picking an agentic workflow but offer enough rules & instructions to not get stuck with the system. There is an axis, one the one side is a complete MCP server with a predefined test harness & a virtual Python environment (or whatever), on the other hand a loose markdown file with a few instructions on how to setup the snex_compiler and then how to query it for information. The optimal solution is somewhere in between.
- Should the plugin use the full HISE codebase with a different frontend editor or a minimal runtime derived from juce::AudioProcessor directly? I'd say the former: use the `hise::raw` namespace to populate the module tree with either a HardcodedSynth (VSTi) or a HardcodedMasterEffect (VST), then load that SNOB from memory - this gets us voice handling etc. for free. We can also reuse the preset system to load different settings and use the HISE plugin parameter system to register all SNOB parameters as plugin parameter (or setup a fixed number that is then assigned on SNOB load if we want to avoid resizing the plugin parameter list after initialisation which avoids a few DAW host glitches).
- how can we teach the AI to reuse as much as possible: for generic building blocks there should be plenty of usable modules in the scriptnode library. I'd love to avoid that the AI bypasses that system and just reimplements everything from scratch within SNEX (unless the user asks for a specialised custom behaviour).
- How much effort do we put in the generic interface? I'd say we respect all the parameter's visual clues (name, group, page) and display external data editors for the publicly defined ones, but how far do we go with layout? My gut feeling is that we should avoid creating a mini HISE and try to get by without an additional metadata for UI position etc, but I'd also like to avoid that the interface looks too weird.