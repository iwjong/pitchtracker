# Current System — Hand Tracking Data and Structure

## Application Flow

1. **Setup**: Video grabber 1920×1080; HandTracker (ofxMediaPipe) with max 2 hands, VIDEO mode; DrawFingers on, DrawFingerInfo off.
2. **Update**: Grab frame → mirror Y → `handTracker->process(mVideoPixels)` → texture upload; then `gripResult = analyzeGrip(hands[0])` when at least one hand is tracked.
3. **Draw**: Draw video; in video space draw hand skeleton + fingers; draw finger-tip labels (name, open/closed, tip x,y); draw left-side info panel (FPS, **Grip: &lt;type&gt; (confidence%)**, **On ball: &lt;fingers&gt;** (or "none"), per-hand and per-finger summary).

All hand/finger data used for grip measurement come from `handTracker->getHands()`. Grip logic lives in `src/GripAnalyzer.h` / `GripAnalyzer.cpp` (see [implementation-plan.md](implementation-plan.md)).

---

## Hand and Finger Data (ofx::MediaPipe)

### Hand

- **`handed`**: `Handedness::LEFT` or `RIGHT`.
- **`keypoints`**: 21 landmarks (see indices below). Each keypoint has:
  - **`pos`**: pixel coordinates (in processed image space).
  - **`posN`**: normalized [0,1] (or similar) coordinates.
  - **`posWorld`**: 3D world coordinates in meters (origin at hand center).
- **Palm**:
  - **`palmNormal`**, **`palmPos`**, **`palmUp`**, **`palmSide`**: orientation and center of palm.
- **Fingers**:
  - **`fingers`**: vector of 5 `Finger` objects (Thumb, Index, Middle, Ring, Pinky).
  - **`getFinger(FingerType)`**, **`getFingerTip(FingerType)`**, **`getFingerTipWorld(FingerType)`**.
  - **`getNumFingersOpen()`**, **`isFingerOpen(FingerType)`**.

### Keypoint indices (21 per hand)

| Index | Name |
|-------|------|
| 0 | WRIST |
| 1–4 | THUMB_CMC, THUMB_MCP, THUMB_IP, THUMB_TIP |
| 5–8 | INDEX_FINGER_MCP, PIP, DIP, TIP |
| 9–12 | MIDDLE_FINGER_MCP, PIP, DIP, TIP |
| 13–16 | RING_FINGER_MCP, PIP, DIP, TIP |
| 17–20 | PINKY_MCP, PIP, DIP, PINKY_TIP |

### Finger (per finger)

- **`type`**: FINGER_THUMB, FINGER_INDEX, FINGER_MIDDLE, FINGER_RING, FINGER_PINKY.
- **`keypoints`**: 4 keypoints (e.g. MCP, PIP, DIP, TIP for index/middle/ring/pinky).
- **`getTip()`**: 2D tip position (same as last keypoint `pos`).
- **`getTipWorld()`**: 3D tip position in world space.
- **`closedAmountRad`**, **`anglesRad`**: curvature/angles; **`isOpen(degCutoff)`**: whether finger is open by a degree threshold.
- **`name`**: "Thumb", "Index", "Middle", "Ring", "Pinky".

---

## What the App Currently Uses

- **Info panel**: FPS; **Grip: &lt;type&gt; (confidence%)**; **On ball: Thumb Index …** (or "none") from virtual-ball metrics; per hand: handedness, number of fingers open; per finger: name, open/closed, tip (x, y).
- **Finger-tip labels**: Same text (name, open/closed, tip x,y) drawn at each tip in video space with small scaled font and shadow.

---

## Data Useful for Grip Measurement

- **Tip positions** (2D and 3D): spacing and layout of fingers; used for spread metrics and virtual ball center (centroid of five tips).
- **Open/closed state**: which fingers are curled (e.g. “on the ball”) vs extended.
- **Palm vectors**: orientation of the hand for pitch type (e.g. overhand vs changeup).
- **Wrist**: reference for hand position.
- **Joint angles / curvature**: from `anglesRad` or `closedAmountRad` for finer “finger on ball” heuristics.

GripAnalyzer computes a **virtual ball** (center = tip centroid, radius = `kVirtualBallRadius`) and sets per-finger **on-ball** flags when tip distance to center ≤ radius. All of the above are available from the current Hand/Finger API without modifying the addon.
