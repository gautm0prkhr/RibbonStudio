# Ribbon Studio 4.3 for Windows x64

Extract the ZIP, launch **dist/RibbonStudio.exe**, and press **Space** to play. To hear a complete example, press **Ctrl+O** and open **examples/Four-Bar-Signal.rib**. Its four bars combine kick, snare, hats, bass and sustained three-note chords. The first three bars share pattern A. Pattern E gives the fourth bar a different chord, drum fill and volume fade. Press **Ctrl+E** to export stereo WAV. You can listen to the supplied **examples/Four-Bar-Signal.wav** before opening the app.

## Edit the song

- **F8** opens the arrangement. Select a placement and use Move, Repeat linked or Remove. **Make independent and edit** commits the order and copies that placement to a free E–H pattern. The copy includes notes, durations, velocities, accents, bar length and volume automation. The editor leaves existing musical material in other slots intact. Ribbon supports eight pattern sources and 32 placements. F1–F4 select A–D, and Shift+F1–F4 select E–H.
- **Tracks > Keys**, then **F7**, opens the piano roll. Blocks mark note onsets, and thin horizontal bars show the following steps of a held note. Add and edit up to four simultaneous pitches per track and step. Adjust length and velocity with the controls below the grid.
- **Edit > Track volume automation** opens a lane for the selected pattern and track. Drag across it, use arrow keys or select a fade. A value of 100% plays at the mixer fader level. At 0% the track is silent. Each step updates held notes as well as new hits. Apply commits one undoable edit. The lane affects live audio, WAV and stem renders. MIDI note exports carry note expression and omit this audio-mix automation.
- **Mixer > Load live master VST3 effect** accepts one installed Windows x64 float32 stereo effect with one audio input bus and one audio output bus. Choose an effect and press Load. Play the song, compare the bypassed signal using the Mixer menu, and export a full mix to print the effect. Full-mix export starts a fresh plugin instance, compensates its declared latency and adds up to two seconds of plugin tail. Individual stem exports omit this master insert. The active module and bypass choice last for the app session. Re-select the effect when you restart Ribbon. The live slot uses the plugin's startup preset and runs inside the app process. A faulty live plugin can interrupt the session. The separate offline sample-processing worker remains available for rendering effects and sampling instruments.
- **Help > Write a feedback note** creates a local text report with build, BPM and audio buffer size. Describe the task, expected behavior and what happened. Choose Save note to keep a copy for sharing.
- **Ctrl+S** saves .rib version 6. Versions 1–5 open with existing musical data preserved. Use a new filename when you need to keep a project usable by an older Ribbon release.

## Render from the command line

From the extracted folder, run the following command to produce the full song and its effects tail. Supply an installed stereo VST3 path as the optional final argument to include it in the mix. The output extension must be .wav. The process returns zero on success. The clipboard, microphone and sound card are unnecessary for rendering.

```bat
dist\RibbonStudio.exe --bounce examples\Four-Bar-Signal.rib MyMix.wav
```

## What ships

15 built-in instrument tracks, a mixer with independent echo and reverb sends, a step sequencer, a polyphonic piano roll, an arrangement editor, track volume automation, microphone sampling, waveform editing, hardware MIDI input/output and controller learn. Audio export supports stereo WAV, track stems and MP3 with a separately installed encoder. You can also export Standard MIDI Files. Floating audio clips, unlimited multitrack recording, per-track live plugin chains, live external instrument hosting, full plugin editor/state recall and ASIO are outside this build's capabilities.

## Earlier features


### Version 4.1

Press **Ctrl+O**, open **examples/First-Light.rib**, then press **Space**. This original song opens with eight pattern placements in song mode. The Keys track contains a plucked sample you can edit or process immediately.

