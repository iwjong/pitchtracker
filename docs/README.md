# Pitch Tracker — documentation

Documentation for the Pitch Tracker hand-tracking application and the **baseball ball grip measurement** feature.

## Contents

| Document | Description |
|----------|-------------|
| [Requirements](requirements.md) | Feature requirements for baseball grip measurement |
| [Current System](current-system.md) | Hand tracking data and application structure |
| [Implementation Plan](implementation-plan.md) | Phased plan and next steps for grip analysis |

## Project Overview

- **Application**: Real-time hand and finger tracking via camera (ofxMediaPipe).
- **Display**: 1920×1080 window; camera 1920×1080; on-screen FPS, hand/finger open state, finger-tip coordinates, **grip type** (with confidence), and **on-ball fingers** (virtual ball).
- **Grip feature**: Hand shape and finger positions are used to measure and classify baseball ball grip (four-seam, two-seam, changeup, curve). Phase 1–3 implemented: grip types, temporal smoothing, right-hand preference, virtual ball + finger-on-ball (see [Implementation Plan](implementation-plan.md)).

## Quick Reference

- Hand data: 21 landmarks per hand (wrist + 4 joints per finger); normalized, pixel, and world coordinates.
- Finger state: open/closed per finger; tip positions; optional joint angles from addon.
- Grip analysis uses this data with a virtual ball (centroid of finger tips, configurable radius) to infer finger-on-ball and map to grip types (see [Implementation Plan](implementation-plan.md)) to infer finger placement relative to a “virtual” or detected ball and map to grip types.
