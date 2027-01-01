# Proposed architecture

Start with shared C++ and JUCE, built with CMake for macOS and Windows. Validate framework licensing and distribution requirements before committing to a release. Target VST3 first.

## Ownership and audio

The application owns the session. Windows and tray controls observe it and issue commands. Each device has a stable ID independent of its editor. Store device order separately from visual grouping so collapsing a group never changes routing.

The audio engine owns device connections and runs a serial processing chain. Prepare replacements away from the audio callback, switch at a block boundary and retire old instances off the audio thread. Keep file access, scanning, UI work and blocking synchronization out of the callback. Respect each plug-in's thread requirements for creation, editors and state capture.

The plug-in manager discovers installed VST3 classes, caches scan results locally and resolves saved class IDs without relying on absolute paths. Track failed scans and interrupted loads. Offer recovery without loading a suspected plug-in again. In-process hosting still allows a faulty plug-in to crash the app.

## Persistence

Use versioned records with distinct lifetimes.

| Record | Contents |
| --- | --- |
| Favorite | ID, name, ordered devices, VST3 class IDs, opaque state blobs, bypass, gain and optional rack layout |
| Working session | Editable rack copy, source favorite ID and latest successful checkpoint |
| Local preferences | Startup mode and favorite ID, hardware choices, fallback policy, window and login behavior |

Capture state after edits with a short delay, periodically when changes may go unreported, and at clean quit. Write a temporary checkpoint and atomically replace the last good copy only after success. Preserve unresolved devices and offer a safe empty launch after a failed restore. A crash can lose edits since the last checkpoint.

Keep user data outside the source tree. Treat exported states as private because vendor data may contain local paths. Test cross-platform recall with matching plug-in versions in both directions before promising portability. Never bundle third-party binaries or libraries with favorites.
