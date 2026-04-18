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
	temporalGripBuffer_.setup();
	datasetBuilder_.setup();
}

void ofApp::update() {
	camera_.update();
	if (!camera_.isFrameNew()) {
		return;
	}

	framePixels_ = camera_.getPixels();
	framePixels_.mirror(false, true);
	frameTexture_.loadData(framePixels_);
	frameIndex_++;

	const float dt = std::max(static_cast<float>(ofGetLastFrameTime()), 1.0f / 240.0f);
	const double timestampSec = static_cast<double>(ofGetElapsedTimef());
	handTracker_.update(framePixels_, dt);
	const baseball::HandState* primaryHand = handTracker_.getPrimaryHand();
	ballTracker_.update(framePixels_, primaryHand, dt, frameIndex_);
	gripContext_ = gripContextSystem_.update(primaryHand, ballTracker_.getState());
	gripFeatures_ = featureExtractor_.extract(primaryHand, ballTracker_.getState(), gripContext_, timestampSec);
	temporalGripBuffer_.update(primaryHand, ballTracker_.getState(), gripFeatures_, timestampSec, frameIndex_);
	pitchClassification_ = pitchClassifier_.classify(temporalGripBuffer_.getSequence());
	datasetBuilder_.update(primaryHand, ballTracker_.getState(), gripFeatures_, pitchClassification_, timestampSec, frameIndex_);
}

void ofApp::draw() {
	const auto& datasetStatus = datasetBuilder_.getStatus();
	debugRenderer_.draw(
		frameTexture_,
		handTracker_.getPrimaryHand(),
		ballTracker_.getState(),
		gripContext_,
		gripFeatures_,
		pitchClassification_,
		datasetStatus.selectedLabel,
		datasetStatus.autoLabel,
		datasetStatus.recording,
		static_cast<int>(datasetStatus.totalFrames),
		static_cast<int>(datasetStatus.keptFrames)
	);

	const auto& ballConfig = ballTracker_.getConfig();
	const std::string tuning = "ball tune  1/2 acquire " + ofToString(ballConfig.minAcquireCandidateScore, 2)
		+ "  3/4 hand " + ofToString(ballConfig.minHandSupportScore, 2)
		+ "  5/6 value " + ofToString(ballConfig.minMeanValue, 0)
		+ "  7/8 sat " + ofToString(ballConfig.maxMeanSaturation, 0);
	const std::string controls = "[ / ] label  |  space record  |  c cancel  |  r reset trackers  |  d debug  |  m minimal  |  i ids  |  1-8 ball tune";
	ofSetColor(255);
	ofDrawBitmapStringHighlight(tuning, 20.0f, ofGetHeight() - 40.0f, ofColor(0, 0, 0, 140), ofColor(220, 244, 220));
	ofDrawBitmapStringHighlight(controls, 20.0f, ofGetHeight() - 18.0f, ofColor(0, 0, 0, 140), ofColor(255));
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
		featureExtractor_.reset();
		temporalGripBuffer_.reset();
		pitchClassifier_.reset();
		datasetBuilder_.cancelSequence();
	} else if (key == ' ') {
		datasetBuilder_.toggleRecording(static_cast<double>(ofGetElapsedTimef()));
	} else if (key == '[') {
		datasetBuilder_.selectPreviousLabel();
	} else if (key == ']') {
		datasetBuilder_.selectNextLabel();
	} else if (key == 'c' || key == 'C') {
		datasetBuilder_.cancelSequence();
	} else if (key == '1') {
		ballTracker_.getConfig().minAcquireCandidateScore = ofClamp(ballTracker_.getConfig().minAcquireCandidateScore - 0.02f, 0.25f, 0.95f);
	} else if (key == '2') {
		ballTracker_.getConfig().minAcquireCandidateScore = ofClamp(ballTracker_.getConfig().minAcquireCandidateScore + 0.02f, 0.25f, 0.95f);
	} else if (key == '3') {
		ballTracker_.getConfig().minHandSupportScore = ofClamp(ballTracker_.getConfig().minHandSupportScore - 0.02f, 0.10f, 0.95f);
	} else if (key == '4') {
		ballTracker_.getConfig().minHandSupportScore = ofClamp(ballTracker_.getConfig().minHandSupportScore + 0.02f, 0.10f, 0.95f);
	} else if (key == '5') {
		ballTracker_.getConfig().minMeanValue = ofClamp(ballTracker_.getConfig().minMeanValue - 4.0f, 120.0f, 240.0f);
	} else if (key == '6') {
		ballTracker_.getConfig().minMeanValue = ofClamp(ballTracker_.getConfig().minMeanValue + 4.0f, 120.0f, 240.0f);
	} else if (key == '7') {
		ballTracker_.getConfig().maxMeanSaturation = ofClamp(ballTracker_.getConfig().maxMeanSaturation - 4.0f, 20.0f, 140.0f);
	} else if (key == '8') {
		ballTracker_.getConfig().maxMeanSaturation = ofClamp(ballTracker_.getConfig().maxMeanSaturation + 4.0f, 20.0f, 140.0f);
	}
}
