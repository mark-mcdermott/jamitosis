# Product specification

## Playing a sound

The main selector lists named favorites directly. A player can select a custom patch or an entire instrument and effects chain without first opening a plug-in browser. A new rack starts with one VST3 instrument. MIDI input drives the instrument, then audio passes through each effect in order and through master gain to the selected output.

The first desktop window provides device selection, buffer settings, a plug-in browser, native editor controls, effect ordering and bypass, master volume, MIDI activity and a panic button for stuck notes. Closing an editor leaves the device playing. A simple ordered list is sufficient for v1.

## Saving sounds

- **Save as favorite** captures a named, independent copy of the instrument, effects, their reported states, order, bypass and rack gain. A single instrument is a complete favorite.
- **Update favorite** explicitly replaces the selected snapshot. Editing the live sound or quitting never silently changes a favorite.
- **Resume last session** restores the working copy, including unsaved changes that the plug-ins reported. Save the working copy before switching away if changes should survive selecting another sound.
- **Start with favorite** loads a fresh copy each launch. **Empty rack** opens without loading a plug-in.

Keep startup policy, audio and MIDI devices, buffer size, window placement and output fallback preferences on each computer. Allow the player to choose whether to remember device settings and window position. Favorites can travel separately. Matching plug-ins, licenses and accessible sample libraries may be required.

## Unavailable devices

Default to silence when the selected output is missing. Offer an explicit preference for fallback. Show what is missing, retry when devices return and let the player choose a replacement. Preserve unavailable plug-in states so opening a rack on another machine cannot silently erase a sound.

## Later views

All views operate on one live rack. Changing views should preserve held notes and reverb tails.

| View | Controls |
| --- | --- |
| Background | macOS menu bar or Windows system tray with favorites, volume, restore and quit |
| Micro | Floating icon, MIDI activity, scroll volume, favorites menu and double-click to expand |
| Mini | Sound selector, previous and next favorite, volume, effects bypass and MIDI activity |
| Full | Expandable devices and groups, visible signal flow, draggable effect order and optional piano keyboard |

Offer always-on-top for compact views. Remember view and position locally and rack expansion with the sound. Support optional launch at user login and a choice between quitting and continuing in the background when the window closes. Always provide an explicit Quit action.
