# Implementation Plan — Baseball Grip Measurement

## Phase 1: Grip feature skeleton and metrics — **Done**

Implemented: `src/GripAnalyzer.h`, `src/GripAnalyzer.cpp`; integration in `ofApp` (update + draw). Left info panel shows "Grip: &lt;type&gt; (&lt;confidence&gt;%)". First hand in the list is used for analysis.

### 1.1 Add a grip module

- Create a small **grip** component (e.g. `src/GripAnalyzer.h` / `GripAnalyzer.cpp` or a `grip/` folder) so grip logic stays separate from `ofApp`.
- Responsibilities:
  - **Input**: One `Hand` (or selected hand) from the tracker.
  - **Output**: Grip type (enum or string), optional confidence, and optional metrics (finger spread, etc.).

### 1.2 Compute grip-relevant metrics

Using only current hand/finger data:

- **Finger tip positions**: Collect 2D and 3D tips for all five fingers from `hand->getFinger(ft)->getTip()` and `getTipWorld()`.
- **Finger spread**: Distances between adjacent tips (index–middle, middle–ring, ring–pinky); optionally thumb–index.
- **Finger open/closed**: Use `hand->isFingerOpen(ft)` for each finger.
- **Palm orientation**: Use `hand->palmNormal`, `palmUp` (and optionally wrist) to classify overhand vs other orientations if needed later.

No ball detection in this phase.

### 1.3 Define grip types and simple rules

- Define an enum or set of strings for supported grips (e.g. `FourSeam`, `TwoSeam`, `Changeup`, `Unknown`).
- Implement a **rule-based classifier** (if-then or threshold rules) that maps the metrics above to a grip type. Example:
  - e.g. “Index and middle spread wide, ring and pinky more closed” → four-seam candidate.
- Return a **single label + confidence** per frame (confidence can be 0–1 or “low/medium/high” for now).

### 1.4 Integrate into the app

- In `ofApp::update()` (or after tracker update): run the grip analyzer on the selected hand and store the result (e.g. in `ofApp` or a dedicated state struct).
- In `ofApp::draw()`: display the current grip type (and optionally confidence) on screen using the existing text style (small font, shadow, no panel).
- Optionally: only show grip when at least one hand is tracked and, if both hands are present, choose one (e.g. right hand for right-handed grip).

### 1.5 Docs and constants

- Add a short section in `docs/current-system.md` or `requirements.md` describing the chosen grip types and where thresholds live (file/line or constant names).
- Keep `docs/implementation-plan.md` updated as phases are completed.

---

## Phase 2: Stability and tuning — **Done** (smoothing + hand preference)

- **Temporal smoothing**: Implemented in `ofApp`. Raw grip is computed each frame; the **displayed** grip updates only after the same type is seen for **5 consecutive frames** (`kGripStableFrames` in `ofApp::update()`). State: `displayedGripResult`, `gripStableType`, `gripStableCount`. When no hand is tracked, displayed grip resets to Unknown.
- **Right-hand preference**: When multiple hands are visible, the hand used for grip analysis is the first with `handed == RIGHT`; otherwise the first hand in the list. Throwing-hand preference for right-handed users.
- **Tune thresholds**: Still to do with real grip poses; adjust `kSpreadWide`, `kSpreadMedium`, `kSpreadNarrow` in `GripAnalyzer.cpp` and document.
- **Calibration** (optional, future): Store a “neutral” or “reference” hand pose to normalize spread per user.

---

## Phase 3: Virtual ball + finger-on-ball — **Done**

- **Virtual ball**: Implemented in `GripAnalyzer.cpp`. Center = centroid of the five finger tips in world space. Radius = `kVirtualBallRadius` (0.032 m, ~baseball size).
- **Finger-on-ball**: For each finger, `*OnBall` in `GripMetrics` is true when tip distance to virtual ball center ≤ `kVirtualBallRadius`. Exposed as `thumbOnBall`, `indexOnBall`, `middleOnBall`, `ringOnBall`, `pinkyOnBall`.
- **UI**: Left info panel shows "On ball: Thumb Index Middle …" (or "none") from `displayedGripResult.metrics`.
- Seam orientation / real ball detection not implemented; not required for current classifier.

---

## File and code layout (suggestion)

```
src/
  ofApp.cpp / ofApp.h     # existing; call GripAnalyzer and show result
  GripAnalyzer.h          # grip types, analyze(hand) -> GripResult
  GripAnalyzer.cpp        # metrics + rule-based classification
docs/
  README.md
  requirements.md
  current-system.md
  implementation-plan.md
```

`GripResult` is a struct: `type` (GripType enum), `confidence` (float), and `metrics` (spread distances, virtual ball center, per-finger on-ball flags) for display and tuning.

---

## Grip types and thresholds

- **Grip types**: `Unknown`, `FourSeam`, `TwoSeam`, `Changeup`, `Curve` (see `GripAnalyzer.h`). Curve: index and middle open with medium spread, ring closed.
- **Metrics**: World-space tip-to-tip distances (index–middle, middle–ring, ring–pinky, thumb–index) and per-finger open/closed state.
- **Tuning**: All grip thresholds live in `GripTuningParams` (defaults in `GripAnalyzer.h`): `spreadWide` (0.04 m), `spreadMedium` (0.025 m), `spreadNarrow` (0.015 m), `spreadCurve` (0.022 m), `confidenceScale` (0.02), `virtualBallRadius` (0.032 m). Stable-frames count is in `ofApp` as `gripStableFrames` (default 5). These are **runtime-tunable** (see below).

## Runtime tuning

- **Keys**: `1`–`7` select parameter (1=SpreadWide, 2=SpreadMedium, 3=SpreadNarrow, 4=SpreadCurve, 5=ConfidenceScale, 6=VirtualBallRadius, 7=StableFrames). `↑` / `↓` increase/decrease value. `0` resets all to defaults.
- **Panel**: When a parameter is selected, the info panel shows "Tune: &lt;name&gt; = &lt;value&gt;". A "Live" line shows current hand metrics: IM (index–middle), MR (middle–ring), RP (ring–pinky) in meters. Use these to compare your hand spreads to the thresholds.
- **Procedure**: (1) Make the target grip (e.g. four-seam). (2) Note the Live IM/MR/RP values. (3) If the grip is not detected, select the relevant param (e.g. 1 for SpreadWide) and increase it until the grip appears; if false positives, decrease. (4) Adjust VirtualBallRadius (6) so "On ball" matches which fingers you expect on the ball. (5) Adjust StableFrames (7) for responsiveness vs stability. (6) Press `0` to reset and re-tune from defaults, or leave as-is for the session (values are not saved to disk).

## Next immediate actions

1. Run the app, use runtime tuning with real grip poses; when satisfied, copy final values into `GripTuningParams` defaults in `GripAnalyzer.h` and `gripStableFrames` in `ofApp.h` if you want them as the new defaults.
