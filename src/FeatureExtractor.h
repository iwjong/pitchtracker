#pragma once

#include "BaseballTypes.h"
#include "GripContext.h"
#include <deque>

namespace baseball {

class FeatureExtractor {
public:
	struct Config {
		float fingerCurledThreshold = 0.55f;
		float minHandQuality = 0.48f;
		float minPresenceScore = 0.55f;
		float minBallConfidence = 0.20f;
		int maxMissingLandmarks = 0;
		float maxMeanLandmarkMotion = 1.25f;
		float maxLandmarkJitter = 0.90f;
		float maxCurlDelta = 0.18f;
		float maxBallDisplacementPx = 36.0f;
		float virtualBallDisplacementScale = 48.0f;
		float minTemporalStability = 0.58f;
		int temporalWindowSize = 6;
		int minStableFrames = 4;
	};

	GripFeatures extract(const HandState* hand, const BallState& ball, const GripContext& context, double timestampSec);
	void reset();

	Config& getConfig();
	const Config& getConfig() const;

private:
	static float computeCurl(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d);
	static float segmentAngle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);
	static float normalizedScore(float value, float good, float bad);

	Config config_;
	std::deque<float> stabilityWindow_;
	std::array<float, kFingerCount> previousCurl_ = { 0, 0, 0, 0, 0 };
	std::array<bool, kFingerCount> previousContacts_ = { false, false, false, false, false };
	glm::vec2 previousBallCenterPx_ = glm::vec2(0.0f);
	glm::vec3 previousBallGripPosition_ = glm::vec3(0.0f);
	bool hasPreviousFrame_ = false;
	bool previousBallTracked_ = false;
	bool previousUsingVirtualBall_ = false;
	int stableFrames_ = 0;
};

}
