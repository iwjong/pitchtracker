# Pitch Tracker

openFrameworks macOS app using MediaPipe (ofxMediaPipePython): pitch tracking and related experiments.

## Setup

1. Addon is in `$(OF_ROOT)/addons/ofxMediaPipePython`. If missing:
   `git clone https://github.com/design-io/ofxMediaPipePython.git` into your OF `addons/` folder.
2. Install MediaPipe (conda + pip): from the addon folder run `./InstallMediaPipe.sh`.
3. For Xcode: open this folder in OF Project Generator, select **pitchtracker**, add ofxMediaPipePython, then Update.

## Build & run

- **make** — Release build. Then either:
  - **make RunRelease** — copies addon dylibs into the app bundle and runs the app (recommended), or
  - **make fix-app-bundle** then double-click **bin/pitchtracker.app** (needed so the app finds `libpython3.11.dylib` inside the bundle).
- **make Debug** — Debug build (then run from Xcode or open `bin/pitchtracker_debug.app`)
- **Xcode** — Open `pitchtracker.xcodeproj` (after Project Generator update)

## Requirements

- openFrameworks 0.12.x
- macOS 11.5+
- ofxMediaPipePython addon (Python 3.11, MediaPipe via conda)
