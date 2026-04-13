#pragma once

#include "BaseballTypes.h"
#include <opencv2/core.hpp>
#include <vector>

namespace baseball {

class BallTracker {
public:
	struct Config {
		int blurKernelSize = 5;
		int morphologyIterations = 1;
		int maxLostFrames = 10;
		int searchExpansionPx = 96;
		int hueMin = 0;
		int hueMax = 180;
		int satMax = 58;
		int valueMin = 150;
		float minRadiusPx = 4.0f;
		float maxRadiusPx = 90.0f;
		float minCircularity = 0.72f;
		float minArea = 40.0f;
		float smoothingAlpha = 0.40f;
		float stableConfidence = 0.62f;
	};

	void setup(int width, int height);
	void setup(int width, int height, const Config& config);
	void update(const ofPixels& pixels, float dt);
	void reset();

	const BallState& getState() const;
	Config& getConfig();
	const Config& getConfig() const;

private:
	struct Candidate {
		glm::vec2 centerPx = glm::vec2(0.0f);
		float radiusPx = 0.0f;
		float circularity = 0.0f;
		float score = 0.0f;
		ofPolyline contour;
	};

	Candidate detectCandidate(const cv::Mat& rgbFrame, const ofRectangle& roi);
	ofRectangle computeSearchRegion() const;

	Config config_;
	int width_ = 0;
	int height_ = 0;
	float lastDt_ = 1.0f / 60.0f;
	BallState state_;
	cv::Mat rgbFrame_;
	cv::Mat hsvFrame_;
	cv::Mat mask_;
	cv::Mat morphKernel_;
};

}
