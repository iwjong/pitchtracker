#include "BallTracker.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <opencv2/imgproc.hpp>

namespace baseball {

namespace {

constexpr std::size_t kIndexMcpIndex = 5;
constexpr std::size_t kPinkyMcpIndex = 17;
constexpr std::array<std::size_t, kFingerCount> kFingerTipIndices = { 4, 8, 12, 16, 20 };

float contourCircularity(const std::vector<cv::Point>& contour) {
	const double area = cv::contourArea(contour);
	const double perimeter = cv::arcLength(contour, true);
	if (area <= 1.0 || perimeter <= 1.0) {
		return 0.0f;
	}
	return static_cast<float>((4.0 * glm::pi<double>() * area) / (perimeter * perimeter));
}

float contourSolidity(const std::vector<cv::Point>& contour) {
	const double area = cv::contourArea(contour);
	if (area <= 1.0) {
		return 0.0f;
	}

	std::vector<cv::Point> hull;
	cv::convexHull(contour, hull);
	const double hullArea = cv::contourArea(hull);
	if (hullArea <= 1.0) {
		return 0.0f;
	}
	return static_cast<float>(area / hullArea);
}

ofPolyline toPolyline(const std::vector<cv::Point>& contour) {
	ofPolyline line;
	line.getVertices().reserve(contour.size());
	for (const auto& point : contour) {
		line.addVertex(point.x, point.y);
	}
	line.close();
	return line;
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

float scoreLowerBetter(float value, float maxValue) {
	if (maxValue <= 1e-4f) {
		return 0.0f;
	}
	return 1.0f - ofClamp(value / maxValue, 0.0f, 1.0f);
}

float scoreHigherBetter(float value, float minValue, float maxValue) {
	return ofMap(value, minValue, maxValue, 0.0f, 1.0f, true);
}

glm::vec2 landmarkPx(const HandState& hand, std::size_t landmarkIndex) {
	return glm::vec2(hand.landmarks[landmarkIndex].pixel);
}

float palmWidthPx(const HandState& hand) {
	return glm::distance(landmarkPx(hand, kIndexMcpIndex), landmarkPx(hand, kPinkyMcpIndex));
}

glm::vec2 fingertipCentroidPx(const HandState& hand) {
	glm::vec2 centroid(0.0f);
	float samples = 0.0f;
	for (std::size_t tipIndex : kFingerTipIndices) {
		if (!hand.landmarks[tipIndex].valid) {
			continue;
		}
		centroid += landmarkPx(hand, tipIndex);
		samples += 1.0f;
	}
	if (samples <= 0.0f) {
		return glm::vec2(hand.palmCenterPixel);
	}
	return centroid / samples;
}

ofRectangle clampRectToFrame(const ofRectangle& rect, int width, int height) {
	if (width <= 0 || height <= 0) {
		return ofRectangle();
	}

	ofRectangle clamped = rect;
	if (clamped.width <= 0.0f || clamped.height <= 0.0f) {
		return ofRectangle();
	}

	clamped.x = ofClamp(clamped.x, 0.0f, static_cast<float>(width));
	clamped.y = ofClamp(clamped.y, 0.0f, static_cast<float>(height));
	clamped.width = std::min(clamped.width, static_cast<float>(width) - clamped.x);
	clamped.height = std::min(clamped.height, static_cast<float>(height) - clamped.y);
	return clamped;
}

ofRectangle unionRect(const ofRectangle& a, const ofRectangle& b) {
	if (a.width <= 0.0f || a.height <= 0.0f) {
		return b;
	}
	if (b.width <= 0.0f || b.height <= 0.0f) {
		return a;
	}

	const float minX = std::min(a.getMinX(), b.getMinX());
	const float minY = std::min(a.getMinY(), b.getMinY());
	const float maxX = std::max(a.getMaxX(), b.getMaxX());
	const float maxY = std::max(a.getMaxY(), b.getMaxY());
	return ofRectangle(minX, minY, maxX - minX, maxY - minY);
}

ofRectangle handBounds(const HandState& hand) {
	float minX = std::numeric_limits<float>::max();
	float minY = std::numeric_limits<float>::max();
	float maxX = 0.0f;
	float maxY = 0.0f;
	bool found = false;

	for (const auto& landmark : hand.landmarks) {
		if (!landmark.valid) {
			continue;
		}
		minX = std::min(minX, landmark.pixel.x);
		minY = std::min(minY, landmark.pixel.y);
		maxX = std::max(maxX, landmark.pixel.x);
		maxY = std::max(maxY, landmark.pixel.y);
		found = true;
	}

	if (!found) {
		return ofRectangle();
	}
	return ofRectangle(minX, minY, maxX - minX, maxY - minY);
}

ofRectangle handSearchRegion(const HandState* hand, const BallTracker::Config& config, int width, int height) {
	if (!hand || !hand->valid) {
		return ofRectangle();
	}

	ofRectangle bounds = handBounds(*hand);
	if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
		return ofRectangle();
	}

	const float palmWidth = std::max(palmWidthPx(*hand), 28.0f);
	const float expansion = std::max(static_cast<float>(config.handSearchPaddingPx), palmWidth * config.handSearchScale);
	bounds.x -= expansion;
	bounds.y -= expansion;
	bounds.width += expansion * 2.0f;
	bounds.height += expansion * 2.0f;
	return clampRectToFrame(bounds, width, height);
}

struct HandSupportMetrics {
	float score = 0.58f;
	float radiusConsistencyScore = 0.58f;
};

struct SeamColorMetrics {
	float score = 0.52f;
	float pixelRatio = 0.0f;
	float distributionScore = 0.52f;
};

HandSupportMetrics evaluateHandSupport(
	const HandState* hand,
	const glm::vec2& centerPx,
	float radiusPx,
	const BallTracker::Config& config
) {
	HandSupportMetrics metrics;
	if (!hand || !hand->valid) {
		return metrics;
	}

	const float palmWidth = std::max(palmWidthPx(*hand), 1.0f);
	const float gripDistance = glm::distance(centerPx, fingertipCentroidPx(*hand));
	const float palmDistance = glm::distance(centerPx, glm::vec2(hand->palmCenterPixel));
	const float gripLimit = std::max(radiusPx * 2.1f, palmWidth * config.gripDistanceScale);
	const float palmLimit = std::max(radiusPx * 2.6f, palmWidth * config.palmDistanceScale);
	const float gripScore = scoreLowerBetter(gripDistance, gripLimit);
	const float palmScore = scoreLowerBetter(palmDistance, palmLimit);
	const float radiusRatio = radiusPx / palmWidth;

	metrics.score = (gripScore * 0.65f) + (palmScore * 0.35f);
	metrics.radiusConsistencyScore = scoreInside(
		radiusRatio,
		config.minRadiusPalmRatio,
		config.maxRadiusPalmRatio,
		config.radiusPalmRatioFalloff
	);
	return metrics;
}

SeamColorMetrics evaluateSeamColor(
	const cv::Mat& hsvFrame,
	const cv::Rect& candidateBounds,
	const cv::Point2f& localCenter,
	float radiusPx,
	const BallTracker::Config& config
) {
	SeamColorMetrics metrics;
	if (radiusPx < config.minSeamAnalysisRadiusPx || candidateBounds.width <= 0 || candidateBounds.height <= 0) {
		return metrics;
	}

	cv::Mat candidateHsv = hsvFrame(candidateBounds);
	cv::Mat circleMask = cv::Mat::zeros(candidateBounds.size(), CV_8U);
	const cv::Point circleCenter(
		static_cast<int>(std::round(localCenter.x - static_cast<float>(candidateBounds.x))),
		static_cast<int>(std::round(localCenter.y - static_cast<float>(candidateBounds.y)))
	);
	const int maskRadius = std::max(2, static_cast<int>(std::round(radiusPx * 0.96f)));
	cv::circle(circleMask, circleCenter, maskRadius, cv::Scalar(255), -1, cv::LINE_AA);

	cv::Mat redLowMask;
	cv::Mat redHighMask;
	cv::Mat redMask;
	cv::inRange(
		candidateHsv,
		cv::Scalar(0, config.seamSatMin, config.seamValueMin),
		cv::Scalar(config.seamHueLowMax, 255, 255),
		redLowMask
	);
	cv::inRange(
		candidateHsv,
		cv::Scalar(config.seamHueHighMin, config.seamSatMin, config.seamValueMin),
		cv::Scalar(179, 255, 255),
		redHighMask
	);
	cv::bitwise_or(redLowMask, redHighMask, redMask);
	cv::bitwise_and(redMask, circleMask, redMask);

	const int circlePixels = std::max(cv::countNonZero(circleMask), 1);
	const int redPixels = cv::countNonZero(redMask);
	metrics.pixelRatio = static_cast<float>(redPixels) / static_cast<float>(circlePixels);
	const float ratioScore = scoreInside(metrics.pixelRatio, config.minSeamPixelRatio, config.maxSeamPixelRatio, 0.08f);

	const int centerX = ofClamp(circleCenter.x, 1, std::max(1, candidateBounds.width - 1));
	const int centerY = ofClamp(circleCenter.y, 1, std::max(1, candidateBounds.height - 1));
	const std::array<cv::Rect, 4> quadrants = {{
		cv::Rect(0, 0, centerX, centerY),
		cv::Rect(centerX, 0, candidateBounds.width - centerX, centerY),
		cv::Rect(0, centerY, centerX, candidateBounds.height - centerY),
		cv::Rect(centerX, centerY, candidateBounds.width - centerX, candidateBounds.height - centerY)
	}};

	int quadrantHits = 0;
	const int minQuadrantPixels = std::max(2, static_cast<int>(std::round(circlePixels * 0.004f)));
	for (const auto& quadrant : quadrants) {
		if (quadrant.width <= 0 || quadrant.height <= 0) {
			continue;
		}
		if (cv::countNonZero(redMask(quadrant)) >= minQuadrantPixels) {
			quadrantHits++;
		}
	}

	metrics.distributionScore = ofMap(static_cast<float>(quadrantHits), 1.0f, 4.0f, 0.25f, 1.0f, true);
	metrics.score = (ratioScore * 0.72f) + (metrics.distributionScore * 0.28f);
	return metrics;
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
	kalman_ = cv::KalmanFilter(4, 2, 0, CV_32F);
	measurement_ = cv::Mat::zeros(2, 1, CV_32F);
	reset();
}

void BallTracker::update(const ofPixels& pixels, const HandState* hand, float dt, std::uint64_t frameIndex) {
	lastDt_ = dt > 0.0f ? dt : lastDt_;
	currentFrameIndex_ = frameIndex > 0 ? frameIndex : currentFrameIndex_ + 1;
	if (pixels.getWidth() <= 0 || pixels.getHeight() <= 0) {
		return;
	}

	rgbFrame_ = cv::Mat(height_, width_, CV_8UC3, const_cast<unsigned char*>(pixels.getData()));
	const glm::vec2 predictedCenter = predictKalman(lastDt_);
	const HandSupportMetrics predictedHandSupport = evaluateHandSupport(
		hand,
		predictedCenter,
		std::max(state_.radiusPx, config_.minRadiusPx),
		config_
	);
	const ofRectangle roi = computeSearchRegion(predictedCenter, hand);
	const Candidate hsvCandidate = detectCandidate(rgbFrame_, roi, predictedCenter, hand);
	const Candidate measurement = gateAcquisitionCandidate(selectMeasurement(hsvCandidate, predictedCenter, hand));

	state_.predictedCenterPx = predictedCenter;
	state_.predictedRadiusPx = state_.radiusPx;
	state_.searchRegion = roi;
	state_.innovationPx = measurement.valid ? glm::distance(measurement.centerPx, predictedCenter) : 0.0f;

	if (measurement.valid) {
		pendingAcquire_ = PendingAcquire();
		if (!kalmanInitialized_) {
			initializeKalman(measurement.centerPx);
		}
		correctKalman(measurement.centerPx);

		const cv::Mat& posterior = kalman_.statePost;
		state_.centerPx = glm::vec2(posterior.at<float>(0), posterior.at<float>(1));
		state_.velocityPxPerSec = glm::vec2(posterior.at<float>(2), posterior.at<float>(3));
		state_.radiusPx = state_.detected
			? ofLerp(state_.radiusPx, measurement.radiusPx, measurement.fromYolo ? config_.yoloRadiusSmoothing : config_.smoothingAlpha)
			: measurement.radiusPx;
		state_.centerNorm = glm::vec2(
			state_.centerPx.x / static_cast<float>(width_),
			state_.centerPx.y / static_cast<float>(height_)
		);
		state_.measurementConfidence = measurement.score;
		const float targetConfidence = measurement.fromYolo ? measurement.score * 0.92f : measurement.score;
		state_.confidence = state_.detected ? ofLerp(state_.confidence, targetConfidence, 0.42f) : targetConfidence;
		state_.handGuided = hand && hand->valid;
		state_.handSupportScore = measurement.handSupportScore;
		state_.radiusConsistencyScore = measurement.radiusConsistencyScore;
		state_.meanValue = measurement.meanValue;
		state_.meanSaturation = measurement.meanSaturation;
		state_.seamScore = measurement.seamScore;
		state_.seamPixelRatio = measurement.seamPixelRatio;
		state_.visibleFrames++;
		state_.missingFrames = 0;
		state_.detected = true;
		state_.predicted = false;
		state_.yoloFallbackUsed = measurement.fromYolo;
		state_.source = measurement.fromYolo ? BallTrackingSource::YOLOFallback : BallTrackingSource::HSV;
		state_.stable = state_.confidence >= config_.stableConfidence
			&& state_.visibleFrames >= config_.minStableFrames
			&& state_.innovationPx <= config_.maxPredictionErrorPx;
		state_.contour = measurement.contour;
	} else if (kalmanInitialized_ && state_.missingFrames < config_.maxLostFrames) {
		pendingAcquire_ = PendingAcquire();
		state_.missingFrames++;
		state_.visibleFrames = 0;
		state_.detected = true;
		state_.predicted = true;
		state_.yoloFallbackUsed = false;
		state_.source = BallTrackingSource::KalmanPrediction;
		state_.centerPx = predictedCenter;
		state_.centerNorm = glm::vec2(
			state_.centerPx.x / static_cast<float>(width_),
			state_.centerPx.y / static_cast<float>(height_)
		);
		state_.velocityPxPerSec = glm::vec2(kalman_.statePre.at<float>(2), kalman_.statePre.at<float>(3));
		state_.measurementConfidence = 0.0f;
		state_.handGuided = hand && hand->valid;
		state_.handSupportScore = predictedHandSupport.score;
		state_.radiusConsistencyScore = predictedHandSupport.radiusConsistencyScore;
		state_.meanValue = 0.0f;
		state_.meanSaturation = 0.0f;
		state_.seamScore = 0.0f;
		state_.seamPixelRatio = 0.0f;
		const bool unsupportedPrediction = hand && hand->valid && predictedHandSupport.score < config_.predictedHandSupportGrace;
		state_.confidence *= unsupportedPrediction ? config_.unsupportedTrackConfidenceDecay : 0.80f;
		state_.stable = state_.confidence >= config_.stableConfidence
			&& state_.missingFrames <= 1
			&& (!hand || !hand->valid || predictedHandSupport.score >= config_.predictedHandSupportGrace);
		state_.contour.clear();
		if (state_.confidence < 0.15f || (unsupportedPrediction && state_.missingFrames > 1)) {
			state_.detected = false;
			state_.stable = false;
		}
	} else {
		if (pendingAcquire_.valid && currentFrameIndex_ > pendingAcquire_.frameIndex
			&& (currentFrameIndex_ - pendingAcquire_.frameIndex) > static_cast<std::uint64_t>(config_.maxPendingAcquireAgeFrames)) {
			pendingAcquire_ = PendingAcquire();
		}
		state_ = BallState();
		state_.searchRegion = handSearchRegion(hand, config_, width_, height_);
		if (state_.searchRegion.width <= 0.0f || state_.searchRegion.height <= 0.0f) {
			state_.searchRegion = ofRectangle(0, 0, width_, height_);
		}
	}
}

void BallTracker::reset() {
	state_ = BallState();
	state_.searchRegion = ofRectangle(0, 0, width_, height_);
	yoloDetection_ = YoloDetection();
	pendingAcquire_ = PendingAcquire();
	kalmanInitialized_ = false;
	kalman_.statePre = cv::Mat::zeros(4, 1, CV_32F);
	kalman_.statePost = cv::Mat::zeros(4, 1, CV_32F);
	kalman_.transitionMatrix = cv::Mat::eye(4, 4, CV_32F);
	kalman_.measurementMatrix = cv::Mat::zeros(2, 4, CV_32F);
	kalman_.measurementMatrix.at<float>(0, 0) = 1.0f;
	kalman_.measurementMatrix.at<float>(1, 1) = 1.0f;
	cv::setIdentity(kalman_.processNoiseCov, cv::Scalar::all(config_.processNoise));
	cv::setIdentity(kalman_.measurementNoiseCov, cv::Scalar::all(config_.measurementNoise));
	cv::setIdentity(kalman_.errorCovPost, cv::Scalar::all(1.0f));
	measurement_ = cv::Mat::zeros(2, 1, CV_32F);
}

void BallTracker::submitYoloDetection(const glm::vec2& centerPx, float radiusPx, float confidence, std::uint64_t frameIndex) {
	yoloDetection_.valid = true;
	yoloDetection_.frameIndex = frameIndex;
	yoloDetection_.centerPx = centerPx;
	yoloDetection_.radiusPx = radiusPx;
	yoloDetection_.confidence = confidence;
}

void BallTracker::clearYoloDetection() {
	yoloDetection_ = YoloDetection();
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

void BallTracker::initializeKalman(const glm::vec2& centerPx) {
	kalman_.statePost.at<float>(0) = centerPx.x;
	kalman_.statePost.at<float>(1) = centerPx.y;
	kalman_.statePost.at<float>(2) = 0.0f;
	kalman_.statePost.at<float>(3) = 0.0f;
	kalman_.statePre = kalman_.statePost.clone();
	kalmanInitialized_ = true;
}

glm::vec2 BallTracker::predictKalman(float dt) {
	if (!kalmanInitialized_) {
		return state_.centerPx;
	}

	kalman_.transitionMatrix.at<float>(0, 0) = 1.0f;
	kalman_.transitionMatrix.at<float>(0, 1) = 0.0f;
	kalman_.transitionMatrix.at<float>(0, 2) = dt;
	kalman_.transitionMatrix.at<float>(0, 3) = 0.0f;
	kalman_.transitionMatrix.at<float>(1, 0) = 0.0f;
	kalman_.transitionMatrix.at<float>(1, 1) = 1.0f;
	kalman_.transitionMatrix.at<float>(1, 2) = 0.0f;
	kalman_.transitionMatrix.at<float>(1, 3) = dt;
	kalman_.transitionMatrix.at<float>(2, 0) = 0.0f;
	kalman_.transitionMatrix.at<float>(2, 1) = 0.0f;
	kalman_.transitionMatrix.at<float>(2, 2) = config_.velocityDamping;
	kalman_.transitionMatrix.at<float>(2, 3) = 0.0f;
	kalman_.transitionMatrix.at<float>(3, 0) = 0.0f;
	kalman_.transitionMatrix.at<float>(3, 1) = 0.0f;
	kalman_.transitionMatrix.at<float>(3, 2) = 0.0f;
	kalman_.transitionMatrix.at<float>(3, 3) = config_.velocityDamping;

	const cv::Mat prediction = kalman_.predict();
	return glm::vec2(prediction.at<float>(0), prediction.at<float>(1));
}

void BallTracker::correctKalman(const glm::vec2& centerPx) {
	measurement_.at<float>(0) = centerPx.x;
	measurement_.at<float>(1) = centerPx.y;
	kalman_.correct(measurement_);
}

BallTracker::Candidate BallTracker::detectCandidate(
	const cv::Mat& rgbFrame,
	const ofRectangle& roi,
	const glm::vec2& predictedCenter,
	const HandState* hand
) {
	Candidate best;
	if (rgbFrame.empty() || roi.width <= 0.0f || roi.height <= 0.0f) {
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
	cv::inRange(
		hsvFrame_,
		cv::Scalar(config_.hueMin, 0, config_.valueMin),
		cv::Scalar(config_.hueMax, config_.satMax, 255),
		mask_
	);

	if (config_.blurKernelSize > 1) {
		const int kernel = config_.blurKernelSize % 2 == 0 ? config_.blurKernelSize + 1 : config_.blurKernelSize;
		cv::GaussianBlur(mask_, mask_, cv::Size(kernel, kernel), 0.0);
	}

	if (config_.morphologyIterations > 0) {
		cv::morphologyEx(mask_, mask_, cv::MORPH_OPEN, morphKernel_, cv::Point(-1, -1), config_.morphologyIterations);
		cv::morphologyEx(mask_, mask_, cv::MORPH_CLOSE, morphKernel_, cv::Point(-1, -1), config_.morphologyIterations);
	}

	maskScratch_ = mask_.clone();
	contours_.clear();
	cv::findContours(maskScratch_, contours_, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

	for (const auto& contour : contours_) {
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

		const float solidity = contourSolidity(contour);
		if (solidity < config_.minSolidity * 0.75f) {
			continue;
		}

		const float areaFill = area / std::max(glm::pi<float>() * radius * radius, 1.0f);
		if (areaFill < config_.minAreaFill) {
			continue;
		}

		const cv::Rect candidateBounds = cv::boundingRect(contour);
		if (candidateBounds.width <= 0 || candidateBounds.height <= 0) {
			continue;
		}
		const float aspectRatio = static_cast<float>(std::min(candidateBounds.width, candidateBounds.height))
			/ static_cast<float>(std::max(candidateBounds.width, candidateBounds.height));
		if (aspectRatio < config_.minAspectRatio * 0.85f) {
			continue;
		}

		const cv::Scalar hsvMean = cv::mean(hsvFrame_(candidateBounds), mask_(candidateBounds));
		const float meanSaturation = static_cast<float>(hsvMean[1]);
		const float meanValue = static_cast<float>(hsvMean[2]);
		if (meanValue < config_.minMeanValue * 0.82f) {
			continue;
		}
		const SeamColorMetrics seamMetrics = evaluateSeamColor(hsvFrame_, candidateBounds, center, radius, config_);

		const glm::vec2 candidateCenter(center.x + roi.x, center.y + roi.y);
		const HandSupportMetrics handSupport = evaluateHandSupport(hand, candidateCenter, radius, config_);
		if (hand && hand->valid && handSupport.score < config_.minHandSupportScore * 0.45f) {
			continue;
		}

		const float distanceToPrediction = kalmanInitialized_
			? glm::distance(candidateCenter, predictedCenter)
			: 0.0f;
		const float radiusScore = ofMap(radius, config_.minRadiusPx, config_.maxRadiusPx, 0.45f, 1.0f, true);
		const float fillScore = ofClamp(areaFill, 0.0f, 1.0f);
		const float solidityScore = scoreHigherBetter(solidity, config_.minSolidity, 1.0f);
		const float aspectScore = scoreHigherBetter(aspectRatio, config_.minAspectRatio, 1.0f);
		const float motionScore = kalmanInitialized_
			? scoreLowerBetter(distanceToPrediction, config_.maxPredictionErrorPx)
			: (hand && hand->valid ? handSupport.score : 0.65f);
		const float brightnessScore = scoreHigherBetter(meanValue, config_.minMeanValue, 255.0f);
		const float saturationScore = scoreLowerBetter(meanSaturation, config_.maxMeanSaturation);
		const float colorScore = (brightnessScore * 0.60f) + (saturationScore * 0.40f);
		const float score = (circularity * 0.16f)
			+ (solidityScore * 0.10f)
			+ (aspectScore * 0.08f)
			+ (fillScore * 0.12f)
			+ (radiusScore * 0.08f)
			+ (motionScore * 0.18f)
			+ (handSupport.score * 0.20f)
			+ (handSupport.radiusConsistencyScore * 0.08f)
			+ (colorScore * 0.04f)
			+ (seamMetrics.score * 0.06f);

		if (score > best.score) {
			best.valid = true;
			best.centerPx = candidateCenter;
			best.radiusPx = radius;
			best.circularity = circularity;
			best.solidity = solidity;
			best.aspectRatio = aspectRatio;
			best.score = score;
			best.areaFill = areaFill;
			best.meanValue = meanValue;
			best.meanSaturation = meanSaturation;
			best.seamScore = seamMetrics.score;
			best.seamPixelRatio = seamMetrics.pixelRatio;
			best.handSupportScore = handSupport.score;
			best.radiusConsistencyScore = handSupport.radiusConsistencyScore;
			best.contour = toPolyline(contour);
			best.contour.translate(glm::vec2(roi.x, roi.y));
		}
	}

	return best;
}

BallTracker::Candidate BallTracker::selectMeasurement(
	const Candidate& hsvCandidate,
	const glm::vec2& predictedCenter,
	const HandState* hand
) const {
	Candidate best = hsvCandidate;

	const bool yoloFresh = config_.enableYoloFallback
		&& yoloDetection_.valid
		&& yoloDetection_.confidence >= config_.minYoloConfidence
		&& currentFrameIndex_ >= yoloDetection_.frameIndex
		&& (currentFrameIndex_ - yoloDetection_.frameIndex) <= static_cast<std::uint64_t>(config_.maxYoloAgeFrames);

	if (!kalmanInitialized_ && config_.requireHandForHsvAcquire && (!hand || !hand->valid) && !yoloFresh) {
		return Candidate();
	}

	if (yoloFresh) {
		Candidate yoloCandidate;
		yoloCandidate.valid = true;
		yoloCandidate.fromYolo = true;
		yoloCandidate.centerPx = yoloDetection_.centerPx;
		yoloCandidate.radiusPx = yoloDetection_.radiusPx;
		yoloCandidate.score = yoloDetection_.confidence;
		const HandSupportMetrics handSupport = evaluateHandSupport(hand, yoloCandidate.centerPx, yoloCandidate.radiusPx, config_);
		yoloCandidate.handSupportScore = handSupport.score;
		yoloCandidate.radiusConsistencyScore = handSupport.radiusConsistencyScore;

		if (!best.valid) {
			best = yoloCandidate;
		} else {
			const float hsvPredictionError = glm::distance(best.centerPx, predictedCenter);
			const float yoloPredictionError = glm::distance(yoloCandidate.centerPx, predictedCenter);
			const bool preferYolo = best.score < config_.minCandidateScore
				|| (yoloCandidate.score > best.score + 0.10f)
				|| (yoloPredictionError + 8.0f < hsvPredictionError);
			if (preferYolo) {
				best = yoloCandidate;
			}
		}
	}

	if (!best.valid) {
		return Candidate();
	}

	const float minScore = kalmanInitialized_ ? config_.minCandidateScore : config_.minAcquireCandidateScore;
	const float minHandSupport = kalmanInitialized_ ? config_.minHandSupportScore * 0.75f : config_.minHandSupportScore;
	const float minRadiusConsistency = kalmanInitialized_
		? config_.minRadiusConsistencyScore * 0.75f
		: config_.minRadiusConsistencyScore;
	if (best.score < minScore) {
		return Candidate();
	}
	if (hand && hand->valid && best.handSupportScore < minHandSupport) {
		return Candidate();
	}
	if (hand && hand->valid && best.radiusConsistencyScore < minRadiusConsistency) {
		return Candidate();
	}
	if (!best.fromYolo && best.radiusPx >= config_.minSeamAnalysisRadiusPx) {
		const float minSeamScore = kalmanInitialized_ ? config_.minTrackSeamScore : config_.minAcquireSeamScore;
		if (best.seamScore < minSeamScore) {
			return Candidate();
		}
	}
	return best;
}

BallTracker::Candidate BallTracker::gateAcquisitionCandidate(const Candidate& measurement) {
	if (kalmanInitialized_ || !measurement.valid || measurement.fromYolo) {
		if (measurement.valid) {
			pendingAcquire_ = PendingAcquire();
		}
		return measurement;
	}

	if (pendingAcquire_.valid) {
		const bool stale = currentFrameIndex_ <= pendingAcquire_.frameIndex
			|| (currentFrameIndex_ - pendingAcquire_.frameIndex) > static_cast<std::uint64_t>(config_.maxPendingAcquireAgeFrames);
		const bool movedTooFar = glm::distance(measurement.centerPx, pendingAcquire_.centerPx) > config_.maxAcquirePositionJumpPx;
		const bool radiusMismatch = std::abs(measurement.radiusPx - pendingAcquire_.radiusPx) > config_.maxAcquireRadiusDeltaPx;
		if (stale || movedTooFar || radiusMismatch) {
			pendingAcquire_ = PendingAcquire();
		}
	}

	if (!pendingAcquire_.valid) {
		pendingAcquire_.valid = true;
		pendingAcquire_.centerPx = measurement.centerPx;
		pendingAcquire_.radiusPx = measurement.radiusPx;
		pendingAcquire_.score = measurement.score;
		pendingAcquire_.frames = 1;
		pendingAcquire_.frameIndex = currentFrameIndex_;
		return Candidate();
	}

	pendingAcquire_.centerPx = glm::mix(pendingAcquire_.centerPx, measurement.centerPx, 0.45f);
	pendingAcquire_.radiusPx = ofLerp(pendingAcquire_.radiusPx, measurement.radiusPx, 0.45f);
	pendingAcquire_.score = ofLerp(pendingAcquire_.score, measurement.score, 0.45f);
	pendingAcquire_.frames++;
	pendingAcquire_.frameIndex = currentFrameIndex_;

	if (pendingAcquire_.frames < config_.minAcquireConsistencyFrames) {
		return Candidate();
	}

	pendingAcquire_ = PendingAcquire();
	return measurement;
}

ofRectangle BallTracker::computeSearchRegion(const glm::vec2& predictedCenter, const HandState* hand) const {
	ofRectangle roi;
	if (kalmanInitialized_ && (state_.detected || state_.missingFrames > 0)) {
		const float radius = std::max(state_.radiusPx + config_.searchExpansionPx, config_.searchExpansionPx * 0.5f);
		const glm::vec2 center = state_.detected ? predictedCenter : state_.centerPx;
		roi = clampRectToFrame(
			ofRectangle(center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f),
			width_,
			height_
		);
	}

	const ofRectangle handRoi = handSearchRegion(hand, config_, width_, height_);
	if (handRoi.width > 0.0f && handRoi.height > 0.0f) {
		roi = clampRectToFrame(unionRect(roi, handRoi), width_, height_);
	}

	if (roi.width <= 0.0f || roi.height <= 0.0f) {
		return ofRectangle();
	}
	return roi;
}

}
