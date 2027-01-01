# Jamitosis

A lightweight standalone VST3 host for playing and practicing on macOS and Windows.

Pick a favorite like **Bass Station — P Funk Bass** and play. Add a plate reverb, adjust the mix and save a second favorite. Next time, either sound is one selection away.

**Early development build.** The first release focuses on one instrument, a chain of effects and reliable recall. Recording, sequencing and a timeline are outside its scope.

- [Product specification](docs/product.md) covers playing, saving sounds and startup behavior.
- [Architecture](docs/architecture.md) describes the proposed design and compatibility risks.
- [Roadmap](docs/roadmap.md) defines release milestones and checks.

## Local configuration

No environment variables are currently required. If a setting is introduced, document its name and a safe placeholder in `.env-example`. Keep real values in an ignored local file or a credential store. Never commit credentials, signing material, personal sessions or third-party plug-in binaries.

## Build from source

Install CMake 3.22 or newer, Git and either Xcode on macOS or Visual Studio 2022 with Desktop development with C++ on Windows. CMake fetches JUCE 8.0.6 on first configure.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
```

Open Jamitosis.app or Jamitosis.exe in `build/Jamitosis_artefacts/Release`. Review the JUCE licensing requirements before distributing builds.

## First session

1. In **Audio & MIDI**, select the output and enable your MIDI keyboard. Start with the master low.
2. Choose an instrument. Both menus list VST3 files in standard folders, so choose the correct type. Click a row name to reopen its editor.
3. Dial in a patch, name it and click **Save new**. Add an effect, rename the combination and save again. **Update** overwrites the selected favorite. Switching favorites discards unsaved edits.
4. Choose **Resume last session**, **Empty rack** or a named sound under **On launch**. Quit normally for a final checkpoint. Periodic checkpoints run every 15 seconds.

Select a favorite and click **Delete** to remove it after confirmation. Your live rack stays open. Deleting the startup favorite switches startup to **Resume last session**. To recover a favorite, move its XML file from the local `Deleted` subfolder back to the parent folder while the app is closed.

Local files live in `~/Library/Jamitosis` on macOS or `%APPDATA%\Jamitosis` on Windows. Back up this folder before testing changes. To move a favorite, copy its trusted `sound-*.xml` file while the app is closed. Plug-in versions, sample locations and licenses must be compatible. Only use trusted plug-ins and session files.

## Checks and limits

Run the executable directly with `--check <instrument.vst3> [effect.vst3]` using absolute paths for offline MIDI rendering and state reload. On macOS the executable is inside `Jamitosis.app/Contents/MacOS/`. The `--smoke <instrument.vst3> <effect.vst3>` test opens native editors and checks two favorites and startup in a temporary directory. Close the regular app first.

This build targets stereo instruments and effects. Plug-ins run in-process and can interrupt or crash the host. Large patches may pause the UI. A failed load leaves the previous rack intact. Cross-platform recall, hardware reconnection and sleep recovery need testing on actual setups. See below for background controls.

## V1.1 background controls

Close the rack to keep playing. Click the waveform in the Mac menu bar or right-click it in the Windows system tray. On Windows, left-click restores the window. On Mac, the Dock icon disappears while the rack is hidden.

- **Show Jamitosis** brings back the rack and previously visible plug-in editors.
- **Favorites**, **Master volume**, **Audio & MIDI** and **Panic** are available from the menu. Selecting a favorite replaces the current working sound.
- **Keep running when window closes** is on by default. Turn it off for quit-on-close.
- **Launch at login** is optional and uses macOS 13+ Login Items or the current Windows user's startup registry entry. Place the app in a stable location first. macOS may require approval in System Settings.
- **Start hidden** applies to every launch, independently of launch at login. Choose the startup sound under **On launch** in the rack.
- **Quit Jamitosis** saves the session and releases the audio device. Use this before upgrading or running tests.
