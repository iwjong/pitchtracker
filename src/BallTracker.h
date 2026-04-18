#pragma once

#include "BaseballTypes.h"
#include <cstdint>
#include <opencv2/core.hpp>
#include <opencv2/video/tracking.hpp>
#include <vector>

namespace baseball {

class BallTracker {
public:
	struct Config {
		int blurKernelSize = 5;
		int morphologyIterations = 1;
		int maxLostFrames = 12;
		int minStableFrames = 3;
		int minAcquireConsistencyFrames = 2;
		int maxPendingAcquireAgeFrames = 3;
		int searchExpansionPx = 96;
		int handSearchPaddingPx = 48;
		int hueMin = 0;
		int hueMax = 180;
		int satMax = 62;
		int valueMin = 145;
		float minRadiusPx = 4.0f;
		float maxRadiusPx = 90.0f;
		float minCircularity = 0.72f;
		float minSolidity = 0.88f;
		float minAspectRatio = 0.72f;
		float minArea = 40.0f;
		float minAreaFill = 0.48f;
		float minCandidateScore = 0.46f;
		float minAcquireCandidateScore = 0.62f;
		float minHandSupportScore = 0.40f;
		float minRadiusConsistencyScore = 0.28f;
		float stableConfidence = 0.62f;
		float smoothingAlpha = 0.35f;
		float processNoise = 1e-2f;
		float measurementNoise = 3.5f;
		float velocityDamping = 0.92f;
		float maxPredictionErrorPx = 80.0f;
		float maxAcquirePositionJumpPx = 46.0f;
		float maxAcquireRadiusDeltaPx = 12.0f;
		float predictedHandSupportGrace = 0.22f;
		float unsupportedTrackConfidenceDecay = 0.55f;
		float handSearchScale = 1.15f;
		float gripDistanceScale = 1.45f;
		float palmDistanceScale = 1.90f;
		float minRadiusPalmRatio = 0.18f;
		float maxRadiusPalmRatio = 0.80f;
		float radiusPalmRatioFalloff = 0.16f;
		float minMeanValue = 168.0f;
		float maxMeanSaturation = 72.0f;
		int seamHueLowMax = 14;
		int seamHueHighMin = 166;
		int seamSatMin = 78;
		int seamValueMin = 36;
		float minSeamAnalysisRadiusPx = 10.0f;
		float minSeamPixelRatio = 0.003f;
		float maxSeamPixelRatio = 0.18f;
		float minAcquireSeamScore = 0.33f;
		float minTrackSeamScore = 0.22f;
		bool requireHandForHsvAcquire = true;
		bool enableYoloFallback = false;
		int maxYoloAgeFrames = 3;
		float minYoloConfidence = 0.55f;
		float yoloRadiusSmoothing = 0.35f;
	};

	struct YoloDetection {
		bool valid = false;
		std::uint64_t frameIndex = 0;
		glm::vec2 centerPx = glm::vec2(0.0f);
		float radiusPx = 0.0f;
		float confidence = 0.0f;
	};

	void setup(int width, int height);
	void setup(int width, int height, const Config& config);
	void update(const ofPixels& pixels, const HandState* hand, float dt, std::uint64_t frameIndex = 0);
	void reset();

	void submitYoloDetection(const glm::vec2& centerPx, float radiusPx, float confidence, std::uint64_t frameIndex);
	void clearYoloDetection();

	const BallState& getState() const;
	Config& getConfig();
	const Config& getConfig() const;

	private:
	struct Candidate {
		bool valid = false;
		bool fromYolo = false;
		glm::vec2 centerPx = glm::vec2(0.0f);
		float radiusPx = 0.0f;
		float circularity = 0.0f;
		float solidity = 0.0f;
		float aspectRatio = 0.0f;
		float score = 0.0f;
		float areaFill = 0.0f;
		float meanValue = 0.0f;
		float meanSaturation = 0.0f;
		float seamScore = 0.0f;
		float seamPixelRatio = 0.0f;
		float handSupportScore = 0.0f;
		float radiusConsistencyScore = 0.0f;
		ofPolyline contour;
	};

	void initializeKalman(const glm::vec2& centerPx);
	glm::vec2 predictKalman(float dt);
	void correctKalman(const glm::vec2& centerPx);
	Candidate detectCandidate(const cv::Mat& rgbFrame, const ofRectangle& roi, const glm::vec2& predictedCenter, const HandState* hand);
	Candidate selectMeasurement(const Candidate& hsvCandidate, const glm::vec2& predictedCenter, const HandState* hand) const;
	Candidate gateAcquisitionCandidate(const Candidate& measurement);
	ofRectangle computeSearchRegion(const glm::vec2& predictedCenter, const HandState* hand) const;

	struct PendingAcquire {
		bool valid = false;
		glm::vec2 centerPx = glm::vec2(0.0f);
		float radiusPx = 0.0f;
		float score = 0.0f;
		int frames = 0;
		std::uint64_t frameIndex = 0;
	};

	Config config_;
	int width_ = 0;
	int height_ = 0;
	float lastDt_ = 1.0f / 60.0f;
	std::uint64_t currentFrameIndex_ = 0;
	BallState state_;
	YoloDetection yoloDetection_;
	cv::KalmanFilter kalman_;
	cv::Mat measurement_;
	cv::Mat rgbFrame_;
	cv::Mat hsvFrame_;
	cv::Mat mask_;
	cv::Mat maskScratch_;
	cv::Mat morphKernel_;
	std::vector<std::vector<cv::Point>> contours_;
	PendingAcquire pendingAcquire_;
	bool kalmanInitialized_ = false;
};

}
