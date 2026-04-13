#include "ofApp.h"
#include "ofxMediaPipeTracker.h"

void ofApp::setup() {
	ofSetFrameRate(60);
	ofSetVerticalSync(false);
	ofSetWindowShape(kCameraWidth, kCameraHeight);

	camera_.setDesiredFrameRate(60);
	camera_.setup(kCameraWidth, kCameraHeight);

	handTracker_.setup(kCameraWidth, kCameraHeight);
	ballTracker_.setup(kCameraWidth, kCameraHeight);
}

void ofApp::update() {
	camera_.update();
	if (!camera_.isFrameNew()) {
		return;
	}

	framePixels_ = camera_.getPixels();
	framePixels_.mirror(false, true);
	frameTexture_.loadData(framePixels_);

	const float dt = std::max(static_cast<float>(ofGetLastFrameTime()), 1.0f / 240.0f);
	handTracker_.update(framePixels_, dt);
	ballTracker_.update(framePixels_, dt);

	const baseball::HandState* primaryHand = handTracker_.getPrimaryHand();
	gripContext_ = gripContextSystem_.update(primaryHand, ballTracker_.getState());
	gripFeatures_ = gripAnalyzer_.analyze(primaryHand, gripContext_);
	pitchClassification_ = pitchClassifier_.classify(gripFeatures_);
}

void ofApp::draw() {
	debugRenderer_.draw(frameTexture_, handTracker_.getPrimaryHand(), ballTracker_.getState(), gripContext_, gripFeatures_, pitchClassification_);
}

void ofApp::exit() {
	ofx::MediaPipe::Tracker::PyShutdown();
}

void ofApp::keyPressed(int key) {
	if (key == 'd' || key == 'D') {
		debugRenderer_.getConfig().enabled = !debugRenderer_.getConfig().enabled;
	} else if (key == 'm' || key == 'M') {
		debugRenderer_.getConfig().minimalMode = !debugRenderer_.getConfig().minimalMode;
	} else if (key == 'i' || key == 'I') {
		debugRenderer_.getConfig().showLandmarkIds = !debugRenderer_.getConfig().showLandmarkIds;
	} else if (key == 'r' || key == 'R') {
		handTracker_.reset();
		ballTracker_.reset();
		gripContextSystem_.reset();
		pitchClassifier_.reset();
	}
}
