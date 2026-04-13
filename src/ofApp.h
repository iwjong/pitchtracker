#pragma once

#include "BallTracker.h"
#include "DebugRenderer.h"
#include "GripAnalyzer.h"
#include "GripContext.h"
#include "HandTracker.h"
#include "PitchClassifier.h"
#include "ofMain.h"

class ofApp : public ofBaseApp {
public:
	void setup() override;
	void update() override;
	void draw() override;
	void exit() override;
	void keyPressed(int key) override;

private:
	static constexpr int kCameraWidth = 1920;
	static constexpr int kCameraHeight = 1080;

	ofVideoGrabber camera_;
	ofPixels framePixels_;
	ofTexture frameTexture_;

	baseball::HandTracker handTracker_;
	baseball::BallTracker ballTracker_;
	baseball::GripContextSystem gripContextSystem_;
	baseball::GripAnalyzer gripAnalyzer_;
	baseball::PitchClassifier pitchClassifier_;
	baseball::DebugRenderer debugRenderer_;

	baseball::GripContext gripContext_;
	baseball::GripFeatures gripFeatures_;
	baseball::PitchClassification pitchClassification_;
};