- **Mixer > Mixing console** shows level, pan, echo send, space send, mute and solo for all 15 tracks. Start playback before opening the console to mix while the song plays. After closing it, Ctrl+Z undoes the mixing pass.
- **Samples > Waveform editor** shows the selected track's source waveform. Drag to select a region or enter start and exclusive end frames. Set fades in milliseconds and optionally normalize its peak. Apply keeps the region. Ribbon preserves the source WAV on disk; Ctrl+Z restores the previous project sample.
- **Samples > Process sample with VST 3 effect** renders the selected sample through an x64 module using its startup settings. **Sample a VST 3 instrument** renders a one-second root note plus one second of release. Use the piano roll to sequence the result. Both commands run the plug-in in a separate process and embed the result in the project. Cancel discards the render. Standard Windows modules and x86_64-win bundles are supported. Rendering uses the first audio class, its default main mono or stereo buses and float32 processing. A blank initial patch can yield silence. Effect tails are capped at two seconds and samples at 30 seconds total. Stereo output is folded to mono. These two sample commands use the default patch.
- **Devices > MIDI learn** assigns a hardware CC to a track's volume, pan or effect sends, or the master volume. Select a MIDI input, choose the parameter and move a knob. Move through the current value to take control. Each binding includes its incoming MIDI channel and stays on its assigned track when you select another. Bindings save with the project.
- Sustained notes now respond to mixer levels and pan. Ribbon caches stereo pan coefficients and the window backing bitmap. Version 4.1 used v5 encoding with optional MIDI mapping records.

**First listening session.** Try varying pattern B, trimming the Keys sample, soloing the part and exporting a WAV. For feedback, record which step you tried, what you expected, what you heard or saw and the shortest way to repeat it. Include the plug-in name and audio buffer size for playback issues. No telemetry is collected by this workflow.

**Third-party notice.** The worker uses Steinberg's generated C interface, header revision 19e15c4d717be15587d03d7e39bbc6f8f336e4ed from https://github.com/steinbergmedia/vst3_c_api . Redistribution terms are included in vendor/vst3/LICENSE.txt and the installed Third-Party-Notice.txt. Third-party instruments and effects are installed separately.

## Make a beat

1. Choose an instrument in **Tracks**. Click or drag on the grid to paint steps. Alt-click accents a hit. F6 changes the visible bank while both banks play. Use **Create → Melody** for a scale-aware starting phrase, or the Groove button for a rhythm.
2. Select a melodic track and press **F7**. The piano roll supports a root plus three additional notes per step. Set velocity (1–127), length (1–32 sixteenth notes), and snap. Click a pitch to add or remove it. Use arrow keys to select an existing note and **Apply to note** to change its velocity or length. **Quantize track** moves onsets onto free snap positions and preserves notes when positions collide. The octave buttons cover the register above and below the instrument root. The grid uses sixteenth notes as its finest resolution.
3. Use **F1–F4** for patterns and **F8** for the arrangement. Enter a sequence such as “A A B A C B D D” to repeat or reorder patterns (32 placements maximum). Editing B changes every occurrence of B. **Tab** switches between song and pattern playback. **Edit → Time signature** supports 2/4, 3/4 and 4/4; tempo counts quarter notes. Steps outside a shortened pattern stay in the project. Set swing in the transport.
4. Adjust per-track volume, pan, tone and decay in the main inspector. **Mixer → Selected track sends and drive** sets channel drive and separate echo/reverb sends. Use **Mixer → Master effects** to adjust the returns, filter, saturation and output volume. The native processing order is fixed.
5. Use **Samples → Browse WAV** to replace the selected track's synth. PCM 8/16/24/32-bit and IEEE float32 WAV, mono/stereo, 8–192 kHz, up to 30 seconds are supported. Stereo imports become mono samples for the track panner. Save/load **.ribkit** files to reuse samples and sound settings across songs. Imported audio is embedded in kit and project files.
6. **Reverse** changes playback direction. **Fit sample to one bar** changes pitch and speed together. **Warp to one bar** generates a new pitch-preserving sample using overlap-add; its target is the current tempo and meter at the time of the edit. Undo restores the source. Warp works best on short rhythmic loops, with ratios from 0.25× to 4× and sufficient audio for overlapping windows.
7. **F9** records from the default Windows microphone to a WAV file you choose. Press F9 again to finish, or let it stop after 30 seconds. The saved take loads onto the track that was selected when recording began. Enable desktop microphone access in Windows settings if needed.
8. **Devices** selects a Windows MIDI input and sequence/thru output. Incoming notes audition the selected track. Arm **Record MIDI steps**, then play the transport to capture notes and velocities on the nearest sixteenth. Input note-off releases live melodic notes; recorded events use step gates. Song playback sends sequenced notes to the selected output. Use a separate output or disable hardware echo when wiring MIDI thru. **Project → Export MIDI file** writes a type-0 MIDI file with tempo, meter, swing timing and velocity. MIDI export contains notes rather than rendered synth sounds.
9. **Ctrl+S / Ctrl+O** save/open projects. **Ctrl+Z / Ctrl+Y** undo/redo edits, **Ctrl+C / Ctrl+V** copy/paste patterns, **M / S** mute/solo, and **Esc** stops playback. Recovery snapshots run once per minute after interaction and go to the current user's LocalAppData Ribbon Studio folder. **Project → Recover autosave** opens the latest completed snapshot. A regular Save As gives a project its own durable filename.
10. **Ctrl+E** renders a stereo 16-bit, 44.1 kHz WAV. Song mode renders the arrangement once; pattern mode renders four repeats. Both include a two-second effects tail. **Project → Export track stems** writes 15 aligned WAVs in a new folder. They are solo renders with sends and master processing; nonlinear master processing can make their sum differ from the full mix. **Export MP3** asks for a separately installed Windows ffmpeg.exe with libmp3lame support and writes 192 kb/s audio. No encoder is needed for WAV, stems or MIDI.

