#include "GripContext.h"

namespace baseball {

namespace {

constexpr std::array<int, kFingerCount> kTipIndices = { 4, 8, 12, 16, 20 };

glm::vec3 fingertipCentroidGrip(const HandState& hand) {
	glm::vec3 total(0.0f);
	for (int index : kTipIndices) {
		total += hand.landmarks[index].grip;
	}
	return total / static_cast<float>(kFingerCount);
}

glm::vec2 fingertipPixel(const HandState& hand, std::size_t fingerIndex) {
	return glm::vec2(hand.landmarks[kTipIndices[fingerIndex]].pixel);
}

}

GripContext GripContextSystem::update(const HandState* hand, const BallState& ballState) {
	GripContext context;
	if (!hand || !hand->valid) {
		return context;
	}

	if (ballState.detected) {
		context.ballTracked = true;
		context.ballImagePosition = ballState.centerPx;
		context.ballRadiusPx = ballState.radiusPx;
	} else {
		context.usingVirtualBall = true;
		glm::vec3 virtualBall = fingertipCentroidGrip(*hand);
		if (hasVirtualBall_) {
			virtualBall = glm::mix(smoothedVirtualBall_, virtualBall, config_.virtualBallSmoothing);
		}
		smoothedVirtualBall_ = virtualBall;
		hasVirtualBall_ = true;
		context.ballGripPosition = virtualBall;
	}

	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		const glm::vec2 tipPixel = fingertipPixel(*hand, finger);
		if (context.ballTracked) {
			const float distancePx = glm::distance(tipPixel, context.ballImagePosition);
			context.fingerBallDistancePx[finger] = distancePx;
			context.touchingBall[finger] = distancePx <= (context.ballRadiusPx * config_.contactDistanceScale + config_.contactPaddingPx);
		} else {
			const glm::vec3 tipGrip = hand->landmarks[kTipIndices[finger]].grip;
			const float distanceGrip = glm::distance(tipGrip, context.ballGripPosition);
			context.fingerBallDistancePx[finger] = distanceGrip * 100.0f;
			context.touchingBall[finger] = distanceGrip <= config_.virtualBallRadiusGrip;
		}

		if (context.touchingBall[finger]) {
			context.contactCount++;
		}
	}

	if (context.ballTracked) {
		glm::vec3 ballGripAccum(0.0f);
		int samples = 0;
		for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
			if (context.touchingBall[finger]) {
				ballGripAccum += hand->landmarks[kTipIndices[finger]].grip;
				samples++;
			}
		}
		context.ballGripPosition = samples > 0 ? ballGripAccum / static_cast<float>(samples) : fingertipCentroidGrip(*hand);
	}

	context.ballPalmNormalOffset = context.ballGripPosition.z;
	return context;
}

void GripContextSystem::reset() {
	smoothedVirtualBall_ = glm::vec3(0.0f);
	hasVirtualBall_ = false;
}

GripContextSystem::Config& GripContextSystem::getConfig() {
	return config_;
}

const GripContextSystem::Config& GripContextSystem::getConfig() const {
	return config_;
}

}
