#pragma once

#include "ofMain.h"
#include <array>
#include <string>

namespace baseball {

enum class PitchType {
	Unknown = 0,
	FourSeamFastball,
	TwoSeamFastball,
	Slider,
	Curveball,
	Changeup,
	Cutter,
	Splitter,
	Knuckleball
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
	int visibleFrames = 0;
	int missingFrames = 0;
	float confidence = 0.0f;
	float radiusPx = 0.0f;
	glm::vec2 centerPx = glm::vec2(0.0f);
	glm::vec2 centerNorm = glm::vec2(0.0f);
	glm::vec2 velocityPxPerSec = glm::vec2(0.0f);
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
	float thumbCurl = 0.0f;
	float indexCurl = 0.0f;
	float middleCurl = 0.0f;
	float ringCurl = 0.0f;
	float pinkyCurl = 0.0f;
	float thumbIndexDist = 0.0f;
	float thumbMiddleDist = 0.0f;
	float indexMiddleSpread = 0.0f;
	float middleRingSpread = 0.0f;
	float ringPinkySpread = 0.0f;
	float fingerSpread = 0.0f;
	float palmPitch = 0.0f;
	float palmYaw = 0.0f;
	float ballNormalOffset = 0.0f;
	int contactCount = 0;
	std::array<bool, kFingerCount> touchingBall = { false, false, false, false, false };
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
	std::array<PitchScore, 8> scores;
};

const char* pitchTypeToString(PitchType type);
const char* fingerToString(FingerId finger);
std::size_t toIndex(FingerId finger);

}
