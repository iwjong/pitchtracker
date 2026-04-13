#pragma once

#include "BaseballTypes.h"
#include "ofxMediaPipeHandTracker.h"
#include <memory>
#include <unordered_map>
#include <vector>

namespace baseball {

class HandTracker {
public:
	struct Config {
		int maxHands = 2;
		float minDetectionConfidence = 0.72f;
		float minPresenceConfidence = 0.70f;
		float minTrackingConfidence = 0.72f;
		float minSmoothingAlpha = 0.24f;
		float maxSmoothingAlpha = 0.62f;
		float maxLandmarkJumpNormalized = 0.08f;
		float minHandSpanNormalized = 0.08f;
		float minPalmWidthWorld = 0.045f;
		float maxPalmWidthWorld = 0.16f;
		float minPresenceScore = 0.55f;
		float minQualityScore = 0.48f;
		int minStableFrames = 2;
		int maxMissedFrames = 6;
		bool preferRightHand = true;
	};

	void setup(int width, int height);
	void setup(int width, int height, const Config& config);
	void update(const ofPixels& pixels, float dt);
	void reset();

	const std::vector<HandState>& getHands() const;
	const HandState* getPrimaryHand() const;
	float getProcessingFps() const;

	Config& getConfig();
	const Config& getConfig() const;

private:
	struct HandHistory {
		std::array<glm::vec3, kHandLandmarkCount> normalized;
		std::array<glm::vec3, kHandLandmarkCount> world;
		int stableFrames = 0;
		int missingFrames = 0;
		bool initialized = false;
	};

	void updateTrackedHands(float dt);
	HandState buildHandState(const std::shared_ptr<ofx::MediaPipe::Hand>& source, float dt, HandHistory& history);
	void pruneHistories();
	static glm::vec3 safeNormalize(const glm::vec3& value, const glm::vec3& fallback);

	Config config_;
	int frameWidth_ = 0;
	int frameHeight_ = 0;
	float lastDt_ = 1.0f / 60.0f;
	std::shared_ptr<ofx::MediaPipe::HandTracker> mediaPipeTracker_;
	std::vector<HandState> hands_;
	std::unordered_map<unsigned int, HandHistory> historyById_;
};

}
