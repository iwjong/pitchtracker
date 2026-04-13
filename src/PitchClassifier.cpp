#include "PitchClassifier.h"
#include <algorithm>

namespace baseball {

namespace {

PitchClassifier::WeightedRange makeRange(float minValue, float maxValue, float weight) {
	PitchClassifier::WeightedRange range;
	range.min = minValue;
	range.max = maxValue;
	range.weight = weight;
	return range;
}

PitchClassifier::ContactPreference requireContact(float weight) {
	PitchClassifier::ContactPreference preference;
	preference.required = true;
	preference.weight = weight;
	return preference;
}

}

PitchClassifier::PitchClassifier()
: config_(buildDefaultConfig()) {
}

PitchClassification PitchClassifier::classify(const GripFeatures& features) {
	PitchClassification result;
	for (std::size_t i = 0; i < config_.rules.size(); ++i) {
		PitchScore rawScore = features.valid ? scoreRule(config_.rules[i], features) : PitchScore{ config_.rules[i].type, 0.0f, "invalid hand" };
		smoothedScores_[i] = ofLerp(smoothedScores_[i], rawScore.score, config_.smoothingAlpha);
		rawScore.score = smoothedScores_[i];
		result.scores[i] = rawScore;
	}

	std::sort(result.scores.begin(), result.scores.end(), [](const PitchScore& a, const PitchScore& b) {
		return a.score > b.score;
	});

	const PitchScore& best = result.scores.front();
	if (best.score >= config_.minAcceptScore) {
		if (best.type == stableType_) {
			stableFrames_++;
		} else {
			const float incumbentScore = stableType_ == PitchType::Unknown ? 0.0f : std::find_if(result.scores.begin(), result.scores.end(), [&](const PitchScore& score) {
				return score.type == stableType_;
			})->score;
			if (best.score > incumbentScore + config_.switchHysteresis) {
				stableType_ = best.type;
				stableFrames_ = 1;
			}
		}
	} else {
		stableType_ = PitchType::Unknown;
		stableFrames_ = 0;
	}

	result.type = stableFrames_ >= config_.stableFrameCount ? stableType_ : PitchType::Unknown;
	result.confidence = best.score;
	result.stable = result.type != PitchType::Unknown;
	return result;
}

void PitchClassifier::reset() {
	smoothedScores_.fill(0.0f);
	stableType_ = PitchType::Unknown;
	stableFrames_ = 0;
}

PitchClassifier::Config& PitchClassifier::getConfig() {
	return config_;
}

const PitchClassifier::Config& PitchClassifier::getConfig() const {
	return config_;
}

float PitchClassifier::evaluateRange(const WeightedRange& range, float value) {
	if (!range.enabled || range.weight <= 0.0f) {
		return 0.0f;
	}
	if (value >= range.min && value <= range.max) {
		return range.weight;
	}

	const float falloff = std::max((range.max - range.min) * 0.5f, 0.05f);
	if (value < range.min) {
		return ofMap(value, range.min - falloff, range.min, 0.0f, range.weight, true);
	}
	return ofMap(value, range.max, range.max + falloff, range.weight, 0.0f, true);
}

PitchScore PitchClassifier::scoreRule(const RuleConfig& rule, const GripFeatures& features) {
	PitchScore score;
	score.type = rule.type;

	float weightedScore = 0.0f;
	float totalWeight = 0.0f;

	const auto applyRange = [&](const WeightedRange& range, float value) {
		if (!range.enabled || range.weight <= 0.0f) {
			return;
		}
		weightedScore += evaluateRange(range, value);
		totalWeight += range.weight;
	};

	applyRange(rule.indexCurl, features.indexCurl);
	applyRange(rule.middleCurl, features.middleCurl);
	applyRange(rule.ringCurl, features.ringCurl);
	applyRange(rule.pinkyCurl, features.pinkyCurl);
	applyRange(rule.thumbIndexDist, features.thumbIndexDist);
	applyRange(rule.indexMiddleSpread, features.indexMiddleSpread);
	applyRange(rule.middleRingSpread, features.middleRingSpread);
	applyRange(rule.ringPinkySpread, features.ringPinkySpread);
	applyRange(rule.contactCount, static_cast<float>(features.contactCount));
	applyRange(rule.ballNormalOffset, features.ballNormalOffset);

	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		const auto& preference = rule.contacts[finger];
		if (!preference.required || preference.weight <= 0.0f) {
			continue;
		}
		totalWeight += preference.weight;
		if (features.touchingBall[finger]) {
			weightedScore += preference.weight;
		}
	}

