#include "GripAnalyzer.h"

namespace baseball {

namespace {

constexpr int kThumbIndices[4] = { 1, 2, 3, 4 };
constexpr int kIndexIndices[4] = { 5, 6, 7, 8 };
constexpr int kMiddleIndices[4] = { 9, 10, 11, 12 };
constexpr int kRingIndices[4] = { 13, 14, 15, 16 };
constexpr int kPinkyIndices[4] = { 17, 18, 19, 20 };

glm::vec3 pointAt(const HandState& hand, const int indices[4], int offset) {
	return hand.landmarks[indices[offset]].grip;
}

}

GripFeatures GripAnalyzer::analyze(const HandState* hand, const GripContext& context) const {
	GripFeatures features;
	if (!hand || !hand->valid) {
		return features;
	}

	features.valid = true;
	features.thumbCurl = computeCurl(pointAt(*hand, kThumbIndices, 0), pointAt(*hand, kThumbIndices, 1), pointAt(*hand, kThumbIndices, 2), pointAt(*hand, kThumbIndices, 3));
	features.indexCurl = computeCurl(pointAt(*hand, kIndexIndices, 0), pointAt(*hand, kIndexIndices, 1), pointAt(*hand, kIndexIndices, 2), pointAt(*hand, kIndexIndices, 3));
	features.middleCurl = computeCurl(pointAt(*hand, kMiddleIndices, 0), pointAt(*hand, kMiddleIndices, 1), pointAt(*hand, kMiddleIndices, 2), pointAt(*hand, kMiddleIndices, 3));
	features.ringCurl = computeCurl(pointAt(*hand, kRingIndices, 0), pointAt(*hand, kRingIndices, 1), pointAt(*hand, kRingIndices, 2), pointAt(*hand, kRingIndices, 3));
	features.pinkyCurl = computeCurl(pointAt(*hand, kPinkyIndices, 0), pointAt(*hand, kPinkyIndices, 1), pointAt(*hand, kPinkyIndices, 2), pointAt(*hand, kPinkyIndices, 3));

	const glm::vec3 thumbTip = pointAt(*hand, kThumbIndices, 3);
	const glm::vec3 indexTip = pointAt(*hand, kIndexIndices, 3);
	const glm::vec3 middleTip = pointAt(*hand, kMiddleIndices, 3);
	const glm::vec3 ringTip = pointAt(*hand, kRingIndices, 3);
	const glm::vec3 pinkyTip = pointAt(*hand, kPinkyIndices, 3);

	features.thumbIndexDist = glm::distance(thumbTip, indexTip);
	features.thumbMiddleDist = glm::distance(thumbTip, middleTip);
	features.indexMiddleSpread = glm::distance(indexTip, middleTip);
	features.middleRingSpread = glm::distance(middleTip, ringTip);
	features.ringPinkySpread = glm::distance(ringTip, pinkyTip);
	features.fingerSpread = features.indexMiddleSpread + features.middleRingSpread + features.ringPinkySpread;

	features.palmPitch = std::atan2(hand->palmNormal.y, hand->palmNormal.z);
	features.palmYaw = std::atan2(hand->palmNormal.x, hand->palmNormal.z);
	features.ballNormalOffset = context.ballPalmNormalOffset;
	features.contactCount = context.contactCount;
	features.touchingBall = context.touchingBall;
	return features;
}

GripAnalyzer::Config& GripAnalyzer::getConfig() {
	return config_;
}

const GripAnalyzer::Config& GripAnalyzer::getConfig() const {
	return config_;
}

float GripAnalyzer::computeCurl(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d) {
	const float angle1 = segmentAngle(a, b, c);
	const float angle2 = segmentAngle(b, c, d);
	const float curl1 = 1.0f - (angle1 / glm::pi<float>());
	const float curl2 = 1.0f - (angle2 / glm::pi<float>());
	return ofClamp((curl1 + curl2) * 0.5f, 0.0f, 1.0f);
}

float GripAnalyzer::segmentAngle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
	const glm::vec3 ab = glm::normalize(a - b);
	const glm::vec3 cb = glm::normalize(c - b);
	const float dot = ofClamp(glm::dot(ab, cb), -1.0f, 1.0f);
	return std::acos(dot);
}

}
