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

## V1.2 mixer

Open **Mixer** from the rack or tray. Closing the console keeps its processing active. Window visibility is a local preference. Save or update a favorite to store its mix. Earlier favorites load with flat EQ and all effects in series. Older builds cannot read newly saved version 2 racks.

- **Insert** runs in rack order. Its fader controls the level feeding subsequent devices. M bypasses that insert, and S isolates selected inserts within the chain.
- **Send / return** taps the signal after all inserts, before the dry channel. Set the effect itself to 100% wet to avoid doubling the dry signal. Send sets the input level, initially −12 dB. The fader controls the return. Dry and return M/S buttons work independently of insert solo.
- **EQ** toggles 80 Hz and 12 kHz shelves and a swept mid (100 Hz to 8 kHz, Q 1). Each band has ±15 dB of adjustment. Double-click knobs or faders to reset. Pan adjusts stereo balance. The fader minimum silences the channel.
- **Master** follows the rack and tray volume. The stereo meters show peak levels and briefly flag clipping. Boosting EQ or summing returns can clip, so leave headroom.

Run the executable with `--check` alone for deterministic offline mixer tests without installed plug-ins.

## V1.3 full rack

Click a device header to fold it or open its channel controls. **Editor** opens the native VST3 window. Drag an effect header within its group to reorder it. Click **Inserts** or **Send returns** to fold a whole group. The cables show the serial chain and the parallel return branch. Change routing in **Mixer**.

The rack and mixer share EQ, balance, send and level settings. Double-click a dial to reset it. Save or update a favorite to keep the fold layout with that sound. **Keys** shows or hides the playable piano independently of the favorite. The piano also displays incoming notes.

The native rack uses an original generated material atlas embedded at build time. No external asset folder is needed at runtime.

## V1.4 mixer and instrument labels

The mixer shares the rack's walnut rails, metal faces and rotary controls. A single return connects directly by cable without a group heading. The mixer still shows routing and wet-mix guidance.

Click **Name** on the instrument to label a patch in the rack and mixer. This label stays with your session and any favorites saved or updated afterward. Clear the field to restore automatic naming. Kontakt may report a generic MIDI program instead of the loaded instrument, so change a manual label when changing patches inside Kontakt.

Close **Audio & MIDI** with its window close button, Escape or Cmd/Ctrl+W. Closing this window leaves audio running.
