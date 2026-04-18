#include "PitchClassifier.h"
#include <algorithm>
#include <limits>

namespace baseball {

namespace {

struct Accumulator {
	int count = 0;
	float sum = 0.0f;
	float sumSquares = 0.0f;
	float minimum = std::numeric_limits<float>::max();
	float maximum = std::numeric_limits<float>::lowest();

	void add(float value) {
		count++;
		sum += value;
		sumSquares += value * value;
		minimum = std::min(minimum, value);
		maximum = std::max(maximum, value);
	}

	PitchClassifier::Moments finalize() const {
		PitchClassifier::Moments moments;
		if (count <= 0) {
			return moments;
		}

		moments.valid = true;
		moments.mean = sum / static_cast<float>(count);
		const float meanSquares = sumSquares / static_cast<float>(count);
		moments.variance = std::max(0.0f, meanSquares - (moments.mean * moments.mean));
		moments.minimum = minimum;
		moments.maximum = maximum;
		return moments;
	}
};

PitchClassifier::WeightedBand makeBand(
	float minValue,
	float maxValue,
	float weight,
	float maxVariance = 0.10f,
	float varianceWeight = 0.35f
) {
	PitchClassifier::WeightedBand band;
	band.min = minValue;
	band.max = maxValue;
	band.weight = weight;
	band.maxVariance = maxVariance;
	band.varianceWeight = varianceWeight;
	band.enabled = true;
	return band;
}

PitchClassifier::ContactBand makeContact(float minRatio, float maxRatio, float weight) {
	PitchClassifier::ContactBand band;
	band.minRatio = minRatio;
	band.maxRatio = maxRatio;
	band.weight = weight;
	band.enabled = true;
	return band;
}

std::string summarizeEvidence(const std::array<std::string, 3>& evidence) {
	std::string summary;
	for (const auto& item : evidence) {
		if (item.empty()) {
			continue;
		}
		if (!summary.empty()) {
			summary += ", ";
		}
		summary += item;
	}
	return summary;
}

}

PitchClassifier::PitchClassifier()
: config_(buildDefaultConfig()) {
}

PitchClassification PitchClassifier::classify(const GripSequence& sequence) {
	PitchClassification result;
	const SequenceStats stats = aggregate(sequence);
	result.sampleCount = stats.keptSamples;
	result.stableSampleCount = stats.stableSamples;
	result.sequenceStability = stats.meanSequenceStability * stats.stableRatio;
	result.sequenceRejected = !stats.valid;

	for (std::size_t i = 0; i < config_.rules.size(); ++i) {
		PitchScore rawScore = stats.valid
			? scoreRule(config_.rules[i], stats)
			: PitchScore{ config_.rules[i].type, 0.0f, "sequence rejected: " + stats.rejectionReason };
		smoothedScores_[i] = ofLerp(smoothedScores_[i], rawScore.score, config_.smoothingAlpha);
		rawScore.score = smoothedScores_[i];
		result.scores[i] = rawScore;
	}

	std::sort(result.scores.begin(), result.scores.end(), [](const PitchScore& a, const PitchScore& b) {
		return a.score > b.score;
	});

	const PitchScore& best = result.scores.front();
	const float runnerUpScore = result.scores.size() > 1 ? result.scores[1].score : 0.0f;
	const float margin = std::max(best.score - runnerUpScore, 0.0f);

	if (stats.valid && best.score >= config_.minAcceptScore) {
		if (best.type == stableType_) {
			stableFrames_++;
		} else {
			float incumbentScore = 0.0f;
			if (stableType_ != PitchType::Unknown) {
				const auto incumbent = std::find_if(result.scores.begin(), result.scores.end(), [&](const PitchScore& score) {
					return score.type == stableType_;
				});
				if (incumbent != result.scores.end()) {
					incumbentScore = incumbent->score;
				}
			}

			if (best.score > incumbentScore + config_.switchHysteresis) {
				stableType_ = best.type;
				stableFrames_ = 1;
			}
		}
	} else {
		stableType_ = PitchType::Unknown;
		stableFrames_ = 0;
	}

	result.confidence = ofClamp((best.score * 0.78f) + (margin * 0.22f), 0.0f, 1.0f);
	result.type = (!result.sequenceRejected && stableFrames_ >= config_.stableDecisionsRequired) ? stableType_ : PitchType::Unknown;
	result.stable = result.type != PitchType::Unknown;

	if (result.sequenceRejected) {
		result.reasoning = "Rejected sequence: " + stats.rejectionReason;
	} else if (result.stable) {
		result.reasoning = best.reason + " | stability " + ofToString(result.sequenceStability, 2)
			+ " (" + ofToString(stats.stableSamples) + "/" + ofToString(stats.keptSamples) + " stable samples)";
	} else {
		result.reasoning = "Warming up: " + best.reason + " | stability " + ofToString(result.sequenceStability, 2);
	}

	return result;
}

PitchClassifier::SequenceStats PitchClassifier::aggregate(const GripSequence& sequence) const {
	SequenceStats stats;
	stats.totalSamples = sequence.samples.size();
	if (sequence.samples.empty()) {
		stats.rejectionReason = "no samples";
		return stats;
	}

	Accumulator thumbCurl;
	Accumulator indexCurl;
	Accumulator middleCurl;
	Accumulator ringCurl;
	Accumulator pinkyCurl;
	Accumulator thumbIndexDist;
	Accumulator thumbMiddleDist;
	Accumulator thumbBallDistanceGrip;
	Accumulator indexMiddleSpread;
	Accumulator middleRingSpread;
	Accumulator ringPinkySpread;
	Accumulator fingerSpread;
	Accumulator palmPitch;
	Accumulator palmYaw;
	Accumulator ballNormalOffset;
	Accumulator handBallDistancePx;
	Accumulator handBallDistanceGrip;
	Accumulator ballSpeedPxPerSec;
	Accumulator contactCount;
	Accumulator temporalStability;
	Accumulator handQualityScore;
	Accumulator ballConfidence;
	std::array<Accumulator, kFingerCount> fingerBallDistanceGrip = {};
	std::array<Accumulator, kFingerCount> fingerCurl = {};
	std::array<int, kFingerCount> touchCounts = { 0, 0, 0, 0, 0 };

	for (const auto& sample : sequence.samples) {
		const bool keepSample = sample.keep && sample.handDetected && sample.handValid && sample.features.valid;
		if (!keepSample) {
			continue;
		}

		stats.keptSamples++;
		if (sample.features.stable) {
			stats.stableSamples++;
		}

		thumbCurl.add(sample.features.thumbCurl);
		indexCurl.add(sample.features.indexCurl);
		middleCurl.add(sample.features.middleCurl);
		ringCurl.add(sample.features.ringCurl);
		pinkyCurl.add(sample.features.pinkyCurl);
		thumbIndexDist.add(sample.features.thumbIndexDist);
		thumbMiddleDist.add(sample.features.thumbMiddleDist);
		thumbBallDistanceGrip.add(sample.features.thumbBallDistanceGrip);
		indexMiddleSpread.add(sample.features.indexMiddleSpread);
		middleRingSpread.add(sample.features.middleRingSpread);
		ringPinkySpread.add(sample.features.ringPinkySpread);
		fingerSpread.add(sample.features.fingerSpread);
		palmPitch.add(sample.features.palmPitch);
		palmYaw.add(sample.features.palmYaw);
		ballNormalOffset.add(sample.features.ballNormalOffset);
		handBallDistancePx.add(sample.features.handBallDistancePx);
		handBallDistanceGrip.add(sample.features.handBallDistanceGrip);
		ballSpeedPxPerSec.add(sample.features.ballSpeedPxPerSec);
		contactCount.add(static_cast<float>(sample.features.contactCount));
		temporalStability.add(sample.features.temporalStability);
		handQualityScore.add(sample.handQualityScore);
		ballConfidence.add(sample.ballDetected ? sample.ballConfidence : 1.0f);

		for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
			fingerBallDistanceGrip[finger].add(sample.features.fingerBallDistanceGrip[finger]);
			fingerCurl[finger].add(sample.features.fingerCurl[finger]);
			if (sample.features.touchingBall[finger]) {
				touchCounts[finger]++;
			}
		}
	}

