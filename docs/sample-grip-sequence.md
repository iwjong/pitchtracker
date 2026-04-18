# Sample Grip Sequence JSON

```json
{
  "sequenceId": "grip_20260412_143012_0",
  "createdAt": "2026-04-12T14:30:12-0400",
  "manualLabel": "FF",
  "autoLabel": "FF",
  "resolvedLabel": "FF",
  "handSide": "right",
  "startTimestampSec": 12.533912,
  "endTimestampSec": 13.081223,
  "totalFrames": 24,
  "keptFrames": 21,
  "rejectedFrames": 3,
  "samples": [
    {
      "frameIndex": 812,
      "timestampSec": 12.533912,
      "manualLabel": "FF",
      "autoLabel": "FF",
      "classifierLabel": "4-Seam Fastball",
      "classifierConfidence": 0.84,
      "classifierStable": true,
      "keep": true,
      "rejectionReasons": [],
      "handDetected": true,
      "handValid": true,
      "isRightHand": true,
      "ballDetected": true,
      "ballStable": true,
      "usingVirtualBall": false,
      "handQualityScore": 0.91,
      "handPresenceScore": 0.95,
      "ballConfidence": 0.76,
      "ballRadiusPx": 24.8,
      "ballPositionPx": { "x": 906.4, "y": 514.7 },
      "palmCenterPixel": { "x": 884.2, "y": 547.1, "z": 0.0 },
      "palmCenterWorld": { "x": 0.002, "y": -0.018, "z": 0.041 },
      "palmNormal": { "x": 0.08, "y": -0.41, "z": 0.91 },
      "landmarks": [
        {
          "pixel": { "x": 870.2, "y": 602.6, "z": 0.0 },
          "normalized": { "x": 0.453, "y": 0.558, "z": 0.0 },
          "world": { "x": -0.021, "y": -0.041, "z": 0.018 },
          "grip": { "x": -0.334, "y": -0.287, "z": -0.106 },
          "motion": 0.11,
          "valid": true
        },
        {
          "pixel": { "x": 892.4, "y": 574.9, "z": 0.0 },
          "normalized": { "x": 0.465, "y": 0.532, "z": 0.0 },
          "world": { "x": -0.003, "y": -0.022, "z": 0.028 },
          "grip": { "x": -0.062, "y": -0.082, "z": -0.031 },
          "motion": 0.09,
          "valid": true
        }
      ],
      "features": {
        "valid": true,
        "stable": true,
        "stableFrames": 8,
        "lowConfidence": false,
        "unstableTracking": false,
        "missingLandmarks": false,
        "missingLandmarkCount": 0,
        "usingVirtualBall": false,
        "thumbCurl": 0.38,
        "indexCurl": 0.29,
        "middleCurl": 0.31,
        "ringCurl": 0.48,
        "pinkyCurl": 0.52,
        "thumbIndexDist": 0.74,
        "thumbMiddleDist": 1.04,
        "thumbRingDist": 1.25,
        "thumbPinkyDist": 1.46,
        "thumbBallDistanceGrip": 0.42,
        "indexMiddleSpread": 0.61,
        "middleRingSpread": 0.39,
        "ringPinkySpread": 0.29,
        "fingerSpread": 1.29,
        "palmPitch": -0.42,
        "palmYaw": 0.09,
        "ballNormalOffset": 0.11,
        "handBallDistancePx": 39.2,
        "handBallDistanceGrip": 0.66,
        "handQualityScore": 0.91,
        "handPresenceScore": 0.95,
        "ballConfidence": 0.76,
        "meanLandmarkMotion": 0.12,
        "landmarkMotionJitter": 0.04,
        "ballSpeedPxPerSec": 8.7,
        "contactStability": 1.0,
        "temporalStability": 0.88,
        "contactCount": 3,
        "ballOffsetFromPalmPx": { "x": 22.2, "y": -32.4 },
        "ballOffsetFromPalmGrip": { "x": 0.09, "y": 0.21, "z": 0.11 },
        "fingerCurl": [0.38, 0.29, 0.31, 0.48, 0.52],
        "fingerCurled": [false, false, false, false, false],
        "adjacentSpread": [0.74, 0.61, 0.39, 0.29],
        "fingerBallDistancePx": [20.1, 16.7, 17.3, 29.9, 36.4],
        "fingerBallDistanceGrip": [0.42, 0.31, 0.29, 0.51, 0.63],
        "fingerToBallGrip": [
          { "x": 0.12, "y": 0.24, "z": 0.06 },
          { "x": 0.08, "y": 0.17, "z": 0.02 }
        ],
        "touchingBall": [true, true, true, false, false]
      }
    }
  ]
}
```

Notes:

- The real exported `landmarks` array contains all 21 MediaPipe hand landmarks for every sample.
- The real exported `fingerToBallGrip` array contains five entries, one per finger.
- Rejected samples remain in JSON when `includeRejectedSamples=true`, with `keep=false` and populated `rejectionReasons`.
