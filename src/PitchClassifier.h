#pragma once

#include "BaseballTypes.h"
#include <array>

namespace baseball {

class PitchClassifier {
public:
	struct Moments {
		float mean = 0.0f;
		float variance = 0.0f;
		float minimum = 0.0f;
		float maximum = 0.0f;
		bool valid = false;
	};

	struct WeightedBand {
		float min = 0.0f;
		float max = 1.0f;
		float weight = 0.0f;
		float maxVariance = 0.10f;
		float varianceWeight = 0.40f;
		bool enabled = false;
	};

	struct ContactBand {
		float minRatio = 0.0f;
		float maxRatio = 1.0f;
		float weight = 0.0f;
		bool enabled = false;
	};

	struct SequenceStats {
		bool valid = false;
		std::string rejectionReason;
		std::size_t totalSamples = 0;
		std::size_t keptSamples = 0;
		std::size_t stableSamples = 0;
		float rejectedRatio = 1.0f;
		float stableRatio = 0.0f;
		float meanSequenceStability = 0.0f;
		Moments thumbCurl;
		Moments indexCurl;
		Moments middleCurl;
		Moments ringCurl;
		Moments pinkyCurl;
		Moments thumbIndexDist;
		Moments thumbMiddleDist;
		Moments thumbBallDistanceGrip;
		Moments indexMiddleSpread;
		Moments middleRingSpread;
		Moments ringPinkySpread;
		Moments fingerSpread;
		Moments palmPitch;
		Moments palmYaw;
		Moments ballNormalOffset;
		Moments handBallDistancePx;
		Moments handBallDistanceGrip;
		Moments ballSpeedPxPerSec;
		Moments contactCount;
		Moments temporalStability;
		Moments handQualityScore;
		Moments ballConfidence;
		std::array<float, kFingerCount> touchRatio = { 0, 0, 0, 0, 0 };
		std::array<Moments, kFingerCount> fingerBallDistanceGrip = {};
		std::array<Moments, kFingerCount> fingerCurl = {};
	};

	struct RuleConfig {
		PitchType type = PitchType::Unknown;
		WeightedBand thumbCurl;
		WeightedBand indexCurl;
		WeightedBand middleCurl;
		WeightedBand ringCurl;
		WeightedBand pinkyCurl;
		WeightedBand thumbIndexDist;
		WeightedBand thumbMiddleDist;
		WeightedBand thumbBallDistanceGrip;
		WeightedBand indexMiddleSpread;
		WeightedBand middleRingSpread;
		WeightedBand ringPinkySpread;
		WeightedBand fingerSpread;
		WeightedBand palmPitch;
		WeightedBand palmYaw;
		WeightedBand ballNormalOffset;
		WeightedBand handBallDistancePx;
		WeightedBand handBallDistanceGrip;
		WeightedBand ballSpeedPxPerSec;
		WeightedBand contactCount;
		WeightedBand temporalStability;
		std::array<ContactBand, kFingerCount> contacts;
	};

	struct Config {
		std::size_t minSamples = 10;
		float maxRejectedRatio = 0.45f;
		float minStableRatio = 0.55f;
		float minSequenceStability = 0.58f;
		float minAcceptScore = 0.57f;
		float smoothingAlpha = 0.35f;
		float switchHysteresis = 0.05f;
		int stableDecisionsRequired = 3;
		std::array<RuleConfig, kPitchClassCount> rules;
	};

	PitchClassifier();

	PitchClassification classify(const GripSequence& sequence);
	SequenceStats aggregate(const GripSequence& sequence) const;
	void reset();

	Config& getConfig();
	const Config& getConfig() const;

private:
	static float evaluateRange(float value, float minValue, float maxValue);
	static float evaluateBand(const WeightedBand& band, const Moments& moments);
	static float evaluateContact(const ContactBand& band, float ratio);
	static PitchScore scoreRule(const RuleConfig& rule, const SequenceStats& stats);
	static Config buildDefaultConfig();
	static void pushEvidence(
		std::array<std::string, 3>& evidence,
		std::array<float, 3>& evidenceScores,
		const std::string& text,
		float score
	);

	Config config_;
	std::array<float, kPitchClassCount> smoothedScores_ = {};
	PitchType stableType_ = PitchType::Unknown;
	int stableFrames_ = 0;
};

}
