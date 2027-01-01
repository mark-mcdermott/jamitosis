# Roadmap

## V1 — Daily practice

1. Prove hosting on both platforms. Build a basic window, select MIDI and audio devices, play one VST3 instrument and close its editor while holding a note.
2. Add serial effects, native editors, bypass, ordering, gain and panic. Verify dry playback and an audible reverb tail with a compatible effect.
3. Save separate dry and wet favorites. Change a knob, restart in resume mode and compare the recalled edit with the unchanged favorite. Repeat in fixed-favorite and empty modes.
4. Test recovery after forced exit, failed plug-in load, missing samples, delayed device power-on, unplug and reconnect, and sleep and wake. Verify no unintended output switch.
5. Test moving a favorite between macOS and Windows and back. Record plug-in versions, missing dependencies and any state differences.

Use a simple synth and a sample-based instrument for recall tests. Track results separately on each OS. These are planned checks, not compatibility claims.

## V1.1 — Background operation

Add opt-in launch at login, menu bar and system tray controls, and configurable window close behavior. Test a fresh login with the interface powered off, then connect it and play without reopening the window. Verify explicit Quit releases audio devices.

## V2 — Compact views and visual rack

Add micro and mini views, optional always-on-top, collapsible devices and groups, visible connections, drag ordering and an optional on-screen keyboard. Switch views while sustaining a note and during a reverb tail. Verify audio continuity and restoration of layout on relaunch.
