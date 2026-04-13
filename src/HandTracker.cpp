#include "HandTracker.h"
#include "ofxMediaPipeHand.h"

namespace baseball {

namespace {

constexpr std::array<int, kFingerCount> kFingerTipIndices = { 4, 8, 12, 16, 20 };

float scoreRange(float value, float minValue, float maxValue) {
	if (value <= minValue) {
		return 0.0f;
	}
	if (value >= maxValue) {
		return 1.0f;
	}
	return ofMap(value, minValue, maxValue, 0.0f, 1.0f, true);
}

float scoreInside(float value, float minValue, float maxValue, float falloff) {
	if (value >= minValue && value <= maxValue) {
		return 1.0f;
	}
	if (value < minValue) {
		return ofMap(value, minValue - falloff, minValue, 0.0f, 1.0f, true);
	}
	return ofMap(value, maxValue, maxValue + falloff, 1.0f, 0.0f, true);
}

}

void HandTracker::setup(int width, int height) {
	setup(width, height, Config());
}

void HandTracker::setup(int width, int height, const Config& config) {
	frameWidth_ = width;
	frameHeight_ = height;
	config_ = config;
	mediaPipeTracker_ = std::make_shared<ofx::MediaPipe::HandTracker>();

	ofx::MediaPipe::HandTracker::HandSettings settings;
	settings.runningMode = ofx::MediaPipe::Tracker::MODE_VIDEO;
	settings.maxNum = config_.maxHands;
	settings.minDetectionConfidence = config_.minDetectionConfidence;
	settings.minPresenceConfidence = config_.minPresenceConfidence;
	settings.minTrackingConfidence = config_.minTrackingConfidence;
	mediaPipeTracker_->setup(settings);
	mediaPipeTracker_->getParams().getBool("DrawFingers").set(false);
	mediaPipeTracker_->getParams().getBool("DrawFingerInfo").set(false);
	mediaPipeTracker_->getParams().getFloat("PosSmoothPct").set(0.12f);
}

void HandTracker::update(const ofPixels& pixels, float dt) {
	if (!mediaPipeTracker_) {
		return;
	}

	lastDt_ = dt > 0.0f ? dt : lastDt_;
	mediaPipeTracker_->process(const_cast<ofPixels&>(pixels));
	updateTrackedHands(lastDt_);
}

void HandTracker::reset() {
	hands_.clear();
	historyById_.clear();
}

const std::vector<HandState>& HandTracker::getHands() const {
	return hands_;
}

const HandState* HandTracker::getPrimaryHand() const {
	if (hands_.empty()) {
		return nullptr;
	}

	const HandState* best = nullptr;
	for (const auto& hand : hands_) {
		if (!hand.valid) {
			continue;
		}
		if (!best) {
			best = &hand;
			continue;
		}
		if (config_.preferRightHand && hand.isRightHand != best->isRightHand) {
			if (hand.isRightHand) {
				best = &hand;
			}
			continue;
		}
		if (hand.qualityScore > best->qualityScore) {
			best = &hand;
		}
	}

	return best ? best : &hands_.front();
}

float HandTracker::getProcessingFps() const {
	return mediaPipeTracker_ ? mediaPipeTracker_->getFps() : 0.0f;
}

HandTracker::Config& HandTracker::getConfig() {
	return config_;
}

const HandTracker::Config& HandTracker::getConfig() const {
	return config_;
}

void HandTracker::updateTrackedHands(float dt) {
	hands_.clear();
	if (!mediaPipeTracker_) {
		return;
	}

	auto& sourceHands = mediaPipeTracker_->getHands();
	hands_.reserve(sourceHands.size());

	for (auto& hand : sourceHands) {
		if (!hand) {
			continue;
		}
		auto& history = historyById_[hand->ID];
		history.missingFrames = 0;
		hands_.push_back(buildHandState(hand, dt, history));
	}

	for (auto& [id, history] : historyById_) {
		bool found = false;
		for (const auto& hand : hands_) {
			if (hand.trackerId == id) {
				found = true;
				break;
			}
		}
		if (!found) {
			history.missingFrames++;
			history.stableFrames = 0;
		}
	}

	pruneHistories();
}

HandState HandTracker::buildHandState(const std::shared_ptr<ofx::MediaPipe::Hand>& source, float dt, HandHistory& history) {
	HandState state;
	state.detected = true;
	state.trackerId = source->ID;
	state.isRightHand = source->handed == ofx::MediaPipe::Hand::RIGHT;

	if (source->keypoints.size() < kHandLandmarkCount) {
		return state;
	}

	const auto& wrist = source->keypoints[ofx::MediaPipe::Hand::WRIST];
	const auto& indexMcp = source->keypoints[ofx::MediaPipe::Hand::INDEX_FINGER_MCP];
	const auto& middleMcp = source->keypoints[ofx::MediaPipe::Hand::MIDDLE_FINGER_MCP];
	const auto& pinkyMcp = source->keypoints[ofx::MediaPipe::Hand::PINKY_MCP];

	state.palmCenterPixel = (wrist.pos + indexMcp.pos + middleMcp.pos + pinkyMcp.pos) * 0.25f;
	state.palmCenterWorld = (wrist.posWorld + indexMcp.posWorld + middleMcp.posWorld + pinkyMcp.posWorld) * 0.25f;

	const glm::vec3 palmSide = safeNormalize(indexMcp.posWorld - pinkyMcp.posWorld, glm::vec3(1.0f, 0.0f, 0.0f));
	const glm::vec3 palmUp = safeNormalize(middleMcp.posWorld - wrist.posWorld, glm::vec3(0.0f, 1.0f, 0.0f));
	glm::vec3 palmNormal = safeNormalize(glm::cross(palmSide, palmUp), glm::vec3(0.0f, 0.0f, 1.0f));
	if (!state.isRightHand) {
		palmNormal *= -1.0f;
	}

	state.palmSide = palmSide;
	state.palmUp = safeNormalize(glm::cross(palmNormal, palmSide), glm::vec3(0.0f, 1.0f, 0.0f));
	state.palmNormal = safeNormalize(palmNormal, glm::vec3(0.0f, 0.0f, 1.0f));
	state.palmScale = std::max(glm::distance(indexMcp.posWorld, pinkyMcp.posWorld), 0.001f);

	float boundsHits = 0.0f;
	float accumulatedMotion = 0.0f;
	float fingertipSpread = 0.0f;

	for (std::size_t i = 0; i < kHandLandmarkCount; ++i) {
		const auto& sourcePoint = source->keypoints[i];
		glm::vec3 normalized = sourcePoint.posN;
		glm::vec3 world = sourcePoint.posWorld;

		float jump = 0.0f;
		if (history.initialized) {
			jump = glm::distance(history.normalized[i], normalized);
			float alpha = ofMap(jump, 0.0f, config_.maxLandmarkJumpNormalized, config_.minSmoothingAlpha, config_.maxSmoothingAlpha, true);
			normalized = glm::mix(history.normalized[i], normalized, alpha);
			world = glm::mix(history.world[i], world, alpha);
		}

		history.normalized[i] = normalized;
		history.world[i] = world;

		auto& sample = state.landmarks[i];
		sample.pixel = glm::vec3(normalized.x * frameWidth_, normalized.y * frameHeight_, sourcePoint.pos.z);
		sample.normalized = normalized;
		sample.world = world;
		const glm::vec3 relative = world - state.palmCenterWorld;
		sample.grip = glm::vec3(
			glm::dot(relative, state.palmSide) / state.palmScale,
			glm::dot(relative, state.palmUp) / state.palmScale,
			glm::dot(relative, state.palmNormal) / state.palmScale
		);
		sample.motion = jump / std::max(dt, 1e-4f);
		sample.valid = normalized.x >= 0.0f && normalized.x <= 1.0f && normalized.y >= 0.0f && normalized.y <= 1.0f;

		if (sample.valid) {
			boundsHits += 1.0f;
		}
		accumulatedMotion += jump;
	}

	for (int tipIndex : kFingerTipIndices) {
		fingertipSpread = std::max(fingertipSpread, glm::distance(state.landmarks[0].normalized, state.landmarks[tipIndex].normalized));
	}

	const float boundsScore = boundsHits / static_cast<float>(kHandLandmarkCount);
	const float spanScore = scoreRange(fingertipSpread, config_.minHandSpanNormalized, config_.minHandSpanNormalized * 2.2f);
	const float palmWidthScore = scoreInside(state.palmScale, config_.minPalmWidthWorld, config_.maxPalmWidthWorld, 0.03f);
	const float motionScore = 1.0f - ofClamp(accumulatedMotion / (static_cast<float>(kHandLandmarkCount) * config_.maxLandmarkJumpNormalized), 0.0f, 1.0f);

	state.presenceScore = (boundsScore * 0.35f) + (spanScore * 0.35f) + (palmWidthScore * 0.30f);
	state.qualityScore = (state.presenceScore * 0.70f) + (motionScore * 0.30f);

	for (std::size_t i = 0; i < kFingerCount; ++i) {
		state.fingersExtended[i] = source->isFingerOpen(static_cast<ofx::MediaPipe::Hand::FingerType>(i));
	}

	const bool hasValidGeometry = state.presenceScore >= config_.minPresenceScore && state.qualityScore >= config_.minQualityScore;
	if (hasValidGeometry) {
		history.stableFrames++;
	} else {
		history.stableFrames = 0;
	}

	history.initialized = true;
	state.stableFrames = history.stableFrames;
	state.missingFrames = history.missingFrames;
	state.valid = hasValidGeometry && history.stableFrames >= config_.minStableFrames;
	return state;
}

void HandTracker::pruneHistories() {
	for (auto it = historyById_.begin(); it != historyById_.end(); ) {
		if (it->second.missingFrames > config_.maxMissedFrames) {
			it = historyById_.erase(it);
		} else {
			++it;
		}
	}
}

glm::vec3 HandTracker::safeNormalize(const glm::vec3& value, const glm::vec3& fallback) {
	const float length = glm::length(value);
	if (length < 1e-5f) {
		return fallback;
	}
	return value / length;
}

}
