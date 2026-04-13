#include "BallTracker.h"
#include <opencv2/imgproc.hpp>

namespace baseball {

namespace {

float contourCircularity(const std::vector<cv::Point>& contour) {
	const double area = cv::contourArea(contour);
	const double perimeter = cv::arcLength(contour, true);
	if (area <= 1.0 || perimeter <= 1.0) {
		return 0.0f;
	}
	return static_cast<float>((4.0 * glm::pi<double>() * area) / (perimeter * perimeter));
}

ofPolyline toPolyline(const std::vector<cv::Point>& contour) {
	ofPolyline line;
	for (const auto& point : contour) {
		line.addVertex(point.x, point.y);
	}
	line.close();
	return line;
}

}

void BallTracker::setup(int width, int height) {
	setup(width, height, Config());
}

void BallTracker::setup(int width, int height, const Config& config) {
	width_ = width;
	height_ = height;
	config_ = config;
	morphKernel_ = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
	reset();
}

void BallTracker::update(const ofPixels& pixels, float dt) {
	lastDt_ = dt > 0.0f ? dt : lastDt_;
	if (pixels.getWidth() <= 0 || pixels.getHeight() <= 0) {
		return;
	}

	rgbFrame_ = cv::Mat(height_, width_, CV_8UC3, const_cast<unsigned char*>(pixels.getData()));
	const ofRectangle roi = computeSearchRegion();
	const Candidate candidate = detectCandidate(rgbFrame_, roi);

	if (candidate.score > 0.0f) {
		const glm::vec2 previousCenter = state_.centerPx;
		const float alpha = config_.smoothingAlpha;
		state_.centerPx = state_.detected ? glm::mix(state_.centerPx, candidate.centerPx, alpha) : candidate.centerPx;
		state_.radiusPx = state_.detected ? ofLerp(state_.radiusPx, candidate.radiusPx, alpha) : candidate.radiusPx;
		state_.centerNorm = glm::vec2(state_.centerPx.x / static_cast<float>(width_), state_.centerPx.y / static_cast<float>(height_));
		state_.velocityPxPerSec = (state_.centerPx - previousCenter) / std::max(lastDt_, 1e-4f);
		state_.confidence = candidate.score;
		state_.visibleFrames++;
		state_.missingFrames = 0;
		state_.detected = true;
		state_.stable = candidate.score >= config_.stableConfidence && state_.visibleFrames >= 2;
		state_.searchRegion = roi;
		state_.contour = candidate.contour;
	} else {
		state_.missingFrames++;
		state_.visibleFrames = 0;
		state_.velocityPxPerSec *= 0.6f;
		state_.confidence = 0.0f;
		state_.stable = false;
		state_.contour.clear();
		if (state_.missingFrames > config_.maxLostFrames) {
			state_.detected = false;
			state_.radiusPx = 0.0f;
			state_.velocityPxPerSec = glm::vec2(0.0f);
		}
	}
}

void BallTracker::reset() {
	state_ = BallState();
	state_.searchRegion = ofRectangle(0, 0, width_, height_);
}

const BallState& BallTracker::getState() const {
	return state_;
}

BallTracker::Config& BallTracker::getConfig() {
	return config_;
}

const BallTracker::Config& BallTracker::getConfig() const {
	return config_;
}

BallTracker::Candidate BallTracker::detectCandidate(const cv::Mat& rgbFrame, const ofRectangle& roi) {
	Candidate best;
	if (rgbFrame.empty()) {
		return best;
	}

	const cv::Rect cvRoi(
		static_cast<int>(roi.x),
		static_cast<int>(roi.y),
		static_cast<int>(roi.width),
		static_cast<int>(roi.height)
	);
	cv::Mat roiFrame = rgbFrame(cvRoi);
	cv::cvtColor(roiFrame, hsvFrame_, cv::COLOR_RGB2HSV);
	cv::inRange(hsvFrame_,
		cv::Scalar(config_.hueMin, 0, config_.valueMin),
		cv::Scalar(config_.hueMax, config_.satMax, 255),
		mask_);

	if (config_.blurKernelSize > 1) {
		const int kernel = config_.blurKernelSize % 2 == 0 ? config_.blurKernelSize + 1 : config_.blurKernelSize;
		cv::GaussianBlur(mask_, mask_, cv::Size(kernel, kernel), 0.0);
	}

	if (config_.morphologyIterations > 0) {
		cv::morphologyEx(mask_, mask_, cv::MORPH_OPEN, morphKernel_, cv::Point(-1, -1), config_.morphologyIterations);
		cv::morphologyEx(mask_, mask_, cv::MORPH_CLOSE, morphKernel_, cv::Point(-1, -1), config_.morphologyIterations);
	}

	std::vector<std::vector<cv::Point>> contours;
	cv::findContours(mask_.clone(), contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

	for (const auto& contour : contours) {
		const float area = static_cast<float>(cv::contourArea(contour));
		if (area < config_.minArea) {
			continue;
		}

		float radius = 0.0f;
		cv::Point2f center;
		cv::minEnclosingCircle(contour, center, radius);
		if (radius < config_.minRadiusPx || radius > config_.maxRadiusPx) {
			continue;
		}

		const float circularity = contourCircularity(contour);
		if (circularity < config_.minCircularity) {
			continue;
		}

		const float areaFill = area / std::max(glm::pi<float>() * radius * radius, 1.0f);
		const float radiusScore = ofMap(radius, config_.minRadiusPx, config_.maxRadiusPx, 0.4f, 1.0f, true);
		const float fillScore = ofClamp(areaFill, 0.0f, 1.0f);
		const float score = (circularity * 0.55f) + (fillScore * 0.25f) + (radiusScore * 0.20f);

		if (score > best.score) {
			best.centerPx = glm::vec2(center.x + roi.x, center.y + roi.y);
			best.radiusPx = radius;
			best.circularity = circularity;
			best.score = score;
			best.contour = toPolyline(contour);
			best.contour.translate(glm::vec2(roi.x, roi.y));
		}
	}

	return best;
}

ofRectangle BallTracker::computeSearchRegion() const {
	if (!state_.detected || state_.missingFrames > 0) {
		return ofRectangle(0, 0, width_, height_);
	}

	const float radius = std::max(state_.radiusPx + config_.searchExpansionPx, config_.searchExpansionPx * 0.5f);
	ofRectangle roi(state_.centerPx.x - radius, state_.centerPx.y - radius, radius * 2.0f, radius * 2.0f);
	roi.x = ofClamp(roi.x, 0.0f, std::max(0.0f, static_cast<float>(width_) - roi.width));
	roi.y = ofClamp(roi.y, 0.0f, std::max(0.0f, static_cast<float>(height_) - roi.height));
	roi.width = std::min(roi.width, static_cast<float>(width_));
	roi.height = std::min(roi.height, static_cast<float>(height_));
	return roi;
}

}