	score.score = totalWeight > 0.0f ? weightedScore / totalWeight : 0.0f;
	score.reason = "spread=" + ofToString(features.indexMiddleSpread, 2)
		+ " curl=" + ofToString(features.indexCurl, 2)
		+ "/" + ofToString(features.middleCurl, 2)
		+ " contacts=" + ofToString(features.contactCount);
	return score;
}

PitchClassifier::Config PitchClassifier::buildDefaultConfig() {
	Config config;

	config.rules[0].type = PitchType::FourSeamFastball;
	config.rules[0].indexCurl = makeRange(0.18f, 0.48f, 1.1f);
	config.rules[0].middleCurl = makeRange(0.18f, 0.48f, 1.1f);
	config.rules[0].ringCurl = makeRange(0.30f, 0.72f, 0.6f);
	config.rules[0].thumbIndexDist = makeRange(0.60f, 1.40f, 0.8f);
	config.rules[0].indexMiddleSpread = makeRange(0.58f, 1.15f, 1.2f);
	config.rules[0].middleRingSpread = makeRange(0.25f, 0.75f, 0.6f);
	config.rules[0].contactCount = makeRange(2.0f, 4.5f, 0.7f);
	config.rules[0].contacts[toIndex(FingerId::Index)] = requireContact(0.8f);
	config.rules[0].contacts[toIndex(FingerId::Middle)] = requireContact(0.8f);

	config.rules[1].type = PitchType::TwoSeamFastball;
	config.rules[1].indexCurl = makeRange(0.20f, 0.50f, 1.0f);
	config.rules[1].middleCurl = makeRange(0.20f, 0.50f, 1.0f);
	config.rules[1].ringCurl = makeRange(0.25f, 0.62f, 0.7f);
	config.rules[1].thumbIndexDist = makeRange(0.50f, 1.10f, 0.7f);
	config.rules[1].indexMiddleSpread = makeRange(0.28f, 0.65f, 1.2f);
	config.rules[1].middleRingSpread = makeRange(0.40f, 0.90f, 0.7f);
	config.rules[1].contactCount = makeRange(2.0f, 4.0f, 0.8f);
	config.rules[1].contacts[toIndex(FingerId::Index)] = requireContact(0.8f);
	config.rules[1].contacts[toIndex(FingerId::Middle)] = requireContact(0.8f);

	config.rules[2].type = PitchType::Slider;
	config.rules[2].indexCurl = makeRange(0.45f, 0.80f, 1.2f);
	config.rules[2].middleCurl = makeRange(0.20f, 0.52f, 0.8f);
	config.rules[2].thumbIndexDist = makeRange(0.30f, 0.85f, 1.0f);
	config.rules[2].indexMiddleSpread = makeRange(0.20f, 0.60f, 0.8f);
	config.rules[2].contactCount = makeRange(2.0f, 3.5f, 0.6f);
	config.rules[2].contacts[toIndex(FingerId::Index)] = requireContact(1.0f);
	config.rules[2].contacts[toIndex(FingerId::Middle)] = requireContact(0.4f);

	config.rules[3].type = PitchType::Curveball;
	config.rules[3].indexCurl = makeRange(0.45f, 0.85f, 1.1f);
	config.rules[3].middleCurl = makeRange(0.52f, 0.88f, 1.1f);
	config.rules[3].ringCurl = makeRange(0.30f, 0.75f, 0.7f);
	config.rules[3].thumbIndexDist = makeRange(0.20f, 0.75f, 0.8f);
	config.rules[3].indexMiddleSpread = makeRange(0.20f, 0.58f, 0.7f);
	config.rules[3].ballNormalOffset = makeRange(-0.30f, 0.18f, 0.7f);
	config.rules[3].contactCount = makeRange(2.0f, 4.0f, 0.6f);
	config.rules[3].contacts[toIndex(FingerId::Middle)] = requireContact(0.7f);
	config.rules[3].contacts[toIndex(FingerId::Ring)] = requireContact(0.5f);

	config.rules[4].type = PitchType::Changeup;
	config.rules[4].indexCurl = makeRange(0.35f, 0.75f, 0.8f);
	config.rules[4].middleCurl = makeRange(0.32f, 0.72f, 0.8f);
	config.rules[4].ringCurl = makeRange(0.36f, 0.80f, 1.0f);
	config.rules[4].pinkyCurl = makeRange(0.30f, 0.76f, 0.8f);
	config.rules[4].indexMiddleSpread = makeRange(0.20f, 0.62f, 0.7f);
	config.rules[4].middleRingSpread = makeRange(0.20f, 0.62f, 0.8f);
	config.rules[4].ringPinkySpread = makeRange(0.18f, 0.55f, 0.8f);
	config.rules[4].contactCount = makeRange(3.0f, 5.0f, 1.1f);
	config.rules[4].contacts[toIndex(FingerId::Ring)] = requireContact(0.7f);
	config.rules[4].contacts[toIndex(FingerId::Pinky)] = requireContact(0.7f);

	config.rules[5].type = PitchType::Cutter;
	config.rules[5].indexCurl = makeRange(0.35f, 0.68f, 1.1f);
	config.rules[5].middleCurl = makeRange(0.18f, 0.52f, 0.8f);
	config.rules[5].thumbIndexDist = makeRange(0.25f, 0.80f, 1.0f);
	config.rules[5].indexMiddleSpread = makeRange(0.38f, 0.82f, 1.0f);
	config.rules[5].contactCount = makeRange(2.0f, 4.0f, 0.6f);
	config.rules[5].contacts[toIndex(FingerId::Index)] = requireContact(0.9f);
	config.rules[5].contacts[toIndex(FingerId::Thumb)] = requireContact(0.5f);

	config.rules[6].type = PitchType::Splitter;
	config.rules[6].indexCurl = makeRange(0.18f, 0.50f, 0.8f);
	config.rules[6].middleCurl = makeRange(0.18f, 0.50f, 0.8f);
	config.rules[6].indexMiddleSpread = makeRange(0.92f, 1.70f, 1.5f);
	config.rules[6].middleRingSpread = makeRange(0.18f, 0.60f, 0.6f);
	config.rules[6].ringPinkySpread = makeRange(0.12f, 0.45f, 0.5f);
	config.rules[6].contactCount = makeRange(2.0f, 3.5f, 0.5f);
	config.rules[6].contacts[toIndex(FingerId::Index)] = requireContact(0.7f);
	config.rules[6].contacts[toIndex(FingerId::Middle)] = requireContact(0.7f);

	config.rules[7].type = PitchType::Knuckleball;
	config.rules[7].indexCurl = makeRange(0.68f, 1.0f, 1.0f);
	config.rules[7].middleCurl = makeRange(0.68f, 1.0f, 1.0f);
	config.rules[7].ringCurl = makeRange(0.35f, 0.90f, 0.4f);
	config.rules[7].thumbIndexDist = makeRange(0.18f, 0.70f, 0.7f);
	config.rules[7].indexMiddleSpread = makeRange(0.22f, 0.62f, 0.6f);
	config.rules[7].contactCount = makeRange(1.0f, 3.0f, 0.7f);
	config.rules[7].contacts[toIndex(FingerId::Thumb)] = requireContact(0.5f);

	return config;
}

}
