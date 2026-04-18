#include "FeatureExtractor.h"
#include <numeric>
#include <vector>

namespace baseball {

namespace {

constexpr std::array<std::array<int, 4>, kFingerCount> kFingerJointIndices = {{
	{{ 1, 2, 3, 4 }},
	{{ 5, 6, 7, 8 }},
	{{ 9, 10, 11, 12 }},
	{{ 13, 14, 15, 16 }},
	{{ 17, 18, 19, 20 }}
}};

constexpr std::array<int, kFingerCount> kFingerTipIndices = { 4, 8, 12, 16, 20 };

float average(const std::vector<float>& values) {
	if (values.empty()) {
		return 0.0f;
	}
	return std::accumulate(values.begin(), values.end(), 0.0f) / static_cast<float>(values.size());
}

float average(const std::deque<float>& values) {
	if (values.empty()) {
		return 0.0f;
	}
	return std::accumulate(values.begin(), values.end(), 0.0f) / static_cast<float>(values.size());
}

float safeDistance(const glm::vec3& a, const glm::vec3& b) {
	return glm::length(a - b);
}

}

GripFeatures FeatureExtractor::extract(const HandState* hand, const BallState& ball, const GripContext& context, double timestampSec) {
	(void)timestampSec;

	GripFeatures features;
	if (!hand || !hand->detected) {
		reset();
		return features;
	}

	features.handQualityScore = hand->qualityScore;
	features.handPresenceScore = hand->presenceScore;
	features.ballConfidence = ball.confidence;
	features.contactCount = context.contactCount;
	features.touchingBall = context.touchingBall;
	features.fingerBallDistancePx = context.fingerBallDistancePx;
	features.usingVirtualBall = context.usingVirtualBall;
	features.ballNormalOffset = context.ballPalmNormalOffset;
	features.palmPitch = std::atan2(hand->palmNormal.y, hand->palmNormal.z);
	features.palmYaw = std::atan2(hand->palmNormal.x, hand->palmNormal.z);

	int validLandmarkCount = 0;
	std::vector<float> landmarkMotion;
	landmarkMotion.reserve(kHandLandmarkCount);

	for (const auto& landmark : hand->landmarks) {
		if (!landmark.valid) {
			continue;
		}

		validLandmarkCount++;
		landmarkMotion.push_back(landmark.motion);
	}

	features.missingLandmarkCount = static_cast<int>(kHandLandmarkCount) - validLandmarkCount;
	features.missingLandmarks = features.missingLandmarkCount > config_.maxMissingLandmarks;
	features.meanLandmarkMotion = average(landmarkMotion);

	if (landmarkMotion.size() > 1) {
		float squaredError = 0.0f;
		for (float motion : landmarkMotion) {
			const float delta = motion - features.meanLandmarkMotion;
			squaredError += delta * delta;
		}
		features.landmarkMotionJitter = std::sqrt(squaredError / static_cast<float>(landmarkMotion.size()));
	}

	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		const auto& indices = kFingerJointIndices[finger];
		const glm::vec3 a = hand->landmarks[indices[0]].grip;
		const glm::vec3 b = hand->landmarks[indices[1]].grip;
		const glm::vec3 c = hand->landmarks[indices[2]].grip;
		const glm::vec3 d = hand->landmarks[indices[3]].grip;
		const float curl = computeCurl(a, b, c, d);
		const glm::vec3 fingertipGrip = hand->landmarks[kFingerTipIndices[finger]].grip;
		features.fingerCurl[finger] = curl;
		features.fingerCurled[finger] = curl >= config_.fingerCurledThreshold;
		features.fingerBallDistanceGrip[finger] = safeDistance(fingertipGrip, context.ballGripPosition);
		features.fingerToBallGrip[finger] = context.ballGripPosition - fingertipGrip;
	}