	stats.rejectedRatio = 1.0f - (static_cast<float>(stats.keptSamples) / static_cast<float>(std::max<std::size_t>(stats.totalSamples, 1)));
	if (stats.keptSamples <= 0) {
		stats.rejectionReason = "all frames rejected";
		return stats;
	}

	stats.stableRatio = static_cast<float>(stats.stableSamples) / static_cast<float>(stats.keptSamples);
	stats.thumbCurl = thumbCurl.finalize();
	stats.indexCurl = indexCurl.finalize();
	stats.middleCurl = middleCurl.finalize();
	stats.ringCurl = ringCurl.finalize();
	stats.pinkyCurl = pinkyCurl.finalize();
	stats.thumbIndexDist = thumbIndexDist.finalize();
	stats.thumbMiddleDist = thumbMiddleDist.finalize();
	stats.thumbBallDistanceGrip = thumbBallDistanceGrip.finalize();
	stats.indexMiddleSpread = indexMiddleSpread.finalize();
	stats.middleRingSpread = middleRingSpread.finalize();
	stats.ringPinkySpread = ringPinkySpread.finalize();
	stats.fingerSpread = fingerSpread.finalize();
	stats.palmPitch = palmPitch.finalize();
	stats.palmYaw = palmYaw.finalize();
	stats.ballNormalOffset = ballNormalOffset.finalize();
	stats.handBallDistancePx = handBallDistancePx.finalize();
	stats.handBallDistanceGrip = handBallDistanceGrip.finalize();
	stats.ballSpeedPxPerSec = ballSpeedPxPerSec.finalize();
	stats.contactCount = contactCount.finalize();
	stats.temporalStability = temporalStability.finalize();
	stats.handQualityScore = handQualityScore.finalize();
	stats.ballConfidence = ballConfidence.finalize();
	stats.meanSequenceStability = stats.temporalStability.mean;

	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		stats.touchRatio[finger] = static_cast<float>(touchCounts[finger]) / static_cast<float>(stats.keptSamples);
		stats.fingerBallDistanceGrip[finger] = fingerBallDistanceGrip[finger].finalize();
		stats.fingerCurl[finger] = fingerCurl[finger].finalize();
	}

	if (stats.keptSamples < config_.minSamples) {
		stats.rejectionReason = "insufficient stable frames";
		return stats;
	}
	if (stats.rejectedRatio > config_.maxRejectedRatio) {
		stats.rejectionReason = "too many rejected frames";
		return stats;
	}
	if (stats.stableRatio < config_.minStableRatio) {
		stats.rejectionReason = "low stable-frame ratio";
		return stats;
	}
	if (stats.meanSequenceStability < config_.minSequenceStability) {
		stats.rejectionReason = "low temporal stability";
		return stats;
	}

	stats.valid = true;
	return stats;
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

