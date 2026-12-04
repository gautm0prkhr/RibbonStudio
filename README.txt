RIBBON STUDIO 4.3 | WINDOWS x64

GET PLAYING
1. Right-click the ZIP and choose Extract All. Open the extracted folder.
2. Double-click dist\RibbonStudio.exe. This portable version is ready to use.
3. Press Ctrl+O and choose examples\Four-Bar-Signal.rib. Press Space.
4. Click Keys in the track list and click Piano roll to see the chords.
   Click Arrange to see why the fourth bar has a different ending.
5. Press Ctrl+S and choose a new .rib filename to keep your version.
   Press Ctrl+E to render a WAV you can listen to outside Ribbon.

OPTIONAL INSTALL FOR YOUR WINDOWS ACCOUNT
Open the extracted folder in File Explorer. Right-click its background, choose
Open in Terminal, and use PowerShell for the following command.

  .\Install-Ribbon-Portable.ps1

This copies Ribbon to %LOCALAPPDATA%\Programs\Ribbon Studio, adds Desktop
and Start menu shortcuts, registers .rib projects for this account and
launches Ribbon. Keep the extracted examples and this guide. If Windows
prevents script execution, use the portable executable in step 2.

MAIN WINDOW SHORTCUTS
Space                 Start or stop playback.
Esc                   Close the pitch popup, or stop playback.
Tab                   Switch between the song arrangement and pattern loop.
F1 through F4         Select patterns A through D.
Shift+F1 through F4   Select patterns E through H.
F6 / Tracks button    Switch between instrument banks 1-8 and 9-15.
1 through 8           Select one of the first eight instruments.
F7 / Piano roll       Edit notes, chord pitches, velocity and length.
F8 / Arrange          Edit pattern order, linked repeats and unique endings.
F9                    Choose a WAV destination and start a microphone take.
                      Press F9 again to finish. Maximum take is 30 seconds.
M / S                 Mute or solo the selected track, respectively.
Up / Down             Increase or decrease tempo by 1 BPM. Hold Shift for 5.
Delete                Clear the selected track in this pattern. Ctrl+Z undoes it.
Ctrl+C / Ctrl+V       Copy or paste a whole pattern.
Ctrl+Z                Undo an edit.
Ctrl+Y / Ctrl+Shift+Z Redo an edit.
Ctrl+O / Ctrl+S       Open or save a .rib project.
Ctrl+E                Export stereo WAV. Song mode renders the arrangement
                      once. Pattern mode renders the selected pattern four times.

GRID AND EDITORS
Click an empty cell to add a hit. Drag across cells to paint a rhythm.
Alt-click a hit to change its accent. Right-click a melodic step to choose a
pitch. On a melodic step, drag vertically or roll the wheel to change pitch.
Click a track name to select its controls. M and S beside a name mute and solo.
Drag the tempo or swing value to adjust it. Click the preset name to cycle
song presets; this replaces the working pattern set and mix. Undo restores it.

Piano roll        Click pitches to add/remove notes. Arrow keys move the cursor.
                  Space toggles its note. Apply to note sets velocity and gate.
                  Quantize track moves note starts to the selected snap grid.
Arrange           Select a placement to move, repeat or remove it. Repeating
                  links it to the same pattern. Make independent and edit
                  copies it to a free E-H slot for a variation.
Mixer             Adjust level, pan, echo, reverb, mute and solo per track.
Track automation  Under Edit, choose Track volume automation. Draw a level
                  across the steps or choose a fade, then click Apply.
Create > Melody   Generate a scale-aware phrase on the selected instrument.
Sound Packs       Change the built-in instrument palette.
Samples           Load or record a WAV, trim a region, fade, reverse, normalize
                  or fit it to one bar. Save a kit to reuse sounds elsewhere.
Devices           Choose audio output, buffer size and MIDI input/output.
                  MIDI learn maps a hardware control. Arm Record MIDI steps
                  and play the transport to capture notes.
Mixer > Live VST3 Load one installed stereo master effect, bypass it to compare,
                  or remove it. Full mix exports include the active effect.
                  Re-select it after restarting Ribbon. The Samples menu also
                  renders offline effects and instrument samples.
Project           Recover an autosave, export MIDI notes, aligned track stems
                  or MP3. MP3 asks for a separately installed ffmpeg.exe.
Help              Write and save a local feedback note.

POWERSHELL COMMANDS
Run these in the extracted folder. Quote paths containing spaces.

  .\dist\RibbonStudio.exe
      Launch the studio.

  .\dist\RibbonStudio.exe ".\examples\Four-Bar-Signal.rib"
      Open the demo directly.

  .\dist\RibbonStudio.exe --bounce ".\examples\Four-Bar-Signal.rib" ".\Mix.wav"
      Render a project without opening the window. A successful export
      replaces an existing destination WAV. Use a fresh name for each version.

  .\dist\RibbonStudio.exe --bounce ".\examples\Four-Bar-Signal.rib" ".\Wet.wav" "C:\path\Effect.vst3"
      Render through an installed stereo master effect. Replace the final
      path with the actual module path. Third-party plugins are separate.

  .\build.bat
      Developer command. Rebuild dist\RibbonStudio.exe using MinGW-w64 g++
      and windres on PATH, or Visual Studio C++ Build Tools with Windows SDK.
      Inno Setup 6 optionally builds a setup executable.

NO SOUND?
Select Devices > Audio output and try the default WASAPI shared output.
Check master volume, track mute/solo and whether the selected pattern has
notes. For dropouts, try the 512- or 1024-frame buffer. To check the song
independently of the live device, export it with Ctrl+E.

