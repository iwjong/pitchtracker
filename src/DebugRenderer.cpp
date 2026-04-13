#include "DebugRenderer.h"

namespace baseball {

namespace {

constexpr std::array<std::pair<int, int>, 20> kConnections = {{
	{0, 1}, {1, 2}, {2, 3}, {3, 4},
	{0, 5}, {5, 6}, {6, 7}, {7, 8},
	{5, 9}, {9, 10}, {10, 11}, {11, 12},
	{9, 13}, {13, 14}, {14, 15}, {15, 16},
	{13, 17}, {17, 18}, {18, 19}, {19, 20}
}};

ofColor colorForIndex(std::size_t index) {
	if (index == 0) return ofColor(245, 245, 245);
	if (index <= 4) return ofColor(74, 208, 255);
	if (index <= 8) return ofColor(255, 90, 149);
	if (index <= 12) return ofColor(255, 214, 64);
	if (index <= 16) return ofColor(72, 133, 237);
	return ofColor(255, 163, 64);
}

}

void DebugRenderer::draw(
	const ofTexture& videoTexture,
	const HandState* hand,
	const BallState& ball,
	const GripContext& context,
	const GripFeatures& features,
	const PitchClassification& classification
) const {
	if (videoTexture.getWidth() <= 0 || videoTexture.getHeight() <= 0) {
		return;
	}

	ofSetColor(255);
	videoTexture.draw(0, 0, ofGetWidth(), ofGetHeight());

	const float scaleX = static_cast<float>(ofGetWidth()) / videoTexture.getWidth();
	const float scaleY = static_cast<float>(ofGetHeight()) / videoTexture.getHeight();

	ofPushMatrix();
	ofScale(scaleX, scaleY);

	if (hand && hand->detected) {
		ofSetLineWidth(2.0f);
		for (const auto& [a, b] : kConnections) {
			ofSetColor(255, 255, 255, 180);
			ofDrawLine(hand->landmarks[a].pixel, hand->landmarks[b].pixel);
		}
		for (std::size_t i = 0; i < kHandLandmarkCount; ++i) {
			ofSetColor(colorForIndex(i));
			ofDrawCircle(hand->landmarks[i].pixel.x, hand->landmarks[i].pixel.y, i == 4 || i == 8 || i == 12 || i == 16 || i == 20 ? 6.0f : 3.5f);
			if (config_.showLandmarkIds && config_.enabled) {
				drawShadowText(ofToString(i), hand->landmarks[i].pixel.x + 6.0f, hand->landmarks[i].pixel.y - 6.0f);
			}
		}
	}

	if (ball.detected) {
		ofNoFill();
		ofSetColor(ball.stable ? ofColor(80, 240, 120) : ofColor(255, 170, 0));
		ofDrawCircle(ball.centerPx, ball.radiusPx);
		ball.contour.draw();
		ofFill();
	}

	ofPopMatrix();

	if (!config_.enabled) {
		return;
	}

	float y = 26.0f;
	drawShadowText("Pitch: " + std::string(pitchTypeToString(classification.type)) + " (" + ofToString(classification.confidence, 2) + ")", 24.0f, y);
	y += 22.0f;

	if (hand) {
		drawShadowText("Hand quality: " + ofToString(hand->qualityScore, 2) + " presence: " + ofToString(hand->presenceScore, 2), 24.0f, y);
		y += 22.0f;
	}

	drawShadowText("Ball: " + std::string(ball.detected ? "tracked" : (context.usingVirtualBall ? "virtual" : "none")) + " contacts: " + ofToString(features.contactCount), 24.0f, y);
	y += 22.0f;

	if (!config_.minimalMode && config_.showFingerMetrics) {
		drawShadowText("Curl T/I/M/R/P: "
			+ ofToString(features.thumbCurl, 2) + " / "
			+ ofToString(features.indexCurl, 2) + " / "
			+ ofToString(features.middleCurl, 2) + " / "
			+ ofToString(features.ringCurl, 2) + " / "
			+ ofToString(features.pinkyCurl, 2), 24.0f, y);
		y += 22.0f;
		drawShadowText("Spread IM/MR/RP: "
			+ ofToString(features.indexMiddleSpread, 2) + " / "
			+ ofToString(features.middleRingSpread, 2) + " / "
			+ ofToString(features.ringPinkySpread, 2), 24.0f, y);
		y += 22.0f;
	}

	if (!config_.minimalMode && config_.showClassifierScores) {
		for (int i = 0; i < 3; ++i) {
			const auto& score = classification.scores[i];
			drawShadowText(std::string(pitchTypeToString(score.type)) + ": " + ofToString(score.score, 2) + " | " + score.reason, 24.0f, y);
			y += 20.0f;
		}
	}
}

DebugRenderer::Config& DebugRenderer::getConfig() {
	return config_;
}

const DebugRenderer::Config& DebugRenderer::getConfig() const {
	return config_;
}

void DebugRenderer::drawShadowText(const std::string& text, float x, float y) {
	ofSetColor(0, 0, 0, 180);
	ofDrawBitmapString(text, x + 1.0f, y + 1.0f);
	ofSetColor(255);
	ofDrawBitmapString(text, x, y);
}

}