float PitchClassifier::evaluateRange(float value, float minValue, float maxValue) {
	if (value >= minValue && value <= maxValue) {
		return 1.0f;
	}

	const float falloff = std::max((maxValue - minValue) * 0.5f, 0.05f);
	if (value < minValue) {
		return ofMap(value, minValue - falloff, minValue, 0.0f, 1.0f, true);
	}
	return ofMap(value, maxValue, maxValue + falloff, 1.0f, 0.0f, true);
}

float PitchClassifier::evaluateBand(const WeightedBand& band, const Moments& moments) {
	if (!band.enabled || band.weight <= 0.0f || !moments.valid) {
		return 0.0f;
	}

	const float meanScore = evaluateRange(moments.mean, band.min, band.max);
	const float varianceScore = band.maxVariance > 0.0f
		? 1.0f - ofClamp(moments.variance / band.maxVariance, 0.0f, 1.0f)
		: 1.0f;
	return ofClamp((meanScore + (varianceScore * band.varianceWeight)) / (1.0f + band.varianceWeight), 0.0f, 1.0f);
}

float PitchClassifier::evaluateContact(const ContactBand& band, float ratio) {
	if (!band.enabled || band.weight <= 0.0f) {
		return 0.0f;
	}
	return evaluateRange(ratio, band.minRatio, band.maxRatio);
}

