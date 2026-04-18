#include "TemporalGripBuffer.h"

namespace baseball {

void TemporalGripBuffer::setup(const Config& config) {
	config_ = config;
	reset();
}

void TemporalGripBuffer::setup() {
	setup(Config());
}

void TemporalGripBuffer::reset() {
	sequence_ = GripSequence();
	sequence_.sequenceId = "live_0";
	sequence_.createdAt = ofGetTimestampString("%Y-%m-%dT%H:%M:%S%z");
	sequence_.samples.reserve(config_.maxSamples);
}

void TemporalGripBuffer::update(
	const HandState* hand,
	const BallState& ball,
	const GripFeatures& features,
	double timestampSec,
	std::uint64_t frameIndex
) {
	if (sequence_.samples.empty()) {
		sequence_.sequenceId = "live_" + ofToString(sequenceCounter_++);
		sequence_.createdAt = ofGetTimestampString("%Y-%m-%dT%H:%M:%S%z");
		sequence_.startTimestampSec = timestampSec;
	}

	sequence_.endTimestampSec = timestampSec;
	sequence_.samples.push_back(buildSample(hand, ball, features, timestampSec, frameIndex));
	trimToWindow();
	refreshStats();
}

const GripSequence& TemporalGripBuffer::getSequence() const {
	return sequence_;
}

GripSample TemporalGripBuffer::buildSample(
	const HandState* hand,
	const BallState& ball,
	const GripFeatures& features,
	double timestampSec,
	std::uint64_t frameIndex
) const {
	GripSample sample;
	sample.frameIndex = frameIndex;
	sample.timestampSec = timestampSec;
	sample.ballDetected = ball.detected;
	sample.ballStable = ball.stable;
	sample.ballConfidence = ball.confidence;
	sample.ballRadiusPx = ball.radiusPx;
	sample.ballPositionPx = ball.centerPx;
	sample.features = features;
	sample.usingVirtualBall = features.usingVirtualBall;

	if (!hand) {
		sample.keep = false;
		sample.rejectionReasons.push_back("hand_missing");
		return sample;
	}

	sample.handDetected = hand->detected;
	sample.handValid = hand->valid;
	sample.isRightHand = hand->isRightHand;
	sample.handQualityScore = hand->qualityScore;
	sample.handPresenceScore = hand->presenceScore;
	sample.palmCenterPixel = hand->palmCenterPixel;
	sample.palmCenterWorld = hand->palmCenterWorld;
	sample.palmNormal = hand->palmNormal;
	sample.landmarks = hand->landmarks;

	sample.keep = hand->detected
		&& hand->valid
		&& features.valid
		&& !features.lowConfidence
		&& !features.unstableTracking
		&& !features.missingLandmarks
		&& (!config_.requireStableFeatures || features.stable)
		&& (!config_.requireBallOrVirtualBall || ball.detected || features.usingVirtualBall);

	if (!sample.keep) {
		if (!hand->detected) {
			sample.rejectionReasons.push_back("hand_not_detected");
		}
		if (!hand->valid) {
			sample.rejectionReasons.push_back("hand_invalid");
		}
		if (features.lowConfidence) {
			sample.rejectionReasons.push_back("low_confidence");
		}
		if (features.unstableTracking) {
			sample.rejectionReasons.push_back("unstable_tracking");
		}
		if (features.missingLandmarks) {
			sample.rejectionReasons.push_back("missing_landmarks");
		}
		if (config_.requireStableFeatures && !features.stable) {
			sample.rejectionReasons.push_back("features_not_stable");
		}
		if (config_.requireBallOrVirtualBall && !ball.detected && !features.usingVirtualBall) {
			sample.rejectionReasons.push_back("ball_missing");
		}
	}

	return sample;
}

void TemporalGripBuffer::trimToWindow() {
	while (sequence_.samples.size() > config_.maxSamples) {
		sequence_.samples.erase(sequence_.samples.begin());
	}
	if (!sequence_.samples.empty()) {
		sequence_.startTimestampSec = sequence_.samples.front().timestampSec;
	}
}

void TemporalGripBuffer::refreshStats() {
	sequence_.totalFrames = sequence_.samples.size();
	sequence_.keptFrames = 0;
	for (const auto& sample : sequence_.samples) {
		if (sample.keep) {
			sequence_.keptFrames++;
		}
	}
	sequence_.rejectedFrames = sequence_.totalFrames - sequence_.keptFrames;
}

}