	features.thumbCurl = features.fingerCurl[toIndex(FingerId::Thumb)];
	features.indexCurl = features.fingerCurl[toIndex(FingerId::Index)];
	features.middleCurl = features.fingerCurl[toIndex(FingerId::Middle)];
	features.ringCurl = features.fingerCurl[toIndex(FingerId::Ring)];
	features.pinkyCurl = features.fingerCurl[toIndex(FingerId::Pinky)];

	const glm::vec3 thumbTip = hand->landmarks[kFingerTipIndices[toIndex(FingerId::Thumb)]].grip;
	const glm::vec3 indexTip = hand->landmarks[kFingerTipIndices[toIndex(FingerId::Index)]].grip;
	const glm::vec3 middleTip = hand->landmarks[kFingerTipIndices[toIndex(FingerId::Middle)]].grip;
	const glm::vec3 ringTip = hand->landmarks[kFingerTipIndices[toIndex(FingerId::Ring)]].grip;
	const glm::vec3 pinkyTip = hand->landmarks[kFingerTipIndices[toIndex(FingerId::Pinky)]].grip;

	features.thumbIndexDist = safeDistance(thumbTip, indexTip);
	features.thumbMiddleDist = safeDistance(thumbTip, middleTip);
	features.thumbRingDist = safeDistance(thumbTip, ringTip);
	features.thumbPinkyDist = safeDistance(thumbTip, pinkyTip);
	features.thumbBallDistanceGrip = safeDistance(thumbTip, context.ballGripPosition);
	features.indexMiddleSpread = safeDistance(indexTip, middleTip);
	features.middleRingSpread = safeDistance(middleTip, ringTip);
	features.ringPinkySpread = safeDistance(ringTip, pinkyTip);
	features.adjacentSpread[0] = features.thumbIndexDist;
	features.adjacentSpread[1] = features.indexMiddleSpread;
	features.adjacentSpread[2] = features.middleRingSpread;
	features.adjacentSpread[3] = features.ringPinkySpread;
	features.fingerSpread = features.indexMiddleSpread + features.middleRingSpread + features.ringPinkySpread;
	features.handBallDistanceGrip = glm::length(context.ballGripPosition);
	features.ballOffsetFromPalmGrip = context.ballGripPosition;

	if (context.ballTracked) {
		features.handBallDistancePx = glm::distance(glm::vec2(hand->palmCenterPixel), context.ballImagePosition);
		features.ballOffsetFromPalmPx = context.ballImagePosition - glm::vec2(hand->palmCenterPixel);
		features.ballSpeedPxPerSec = glm::length(ball.velocityPxPerSec);
	} else {
		features.handBallDistancePx = 0.0f;
		features.ballOffsetFromPalmPx = glm::vec2(0.0f);
	}

	float curlDelta = 0.0f;
	float contactAgreement = 1.0f;
	float ballDisplacement = 0.0f;

	if (hasPreviousFrame_) {
		for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
			curlDelta += std::abs(features.fingerCurl[finger] - previousCurl_[finger]);
			if (features.touchingBall[finger] != previousContacts_[finger]) {
				contactAgreement -= 1.0f / static_cast<float>(kFingerCount);
			}
		}
		curlDelta /= static_cast<float>(kFingerCount);

