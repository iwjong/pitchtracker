# Pitch Tracker

openFrameworks app (folder `mp-001`) for experimenting with MediaPipe on macOS (ofxMediaPipePython).

## Setup

1. Addon is in `$(OF_ROOT)/addons/ofxMediaPipePython`. If missing:
   `git clone https://github.com/design-io/ofxMediaPipePython.git` into your OF `addons/` folder.
2. Install MediaPipe (conda + pip): from the addon folder run `./InstallMediaPipe.sh`.
3. For Xcode: open the project in OF Project Generator, select mp-001, add ofxMediaPipePython, then Update.

## Build & run

- **make** — Release build. Then either:
  - **make RunRelease** — copies addon dylibs into the app bundle and runs the app (recommended), or
  - **make fix-app-bundle** then double-click **bin/mp-001.app** (needed so the app finds `libpython3.11.dylib` inside the bundle).
- **make Debug** — Debug build (then run from Xcode or `bin/mp-001_debug.app`)
- **Xcode** — Open `mp-001.xcodeproj` (after Project Generator update)

## Requirements

- openFrameworks 0.12.x
- macOS 11.5+
- ofxMediaPipePython addon (Python 3.11, MediaPipe via conda)
