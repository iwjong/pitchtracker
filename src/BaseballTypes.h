#pragma once

#include "ofMain.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace baseball {

enum class PitchType {
	Unknown = 0,
	FourSeamFastball,
	TwoSeamFastball,
	Sinker,
	Cutter,
	Slider,
	Curveball,
	KnuckleCurve,
	Sweeper,
	Changeup,
	Splitter,
	Forkball,
	Knuckleball
};

enum class BallTrackingSource {
	None = 0,
	HSV,
	KalmanPrediction,
	YOLOFallback
};

enum class FingerId {
	Thumb = 0,
	Index,
	Middle,
	Ring,
	Pinky,
	Count
};

constexpr std::size_t kHandLandmarkCount = 21;
constexpr std::size_t kFingerCount = static_cast<std::size_t>(FingerId::Count);
constexpr std::size_t kAdjacentFingerPairCount = 4;
constexpr std::size_t kPitchClassCount = 12;

struct LandmarkSample {
	glm::vec3 pixel = glm::vec3(0.0f);
	glm::vec3 normalized = glm::vec3(0.0f);
	glm::vec3 world = glm::vec3(0.0f);
	glm::vec3 grip = glm::vec3(0.0f);
	float motion = 0.0f;
	bool valid = false;
};

struct HandState {
	bool detected = false;
	bool valid = false;
	bool isRightHand = true;
	unsigned int trackerId = 0;
	int stableFrames = 0;
	int missingFrames = 0;
	float qualityScore = 0.0f;
	float presenceScore = 0.0f;
	float palmScale = 1.0f;
	glm::vec3 palmCenterPixel = glm::vec3(0.0f);
	glm::vec3 palmCenterWorld = glm::vec3(0.0f);
	glm::vec3 palmSide = glm::vec3(1.0f, 0.0f, 0.0f);
	glm::vec3 palmUp = glm::vec3(0.0f, 1.0f, 0.0f);
	glm::vec3 palmNormal = glm::vec3(0.0f, 0.0f, 1.0f);
	std::array<LandmarkSample, kHandLandmarkCount> landmarks;
	std::array<bool, kFingerCount> fingersExtended = { false, false, false, false, false };
};

struct BallState {
	bool detected = false;
	bool stable = false;
	bool predicted = false;
	bool yoloFallbackUsed = false;
	bool handGuided = false;
	int visibleFrames = 0;
	int missingFrames = 0;
	float confidence = 0.0f;
	float measurementConfidence = 0.0f;
	float handSupportScore = 0.0f;
	float radiusConsistencyScore = 0.0f;
	float meanValue = 0.0f;
	float meanSaturation = 0.0f;
	float seamScore = 0.0f;
	float seamPixelRatio = 0.0f;
	float radiusPx = 0.0f;
	float predictedRadiusPx = 0.0f;
	float innovationPx = 0.0f;
	glm::vec2 centerPx = glm::vec2(0.0f);
	glm::vec2 centerNorm = glm::vec2(0.0f);
	glm::vec2 predictedCenterPx = glm::vec2(0.0f);
	glm::vec2 velocityPxPerSec = glm::vec2(0.0f);
	BallTrackingSource source = BallTrackingSource::None;
	ofRectangle searchRegion;
	ofPolyline contour;
};

struct GripContext {
	bool ballTracked = false;
	bool usingVirtualBall = false;
	glm::vec2 ballImagePosition = glm::vec2(0.0f);
	glm::vec3 ballGripPosition = glm::vec3(0.0f);
	float ballRadiusPx = 0.0f;
	float ballPalmNormalOffset = 0.0f;
	int contactCount = 0;
	std::array<float, kFingerCount> fingerBallDistancePx = { 0, 0, 0, 0, 0 };
	std::array<bool, kFingerCount> touchingBall = { false, false, false, false, false };
};