PitchScore PitchClassifier::scoreRule(const RuleConfig& rule, const SequenceStats& stats) {
	PitchScore score;
	score.type = rule.type;

	float weightedScore = 0.0f;
	float totalWeight = 0.0f;
	std::array<std::string, 3> positiveEvidence = {};
	std::array<float, 3> positiveScores = { -1.0f, -1.0f, -1.0f };
	std::string strongestPenalty;
	float strongestPenaltyScore = 0.0f;

	const auto applyBand = [&](const char* label, const WeightedBand& band, const Moments& moments) {
		if (!band.enabled || band.weight <= 0.0f) {
			return;
		}

		const float combined = evaluateBand(band, moments);
		weightedScore += combined * band.weight;
		totalWeight += band.weight;

		if (combined >= 0.68f) {
			pushEvidence(positiveEvidence, positiveScores, std::string(label) + "=" + ofToString(moments.mean, 2), combined * band.weight);
		}

		const float penaltyScore = (1.0f - combined) * band.weight;
		if (penaltyScore > strongestPenaltyScore) {
			strongestPenaltyScore = penaltyScore;
			strongestPenalty = std::string(label) + " var=" + ofToString(moments.variance, 3);
		}
	};

	const auto applyContact = [&](const char* label, const ContactBand& band, float ratio) {
		if (!band.enabled || band.weight <= 0.0f) {
			return;
		}

		const float contactScore = evaluateContact(band, ratio);
		weightedScore += contactScore * band.weight;
		totalWeight += band.weight;

		if (contactScore >= 0.68f) {
			pushEvidence(positiveEvidence, positiveScores, std::string(label) + "=" + ofToString(ratio, 2), contactScore * band.weight);
		}

		const float penaltyScore = (1.0f - contactScore) * band.weight;
		if (penaltyScore > strongestPenaltyScore) {
			strongestPenaltyScore = penaltyScore;
			strongestPenalty = std::string(label) + " ratio=" + ofToString(ratio, 2);
		}
	};

	applyBand("thumbCurl", rule.thumbCurl, stats.thumbCurl);
	applyBand("indexCurl", rule.indexCurl, stats.indexCurl);
	applyBand("middleCurl", rule.middleCurl, stats.middleCurl);
	applyBand("ringCurl", rule.ringCurl, stats.ringCurl);
	applyBand("pinkyCurl", rule.pinkyCurl, stats.pinkyCurl);
	applyBand("thumbIndex", rule.thumbIndexDist, stats.thumbIndexDist);
	applyBand("thumbMiddle", rule.thumbMiddleDist, stats.thumbMiddleDist);
	applyBand("thumbBall", rule.thumbBallDistanceGrip, stats.thumbBallDistanceGrip);
	applyBand("IMspread", rule.indexMiddleSpread, stats.indexMiddleSpread);
	applyBand("MRspread", rule.middleRingSpread, stats.middleRingSpread);
	applyBand("RPspread", rule.ringPinkySpread, stats.ringPinkySpread);
	applyBand("spread", rule.fingerSpread, stats.fingerSpread);
	applyBand("palmPitch", rule.palmPitch, stats.palmPitch);
	applyBand("palmYaw", rule.palmYaw, stats.palmYaw);
	applyBand("ballNormal", rule.ballNormalOffset, stats.ballNormalOffset);
	applyBand("handBallPx", rule.handBallDistancePx, stats.handBallDistancePx);
	applyBand("handBallGrip", rule.handBallDistanceGrip, stats.handBallDistanceGrip);
	applyBand("ballSpeed", rule.ballSpeedPxPerSec, stats.ballSpeedPxPerSec);
	applyBand("contacts", rule.contactCount, stats.contactCount);
	applyBand("stability", rule.temporalStability, stats.temporalStability);

	applyContact("thumbTouch", rule.contacts[toIndex(FingerId::Thumb)], stats.touchRatio[toIndex(FingerId::Thumb)]);
	applyContact("indexTouch", rule.contacts[toIndex(FingerId::Index)], stats.touchRatio[toIndex(FingerId::Index)]);
	applyContact("middleTouch", rule.contacts[toIndex(FingerId::Middle)], stats.touchRatio[toIndex(FingerId::Middle)]);
	applyContact("ringTouch", rule.contacts[toIndex(FingerId::Ring)], stats.touchRatio[toIndex(FingerId::Ring)]);
	applyContact("pinkyTouch", rule.contacts[toIndex(FingerId::Pinky)], stats.touchRatio[toIndex(FingerId::Pinky)]);

	score.score = totalWeight > 0.0f ? weightedScore / totalWeight : 0.0f;

	const std::string positives = summarizeEvidence(positiveEvidence);
	if (!positives.empty()) {
		score.reason = positives;
	} else {
		score.reason = "broad pattern match";
	}
	if (!strongestPenalty.empty() && strongestPenaltyScore > 0.40f) {
		score.reason += " | penalty " + strongestPenalty;
	}
	return score;
}