## Audio setup and scope

WinMM starts with three 512-frame buffers. Choose a named WinMM device or **Devices → Audio output → WASAPI shared** for the default Windows playback endpoint. Try 256 frames for playing pads; use 512 or 1024 if the device drops audio. The setting requests a buffer size; actual latency depends on the driver and Windows audio engine. Hardware MIDI scheduling is best effort. Audio device choices are session-local. A sample workstation is the target for this version. Per-track live plug-in chains, ASIO, unrestricted multitrack recording and a free-position audio-clip timeline remain future work.

## Source and architecture

The project remains C++17 with Win32/GDI rendering and Win32 resource dialogs. Live playback and offline export call the same step trigger and synth/mixer renderer. Sample decoding, time stretching, autosave and audio export run on workers. A bounded single-producer queue keeps MIDI driver output calls off the render worker. Legacy audio synchronization still uses the existing critical section. Real-time performance and screen scaling require qualification on actual Windows machines.

The .rib v5 writer uses temporary-file replacement and adds track effects, meter, arrangement, per-note expression and embedded sample PCM. Older v1–v4 files load with defaults; save to a separate filename if you want to keep using an earlier Ribbon release.

### Changed and added files relative to 3.0

| File | Purpose |
|---|---|
| ribbon.cpp | Integrates the transport, synth voices, sample rendering, mixer sends, UI, devices, saves and exports |
| studio_tools.inl | Studio menus, mixer dialogs and meter-aware melody generation |
| ribbon.rc, ribbon.manifest, RibbonSetup.iss | Native editors and release metadata |
| build.bat | Windows build and WASAPI library linkage |
| README.md, README.txt | Release and usage notes |
| arrangement.h, editors.inl | Pattern arrangement and piano-roll editing |
| beat_core.h, warp.h | Timing, quantization, drive, WAV decoding and pitch-preserving sample fitting |
| producer.inl, exchange.inl | Recording, sample/kit management, device controls, recovery and file exchange |
| wasapi.inl, hardware_midi.inl | Shared-mode audio backend and sequenced hardware MIDI |
| midi_file.h, session_io.inl, bounce.inl | MIDI encoding, project extensions and background render delivery |
| tests/test_core.cpp, tests/test_session.py | Portable logic tests and integration checks using the production codec and renderer |

### Build, install and test

Run **build.bat** from the extracted folder with MinGW-w64 g++ and windres on PATH, or use Visual Studio C++ Build Tools with the Windows SDK. If Inno Setup 6 is installed, the script also builds dist/RibbonStudioSetup.exe. To install the bundled executable for the current user with shortcuts and .rib association, run Install-Ribbon-Portable.ps1. The ZIP includes the portable executable and installer sources.

With MinGW-w64 on PATH, run these commands from the project folder. The second test also uses Python 3.

```bat
g++ -std=c++17 -O2 tests\test_core.cpp -o core-test.exe
core-test.exe
python tests\test_session.py
```

Version 4.1 was built on Windows x64. Run **python tests/test_windows.py** from the source folder for the native UI smoke test. To exercise an installed effect in that test, set the environment variable RIBBON_TEST_VST to its displayed filename. The test uses a temporary recovery directory and the included demo project.

Verified on the build machine: native mixing console, trim, project data, MIDI mapping messages, VST 3 dialog, OTT offline effect rendering and Dexed instrument sampling. Physical MIDI controllers, microphone capture, ASIO performance and the installer were not qualified in this release.