		if (context.ballTracked && previousBallTracked_) {
			ballDisplacement = glm::distance(context.ballImagePosition, previousBallCenterPx_);
		} else if (context.usingVirtualBall && previousUsingVirtualBall_) {
			ballDisplacement = glm::distance(context.ballGripPosition, previousBallGripPosition_) * config_.virtualBallDisplacementScale;
		}
	}

	const float motionScore = normalizedScore(features.meanLandmarkMotion, 0.0f, config_.maxMeanLandmarkMotion);
	const float jitterScore = normalizedScore(features.landmarkMotionJitter, 0.0f, config_.maxLandmarkJitter);
	const float curlScore = normalizedScore(curlDelta, 0.0f, config_.maxCurlDelta);
	const float ballScore = normalizedScore(ballDisplacement, 0.0f, config_.maxBallDisplacementPx);
	const float confidenceScore = ofClamp((features.handQualityScore + features.handPresenceScore + (context.ballTracked ? ball.confidence : 1.0f)) / (context.ballTracked ? 3.0f : 2.0f), 0.0f, 1.0f);

	features.contactStability = ofClamp(contactAgreement, 0.0f, 1.0f);
	const float rawStability = (motionScore * 0.30f) + (jitterScore * 0.15f) + (curlScore * 0.20f) + (ballScore * 0.15f) + (features.contactStability * 0.10f) + (confidenceScore * 0.10f);
	stabilityWindow_.push_back(rawStability);
	while (static_cast<int>(stabilityWindow_.size()) > std::max(config_.temporalWindowSize, 1)) {
		stabilityWindow_.pop_front();
	}
	features.temporalStability = average(stabilityWindow_);

	features.lowConfidence = features.handQualityScore < config_.minHandQuality
		|| features.handPresenceScore < config_.minPresenceScore
		|| (context.ballTracked && ball.confidence < config_.minBallConfidence);
	features.unstableTracking = features.meanLandmarkMotion > config_.maxMeanLandmarkMotion
		|| features.landmarkMotionJitter > config_.maxLandmarkJitter
		|| features.temporalStability < config_.minTemporalStability;

	if (!features.lowConfidence && !features.missingLandmarks && !features.unstableTracking && hand->valid) {
		stableFrames_++;
	} else {
		stableFrames_ = 0;
	}

	features.stableFrames = stableFrames_;
	features.stable = stableFrames_ >= config_.minStableFrames;
	features.valid = hand->valid && !features.lowConfidence && !features.missingLandmarks;

	hasPreviousFrame_ = true;
	previousCurl_ = features.fingerCurl;
	previousContacts_ = features.touchingBall;
	previousBallCenterPx_ = context.ballImagePosition;
	previousBallGripPosition_ = context.ballGripPosition;
	previousBallTracked_ = context.ballTracked;
	previousUsingVirtualBall_ = context.usingVirtualBall;
	return features;
}

void FeatureExtractor::reset() {
	stabilityWindow_.clear();
	previousCurl_.fill(0.0f);
	previousContacts_.fill(false);
	previousBallCenterPx_ = glm::vec2(0.0f);
	previousBallGripPosition_ = glm::vec3(0.0f);
	hasPreviousFrame_ = false;
	previousBallTracked_ = false;
	previousUsingVirtualBall_ = false;
	stableFrames_ = 0;
}

FeatureExtractor::Config& FeatureExtractor::getConfig() {
	return config_;
}

const FeatureExtractor::Config& FeatureExtractor::getConfig() const {
	return config_;
}

float FeatureExtractor::computeCurl(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d) {
	const float angle1 = segmentAngle(a, b, c);
	const float angle2 = segmentAngle(b, c, d);
	const float curl1 = 1.0f - (angle1 / glm::pi<float>());
	const float curl2 = 1.0f - (angle2 / glm::pi<float>());
	return ofClamp((curl1 + curl2) * 0.5f, 0.0f, 1.0f);
}

float FeatureExtractor::segmentAngle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
	const glm::vec3 ab = a - b;
	const glm::vec3 cb = c - b;
	const float abLength = glm::length(ab);
	const float cbLength = glm::length(cb);
	if (abLength < 1e-5f || cbLength < 1e-5f) {
		return 0.0f;
	}
	const float dot = ofClamp(glm::dot(ab / abLength, cb / cbLength), -1.0f, 1.0f);
	return std::acos(dot);
}

float FeatureExtractor::normalizedScore(float value, float good, float bad) {
	if (bad <= good) {
		return value <= good ? 1.0f : 0.0f;
	}
	return 1.0f - ofClamp((value - good) / (bad - good), 0.0f, 1.0f);
}

}
