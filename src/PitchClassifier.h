#pragma once

#include "BaseballTypes.h"
#include <array>

namespace baseball {

class PitchClassifier {
public:
	struct WeightedRange {
		float min = 0.0f;
		float max = 1.0f;
		float weight = 1.0f;
		bool enabled = true;
	};

	struct ContactPreference {
		bool required = false;
		float weight = 1.0f;
	};

	struct RuleConfig {
		PitchType type = PitchType::Unknown;
		WeightedRange indexCurl;
		WeightedRange middleCurl;
		WeightedRange ringCurl;
		WeightedRange pinkyCurl;
		WeightedRange thumbIndexDist;
		WeightedRange indexMiddleSpread;
		WeightedRange middleRingSpread;
		WeightedRange ringPinkySpread;
		WeightedRange contactCount;
		WeightedRange ballNormalOffset;
		std::array<ContactPreference, kFingerCount> contacts;
	};

	struct Config {
		float minAcceptScore = 0.56f;
		float smoothingAlpha = 0.40f;
		float switchHysteresis = 0.08f;
		int stableFrameCount = 4;
		std::array<RuleConfig, 8> rules;
	};

	PitchClassifier();

	PitchClassification classify(const GripFeatures& features);
	void reset();

	Config& getConfig();
	const Config& getConfig() const;

private:
	static float evaluateRange(const WeightedRange& range, float value);
	static PitchScore scoreRule(const RuleConfig& rule, const GripFeatures& features);
	static Config buildDefaultConfig();

	Config config_;
	std::array<float, 8> smoothedScores_ = { 0, 0, 0, 0, 0, 0, 0, 0 };
	PitchType stableType_ = PitchType::Unknown;
	int stableFrames_ = 0;
};

}
