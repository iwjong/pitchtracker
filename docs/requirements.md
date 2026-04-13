# Baseball Grip Measurement — Requirements

## Goal

Use the existing hand and finger tracking to **measure and classify how the user is gripping a baseball** (e.g. four-seam, two-seam, changeup, etc.) based on hand shape and finger positions.

## Functional Requirements

### GRIP-1: Hand and finger data input

- Use the current hand tracker output as the sole input for grip analysis (no ball detection required in the first phase).
- Support at least one hand; prefer to support the throwing hand (right hand for right-handed users) when both are visible.
- Use both 2D (pixel / normalized) and 3D (world) coordinates where useful for robustness.

### GRIP-2: Grip-relevant hand features

- **Finger openness**: Per-finger open/closed state (already available).
- **Finger tip positions**: 2D and 3D positions for thumb, index, middle, ring, pinky tips.
- **Finger spread**: Distances or angles between adjacent finger tips (e.g. index–middle, middle–ring, ring–pinky).
- **Palm orientation**: Palm normal, palm up vector (already available from addon).
- **Hand pose**: Wrist position and orientation relative to fingers when useful.

### GRIP-3: Grip type classification (target set TBD)

- Define a small set of grip types to recognize (e.g. four-seam, two-seam, changeup, curve, etc.). Exact list to be finalized.
- Output a single **primary grip type** per frame (or per stable interval).
- Optionally output a **confidence** or “none” when the hand pose does not clearly match any defined grip.

### GRIP-4: Real-time and stability

- Run grip analysis in real time (same loop as hand tracking, target ~60 fps or as per current app).
- Optionally smooth or time-filter the classified grip to avoid flicker (e.g. require stable classification for N frames before switching).

### GRIP-5: Visualization and feedback

- Show the current **grip type** on screen (text or simple UI).
- Optionally show **grip-relevant metrics** (e.g. finger spread, which fingers are “on the ball”).
- Reuse existing on-screen styling (small font, shadow, no background panels) where applicable.

## Non-Functional Requirements

- **No ball detection in v1**: First version infers grip from hand shape and finger layout only (ball can be invisible or approximated). Implemented: **virtual ball** (centroid of finger tips + configurable radius) and **finger-on-ball** metrics (see [Implementation Plan](implementation-plan.md) Phase 3).
- **Extensibility**: Structure code so that later phases can add ball detection or seam-based rules without rewriting core logic.
- **Documentation**: Keep docs under `docs/` updated when adding new grip types or metrics.

## Out of Scope (for initial phase)

- Detecting or tracking a physical ball in the image.
- Measuring exact pressure or contact points on the ball.
- Automatic calibration to a specific user’s hand size (can be added later).

## Open Points

- Final list of grip types to support (currently: Four-seam, Two-seam, Changeup, Curve, Unknown).
- Whether to use world (3D) coordinates only, or combine 2D and 3D (currently world-only for spreads and virtual ball).
- Thresholds for "finger on ball" are implemented: `kVirtualBallRadius` in GripAnalyzer.cpp; tune with real poses.
- Definition of "stable" grip: implemented as `kGripStableFrames` (5) in ofApp.cpp.