struct GripFeatures {
	bool valid = false;
	bool stable = false;
	bool lowConfidence = false;
	bool unstableTracking = false;
	bool missingLandmarks = false;
	bool usingVirtualBall = false;
	int stableFrames = 0;
	int missingLandmarkCount = 0;
	float thumbCurl = 0.0f;
	float indexCurl = 0.0f;
	float middleCurl = 0.0f;
	float ringCurl = 0.0f;
	float pinkyCurl = 0.0f;
	float thumbIndexDist = 0.0f;
	float thumbMiddleDist = 0.0f;
	float thumbRingDist = 0.0f;
	float thumbPinkyDist = 0.0f;
	float thumbBallDistanceGrip = 0.0f;
	float indexMiddleSpread = 0.0f;
	float middleRingSpread = 0.0f;
	float ringPinkySpread = 0.0f;
	float fingerSpread = 0.0f;
	float palmPitch = 0.0f;
	float palmYaw = 0.0f;
	float ballNormalOffset = 0.0f;
	float handBallDistancePx = 0.0f;
	float handBallDistanceGrip = 0.0f;
	float handQualityScore = 0.0f;
	float handPresenceScore = 0.0f;
	float ballConfidence = 0.0f;
	float meanLandmarkMotion = 0.0f;
	float landmarkMotionJitter = 0.0f;
	float ballSpeedPxPerSec = 0.0f;
	float contactStability = 0.0f;
	float temporalStability = 0.0f;
	int contactCount = 0;
	glm::vec2 ballOffsetFromPalmPx = glm::vec2(0.0f);
	glm::vec3 ballOffsetFromPalmGrip = glm::vec3(0.0f);
	std::array<float, kFingerCount> fingerCurl = { 0, 0, 0, 0, 0 };
	std::array<bool, kFingerCount> fingerCurled = { false, false, false, false, false };
	std::array<float, kAdjacentFingerPairCount> adjacentSpread = { 0, 0, 0, 0 };
	std::array<float, kFingerCount> fingerBallDistancePx = { 0, 0, 0, 0, 0 };
	std::array<float, kFingerCount> fingerBallDistanceGrip = { 0, 0, 0, 0, 0 };
	std::array<glm::vec3, kFingerCount> fingerToBallGrip = {};
	std::array<bool, kFingerCount> touchingBall = { false, false, false, false, false };
};

struct GripSample {
	std::uint64_t frameIndex = 0;
	double timestampSec = 0.0;
	std::string manualLabel;
	std::string autoLabel;
	std::string classifierLabel;
	float classifierConfidence = 0.0f;
	bool classifierStable = false;
	bool keep = true;
	bool handDetected = false;
	bool handValid = false;
	bool isRightHand = true;
	bool ballDetected = false;
	bool ballStable = false;
	bool usingVirtualBall = false;
	float handQualityScore = 0.0f;
	float handPresenceScore = 0.0f;
	float ballConfidence = 0.0f;
	float ballRadiusPx = 0.0f;
	glm::vec2 ballPositionPx = glm::vec2(0.0f);
	glm::vec3 palmCenterPixel = glm::vec3(0.0f);
	glm::vec3 palmCenterWorld = glm::vec3(0.0f);
	glm::vec3 palmNormal = glm::vec3(0.0f, 0.0f, 1.0f);
	std::array<LandmarkSample, kHandLandmarkCount> landmarks;
	GripFeatures features;
	std::vector<std::string> rejectionReasons;
};

struct GripSequence {
	std::string sequenceId;
	std::string createdAt;
	std::string manualLabel;
	std::string autoLabel;
	std::string resolvedLabel;
	std::string handSide;
	double startTimestampSec = 0.0;
	double endTimestampSec = 0.0;
	std::size_t totalFrames = 0;
	std::size_t keptFrames = 0;
	std::size_t rejectedFrames = 0;
	std::vector<GripSample> samples;
};

struct PitchScore {
	PitchType type = PitchType::Unknown;
	float score = 0.0f;
	std::string reason;
};

struct PitchClassification {
	PitchType type = PitchType::Unknown;
	float confidence = 0.0f;
	bool stable = false;
	bool sequenceRejected = false;
	float sequenceStability = 0.0f;
	std::size_t sampleCount = 0;
	std::size_t stableSampleCount = 0;
	std::string reasoning;
	std::array<PitchScore, kPitchClassCount> scores;
};

const char* pitchTypeToString(PitchType type);
const char* pitchTypeToCode(PitchType type);
PitchType pitchTypeFromCode(const std::string& code);
const char* ballTrackingSourceToString(BallTrackingSource source);
const char* fingerToString(FingerId finger);
std::size_t toIndex(FingerId finger);
const std::array<PitchType, kPitchClassCount>& allPitchTypes();

}
