# System Audit

## Critical issues

- The original app coupled capture, MediaPipe inference, grip heuristics, UI, and temporal stabilization directly inside `ofApp`, which made it hard to tune or extend safely.
- Grip classification was limited to fingertip spread plus open/closed booleans, so it could not scale beyond a few coarse rules or explain misclassifications.
- Landmark stability depended mostly on addon smoothing, but there was no application-level hand validation, no jump rejection, and no normalized grip-space representation for consistent thresholds across hand sizes and camera positions.
- The code treated the first tracked hand as valid input whenever landmarks existed, even when hand geometry quality was poor or the target hand switched across frames.
- There was no ball detector or hand-ball context layer, so “finger on ball” was inferred from a virtual centroid only and could not distinguish real contact patterns.
- Classification stability existed only as a simple repeated-label counter, without score smoothing, hysteresis, or ranked debug output.

## Performance bottlenecks

- The previous update loop copied pixels, ran inference, loaded the texture, classified grip, and updated UI state in one monolithic pass, leaving no clear place for ROI-based optimizations or selective debug work.
- Ball tracking was missing entirely, so the system had no low-cost classical CV stage before considering heavier fallback detectors.
- Debug drawing duplicated raw tracker output and custom overlays without any mode separation, which would become expensive as more metrics are added.
- Per-feature logic lived in free functions rather than reusable modules, which made caching and stateful smoothing harder than necessary.

## Structural redesign recommendations

- Split the pipeline into `HandTracker`, `BallTracker`, `GripContextSystem`, `GripAnalyzer`, `PitchClassifier`, and `DebugRenderer` so each stage owns one responsibility.
- Normalize hand landmarks into a palm-centered grip space and compute features from that space, not directly from camera pixels alone.
- Gate grip analysis on hand presence and quality scores so false or low-confidence frames do not enter the classifier.
- Smooth both landmarks and classification scores with low-latency EMA plus hysteresis rather than delayed frame counts alone.
- Use classical HSV + contour + circularity ball tracking as the default real-time path, with an optional future detector hook if field conditions break the white-ball heuristic.
- Keep thresholds and smoothing parameters in config structs per module so tuning stays local and future bat/body tracking can plug into the same architecture.