PitchClassifier::Config PitchClassifier::buildDefaultConfig() {
	Config config;

	config.rules[0].type = PitchType::FourSeamFastball;
	config.rules[0].indexCurl = makeBand(0.15f, 0.45f, 1.1f, 0.035f);
	config.rules[0].middleCurl = makeBand(0.15f, 0.45f, 1.1f, 0.035f);
	config.rules[0].thumbIndexDist = makeBand(0.55f, 1.35f, 0.8f, 0.10f);
	config.rules[0].indexMiddleSpread = makeBand(0.55f, 1.05f, 1.2f, 0.08f);
	config.rules[0].middleRingSpread = makeBand(0.24f, 0.72f, 0.6f, 0.06f);
	config.rules[0].contactCount = makeBand(2.0f, 4.4f, 0.8f, 0.50f);
	config.rules[0].temporalStability = makeBand(0.64f, 1.0f, 0.5f, 0.05f);
	config.rules[0].contacts[toIndex(FingerId::Index)] = makeContact(0.55f, 1.0f, 0.8f);
	config.rules[0].contacts[toIndex(FingerId::Middle)] = makeContact(0.55f, 1.0f, 0.8f);

	config.rules[1].type = PitchType::TwoSeamFastball;
	config.rules[1].indexCurl = makeBand(0.18f, 0.48f, 1.0f, 0.04f);
	config.rules[1].middleCurl = makeBand(0.18f, 0.48f, 1.0f, 0.04f);
	config.rules[1].thumbIndexDist = makeBand(0.45f, 1.05f, 0.7f, 0.10f);
	config.rules[1].indexMiddleSpread = makeBand(0.25f, 0.60f, 1.2f, 0.06f);
	config.rules[1].middleRingSpread = makeBand(0.35f, 0.82f, 0.7f, 0.06f);
	config.rules[1].contactCount = makeBand(2.0f, 4.2f, 0.8f, 0.50f);
	config.rules[1].ballNormalOffset = makeBand(0.00f, 0.30f, 0.6f, 0.05f);
	config.rules[1].contacts[toIndex(FingerId::Index)] = makeContact(0.60f, 1.0f, 0.8f);
	config.rules[1].contacts[toIndex(FingerId::Middle)] = makeContact(0.60f, 1.0f, 0.8f);

	config.rules[2].type = PitchType::Sinker;
	config.rules[2].indexCurl = makeBand(0.20f, 0.52f, 0.9f, 0.04f);
	config.rules[2].middleCurl = makeBand(0.20f, 0.52f, 0.9f, 0.04f);
	config.rules[2].ringCurl = makeBand(0.25f, 0.72f, 0.6f, 0.06f);
	config.rules[2].indexMiddleSpread = makeBand(0.20f, 0.56f, 0.8f, 0.06f);
	config.rules[2].ballNormalOffset = makeBand(0.08f, 0.42f, 0.9f, 0.05f);
	config.rules[2].handBallDistanceGrip = makeBand(0.40f, 0.95f, 0.7f, 0.08f);
	config.rules[2].contactCount = makeBand(2.0f, 4.5f, 0.7f, 0.60f);
	config.rules[2].contacts[toIndex(FingerId::Index)] = makeContact(0.55f, 1.0f, 0.6f);
	config.rules[2].contacts[toIndex(FingerId::Middle)] = makeContact(0.50f, 1.0f, 0.6f);
	config.rules[2].contacts[toIndex(FingerId::Ring)] = makeContact(0.15f, 0.75f, 0.5f);

	config.rules[3].type = PitchType::Cutter;
	config.rules[3].indexCurl = makeBand(0.32f, 0.68f, 1.1f, 0.05f);
	config.rules[3].middleCurl = makeBand(0.14f, 0.50f, 0.8f, 0.05f);
	config.rules[3].thumbIndexDist = makeBand(0.22f, 0.78f, 1.0f, 0.08f);
	config.rules[3].indexMiddleSpread = makeBand(0.30f, 0.80f, 1.0f, 0.08f);
	config.rules[3].contactCount = makeBand(2.0f, 4.0f, 0.7f, 0.60f);
	config.rules[3].contacts[toIndex(FingerId::Thumb)] = makeContact(0.20f, 0.90f, 0.5f);
	config.rules[3].contacts[toIndex(FingerId::Index)] = makeContact(0.60f, 1.0f, 0.9f);

	config.rules[4].type = PitchType::Slider;
	config.rules[4].indexCurl = makeBand(0.45f, 0.85f, 1.2f, 0.06f);
	config.rules[4].middleCurl = makeBand(0.20f, 0.62f, 0.8f, 0.05f);
	config.rules[4].thumbIndexDist = makeBand(0.28f, 0.90f, 1.0f, 0.08f);
	config.rules[4].indexMiddleSpread = makeBand(0.18f, 0.60f, 0.8f, 0.06f);
	config.rules[4].ballNormalOffset = makeBand(-0.10f, 0.20f, 0.6f, 0.05f);
	config.rules[4].contactCount = makeBand(2.0f, 3.6f, 0.6f, 0.60f);
	config.rules[4].contacts[toIndex(FingerId::Index)] = makeContact(0.60f, 1.0f, 1.0f);
	config.rules[4].contacts[toIndex(FingerId::Middle)] = makeContact(0.20f, 0.90f, 0.4f);

	config.rules[5].type = PitchType::Curveball;
	config.rules[5].indexCurl = makeBand(0.45f, 0.88f, 1.0f, 0.06f);
	config.rules[5].middleCurl = makeBand(0.50f, 0.92f, 1.2f, 0.06f);
	config.rules[5].ringCurl = makeBand(0.25f, 0.78f, 0.7f, 0.07f);
	config.rules[5].thumbIndexDist = makeBand(0.18f, 0.72f, 0.8f, 0.07f);
	config.rules[5].ballNormalOffset = makeBand(-0.35f, 0.14f, 0.8f, 0.05f);
	config.rules[5].contactCount = makeBand(2.0f, 4.0f, 0.7f, 0.60f);
	config.rules[5].contacts[toIndex(FingerId::Middle)] = makeContact(0.45f, 1.0f, 0.8f);
	config.rules[5].contacts[toIndex(FingerId::Ring)] = makeContact(0.20f, 0.90f, 0.5f);

	config.rules[6].type = PitchType::KnuckleCurve;
	config.rules[6].indexCurl = makeBand(0.60f, 1.0f, 1.2f, 0.07f);
	config.rules[6].middleCurl = makeBand(0.55f, 0.95f, 1.0f, 0.07f);
	config.rules[6].thumbIndexDist = makeBand(0.15f, 0.55f, 0.9f, 0.07f);
	config.rules[6].indexMiddleSpread = makeBand(0.18f, 0.52f, 0.6f, 0.05f);
	config.rules[6].ballNormalOffset = makeBand(-0.30f, 0.12f, 0.8f, 0.05f);
	config.rules[6].contactCount = makeBand(1.5f, 3.5f, 0.7f, 0.60f);
	config.rules[6].contacts[toIndex(FingerId::Thumb)] = makeContact(0.20f, 1.0f, 0.4f);
	config.rules[6].contacts[toIndex(FingerId::Index)] = makeContact(0.15f, 0.80f, 0.5f);

	config.rules[7].type = PitchType::Sweeper;
	config.rules[7].indexCurl = makeBand(0.38f, 0.82f, 1.0f, 0.06f);
	config.rules[7].middleCurl = makeBand(0.20f, 0.62f, 0.8f, 0.05f);
	config.rules[7].indexMiddleSpread = makeBand(0.42f, 0.95f, 1.2f, 0.08f);
	config.rules[7].palmYaw = makeBand(0.12f, 0.85f, 0.7f, 0.10f);
	config.rules[7].ballNormalOffset = makeBand(-0.05f, 0.24f, 0.6f, 0.05f);
	config.rules[7].contactCount = makeBand(2.0f, 4.0f, 0.5f, 0.60f);
	config.rules[7].contacts[toIndex(FingerId::Index)] = makeContact(0.50f, 1.0f, 0.8f);
	config.rules[7].contacts[toIndex(FingerId::Middle)] = makeContact(0.20f, 0.85f, 0.4f);

	config.rules[8].type = PitchType::Changeup;
	config.rules[8].indexCurl = makeBand(0.28f, 0.76f, 0.7f, 0.06f);
	config.rules[8].middleCurl = makeBand(0.28f, 0.76f, 0.7f, 0.06f);
	config.rules[8].ringCurl = makeBand(0.34f, 0.84f, 1.0f, 0.06f);
	config.rules[8].pinkyCurl = makeBand(0.24f, 0.80f, 0.9f, 0.06f);
	config.rules[8].middleRingSpread = makeBand(0.18f, 0.65f, 0.8f, 0.06f);
	config.rules[8].ringPinkySpread = makeBand(0.12f, 0.58f, 0.8f, 0.06f);
	config.rules[8].contactCount = makeBand(3.0f, 5.0f, 1.1f, 0.70f);
	config.rules[8].contacts[toIndex(FingerId::Ring)] = makeContact(0.35f, 1.0f, 0.8f);
	config.rules[8].contacts[toIndex(FingerId::Pinky)] = makeContact(0.30f, 1.0f, 0.8f);

	config.rules[9].type = PitchType::Splitter;
	config.rules[9].indexCurl = makeBand(0.15f, 0.50f, 0.8f, 0.05f);
	config.rules[9].middleCurl = makeBand(0.15f, 0.50f, 0.8f, 0.05f);
	config.rules[9].indexMiddleSpread = makeBand(0.90f, 1.75f, 1.5f, 0.12f);
	config.rules[9].middleRingSpread = makeBand(0.18f, 0.60f, 0.6f, 0.06f);
	config.rules[9].ringPinkySpread = makeBand(0.10f, 0.46f, 0.5f, 0.06f);
	config.rules[9].contactCount = makeBand(2.0f, 3.6f, 0.6f, 0.60f);
	config.rules[9].contacts[toIndex(FingerId::Index)] = makeContact(0.50f, 1.0f, 0.7f);
	config.rules[9].contacts[toIndex(FingerId::Middle)] = makeContact(0.50f, 1.0f, 0.7f);

	config.rules[10].type = PitchType::Forkball;
	config.rules[10].indexCurl = makeBand(0.28f, 0.70f, 0.7f, 0.06f);
	config.rules[10].middleCurl = makeBand(0.28f, 0.70f, 0.7f, 0.06f);
	config.rules[10].indexMiddleSpread = makeBand(0.82f, 1.60f, 1.2f, 0.12f);
	config.rules[10].thumbMiddleDist = makeBand(0.70f, 1.45f, 0.8f, 0.12f);
	config.rules[10].handBallDistanceGrip = makeBand(0.55f, 1.20f, 0.8f, 0.10f);
	config.rules[10].ballNormalOffset = makeBand(0.05f, 0.40f, 0.7f, 0.06f);
	config.rules[10].contactCount = makeBand(2.0f, 3.5f, 0.6f, 0.60f);
	config.rules[10].contacts[toIndex(FingerId::Index)] = makeContact(0.40f, 1.0f, 0.6f);
	config.rules[10].contacts[toIndex(FingerId::Middle)] = makeContact(0.40f, 1.0f, 0.6f);

	config.rules[11].type = PitchType::Knuckleball;
	config.rules[11].indexCurl = makeBand(0.70f, 1.0f, 1.2f, 0.08f);
	config.rules[11].middleCurl = makeBand(0.70f, 1.0f, 1.2f, 0.08f);
	config.rules[11].ringCurl = makeBand(0.25f, 0.92f, 0.4f, 0.08f);
	config.rules[11].thumbIndexDist = makeBand(0.15f, 0.65f, 0.7f, 0.08f);
	config.rules[11].indexMiddleSpread = makeBand(0.18f, 0.65f, 0.6f, 0.08f);
	config.rules[11].contactCount = makeBand(1.0f, 3.0f, 0.8f, 0.60f);
	config.rules[11].contacts[toIndex(FingerId::Thumb)] = makeContact(0.20f, 1.0f, 0.5f);
	config.rules[11].contacts[toIndex(FingerId::Index)] = makeContact(0.15f, 0.85f, 0.5f);
	config.rules[11].contacts[toIndex(FingerId::Middle)] = makeContact(0.15f, 0.85f, 0.5f);

	return config;
}

void PitchClassifier::pushEvidence(
	std::array<std::string, 3>& evidence,
	std::array<float, 3>& evidenceScores,
	const std::string& text,
	float score
) {
	for (std::size_t i = 0; i < evidence.size(); ++i) {
		if (score > evidenceScores[i]) {
			for (std::size_t shift = evidence.size() - 1; shift > i; --shift) {
				evidence[shift] = evidence[shift - 1];
				evidenceScores[shift] = evidenceScores[shift - 1];
			}
			evidence[i] = text;
			evidenceScores[i] = score;
			return;
		}
	}
}

}
