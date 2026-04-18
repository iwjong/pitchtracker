#include "DebugRenderer.h"
#include <algorithm>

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

std::string fingerStateSummary(const GripFeatures& features) {
	const std::array<std::string, kFingerCount> names = { "T", "I", "M", "R", "P" };
	std::string summary;
	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		if (!summary.empty()) {
			summary += " ";
		}
		summary += names[finger] + ":";
		summary += (features.fingerCurled[finger] ? "C" : "O");
		if (features.touchingBall[finger]) {
			summary += "*";
		}
	}
	return summary;
}

ofColor ballStatusColor(const BallState& ball, bool usingVirtualBall) {
	if (ball.detected && ball.predicted) {
		return ofColor(255, 196, 64);
	}
	if (ball.detected && ball.stable) {
		return ofColor(72, 232, 124);
	}
	if (ball.detected) {
		return ofColor(255, 156, 48);
	}
	if (usingVirtualBall) {
		return ofColor(144, 158, 180);
	}
	return ofColor(255, 92, 92);
}

std::string ballStatusText(const BallState& ball, bool usingVirtualBall) {
	if (ball.detected && ball.predicted) {
		return "BALL PREDICTED";
	}
	if (ball.detected && ball.stable) {
		return "BALL TRACKED";
	}
	if (ball.detected) {
		return "BALL ACQUIRING";
	}
	if (usingVirtualBall) {
		return "BALL VIRTUAL";
	}
	return "BALL LOST";
}

std::string ballSourceText(const BallState& ball, bool usingVirtualBall) {
	if (ball.detected) {
		return std::string(ballTrackingSourceToString(ball.source));
	}
	return usingVirtualBall ? "Virtual" : "None";
}

std::string ballConfidenceText(const BallState& ball, bool usingVirtualBall) {
	if (ball.detected) {
		return "conf " + ofToString(ball.confidence, 2);
	}
	return usingVirtualBall ? "fallback" : "waiting";
}

ofRectangle estimateBitmapTextBounds(const std::string& text) {
	float lineWidth = 0.0f;
	float maxWidth = 0.0f;
	int lineCount = 1;

	for (char ch : text) {
		if (ch == '\n') {
			maxWidth = std::max(maxWidth, lineWidth);
			lineWidth = 0.0f;
			++lineCount;
			continue;
		}
		lineWidth += 8.0f;
	}

	maxWidth = std::max(maxWidth, lineWidth);
	return ofRectangle(0.0f, 0.0f, maxWidth, static_cast<float>(lineCount) * 13.0f);
}

}

void DebugRenderer::draw(
	const ofTexture& videoTexture,
	const HandState* hand,
	const BallState& ball,
	const GripContext& context,
	const GripFeatures& features,
	const PitchClassification& classification,
	const std::string& selectedLabel,
	const std::string& autoLabel,
	bool recording,
	int recordedFrames,
	int keptFrames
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

		for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
			if (!features.touchingBall[finger]) {
				continue;
			}
			const std::size_t tipIndex = 4 + (finger * 4);
			ofNoFill();
			ofSetColor(64, 255, 136);
			ofSetLineWidth(2.0f);
			ofDrawCircle(hand->landmarks[tipIndex].pixel.x, hand->landmarks[tipIndex].pixel.y, 11.0f);
			ofFill();
		}
	}

	if (config_.showBallTrackingDiagnostics && (ball.detected || ball.visibleFrames > 0 || ball.missingFrames > 0)) {
		ofNoFill();
		ofSetLineWidth(1.5f);
		ofSetColor(70, 176, 255, ball.detected ? 140 : 80);
		ofDrawRectangle(ball.searchRegion);
		drawCrosshair(ball.predictedCenterPx, std::max(10.0f, ball.predictedRadiusPx * 0.7f), ofColor(80, 176, 255, 220));
	}

	if (ball.detected) {
		const ofColor trackingColor = ballStatusColor(ball, context.usingVirtualBall);

		ofNoFill();
		ofSetColor(trackingColor);
		ofSetLineWidth(ball.stable ? 3.0f : 2.0f);
		ofDrawCircle(ball.centerPx, std::max(ball.radiusPx, 4.0f));
		if (!ball.contour.getVertices().empty()) {
			ball.contour.draw();
		}
		drawCrosshair(ball.centerPx, std::max(8.0f, ball.radiusPx * 0.55f), trackingColor);

		ofSetColor(trackingColor, 220);
		const glm::vec2 velocityTip = ball.centerPx + (ball.velocityPxPerSec * 0.06f);
		ofDrawLine(ball.centerPx, velocityTip);
		ofFill();
		ofDrawCircle(ball.centerPx, 3.0f);
		ofDrawCircle(velocityTip, 2.5f);

		if (config_.showBallTrackingDiagnostics) {
			const float labelX = ofClamp(ball.centerPx.x + ball.radiusPx + 14.0f, 12.0f, videoTexture.getWidth() - 220.0f);
			const float labelY = ofClamp(ball.centerPx.y - ball.radiusPx - 10.0f, 18.0f, videoTexture.getHeight() - 18.0f);
			drawShadowText(ballStatusText(ball, context.usingVirtualBall), labelX, labelY, trackingColor);
		}

		ofFill();
	}

	ofPopMatrix();

	if (!config_.enabled) {
		return;
	}

	if (config_.showLargePitchBanner) {
		const ofColor accentColor = classification.sequenceRejected
			? ofColor(232, 132, 132)
			: (classification.stable ? ofColor(248, 250, 252) : ofColor(236, 214, 164));
		const std::string titleText = std::string(pitchTypeToCode(classification.type)) + "  " + pitchTypeToString(classification.type);
		const std::string detailText = std::string(classification.sequenceRejected ? "unstable" : (classification.stable ? "live" : "classifying"))
			+ "  |  confidence " + ofToString(classification.confidence, 2)
			+ "  |  stability " + ofToString(classification.sequenceStability, 2);
		const float titleScale = 2.45f;
		const ofRectangle titleBox = estimateBitmapTextBounds(titleText);
		const ofRectangle detailBox = estimateBitmapTextBounds(detailText);
		const float titleX = (ofGetWidth() - (titleBox.width * titleScale)) * 0.5f;
		const float detailX = (ofGetWidth() - detailBox.width) * 0.5f;
		const float titleY = 34.0f;
		const float detailY = 76.0f;

		drawScaledShadowText(titleText, titleX, titleY, titleScale, accentColor);
		drawShadowText(detailText, detailX, detailY, ofColor(214, 222, 230));
	}

	if (config_.showBallTrackingDiagnostics) {
		const ofColor trackingColor = ballStatusColor(ball, context.usingVirtualBall);
		const std::string badgeText = ballStatusText(ball, context.usingVirtualBall)
			+ "  |  " + ballSourceText(ball, context.usingVirtualBall)
			+ "  |  " + ballConfidenceText(ball, context.usingVirtualBall);
		const ofRectangle badgeBox = estimateBitmapTextBounds(badgeText);
		drawBadge(
			badgeText,
			ofGetWidth() - badgeBox.width - 48.0f,
			20.0f,
			ofColor(trackingColor, 42),
			trackingColor
		);
	}

	float y = 26.0f;
	drawShadowText("Pitch: " + std::string(pitchTypeToString(classification.type)) + " (" + ofToString(classification.confidence, 2) + ")", 24.0f, y);
	y += 22.0f;

	const std::string labelText = selectedLabel.empty() ? "unassigned" : selectedLabel;
	const std::string assistText = autoLabel.empty() ? "n/a" : autoLabel;
	drawShadowText("Dataset: " + std::string(recording ? "REC" : "idle") + " label=" + labelText + " assist=" + assistText + " frames=" + ofToString(recordedFrames) + " keep=" + ofToString(keptFrames), 24.0f, y);
	y += 22.0f;

	if (hand) {
		drawShadowText("Hand quality: " + ofToString(hand->qualityScore, 2) + " presence: " + ofToString(hand->presenceScore, 2) + " stability: " + ofToString(classification.sequenceStability, 2), 24.0f, y);
		y += 22.0f;
	}

	const std::string ballStateText = ball.detected
		? "tracked/" + std::string(ballTrackingSourceToString(ball.source))
		: (context.usingVirtualBall ? "virtual" : "none");
	drawShadowText("Ball: " + ballStateText + " contacts: " + ofToString(features.contactCount), 24.0f, y);
	y += 22.0f;

	if (!config_.minimalMode && config_.showBallTrackingDiagnostics && (ball.detected || ball.predicted || ball.handGuided)) {
		drawShadowText(
			"Ball quality: hand " + ofToString(ball.handSupportScore, 2)
			+ " radius-fit " + ofToString(ball.radiusConsistencyScore, 2)
			+ " value " + ofToString(ball.meanValue, 0)
			+ " sat " + ofToString(ball.meanSaturation, 0)
			+ " seam " + ofToString(ball.seamScore, 2)
			+ " red-ratio " + ofToString(ball.seamPixelRatio, 3),
			24.0f,
			y
		);
		y += 22.0f;
	}

	if (!config_.minimalMode && !classification.reasoning.empty()) {
		drawShadowText("Why: " + classification.reasoning, 24.0f, y);
		y += 22.0f;
	}

	if (!config_.minimalMode && config_.showFingerMetrics) {
		drawShadowText("Finger states: " + fingerStateSummary(features), 24.0f, y);
		y += 22.0f;
		drawShadowText("Curl T/I/M/R/P: "
			+ ofToString(features.thumbCurl, 2) + " / "
			+ ofToString(features.indexCurl, 2) + " / "
			+ ofToString(features.middleCurl, 2) + " / "
			+ ofToString(features.ringCurl, 2) + " / "
			+ ofToString(features.pinkyCurl, 2), 24.0f, y);
		y += 22.0f;
		drawShadowText("Thumb rel. I/M/R/P: "
			+ ofToString(features.thumbIndexDist, 2) + " / "
			+ ofToString(features.thumbMiddleDist, 2) + " / "
			+ ofToString(features.thumbRingDist, 2) + " / "
			+ ofToString(features.thumbPinkyDist, 2), 24.0f, y);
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

void DebugRenderer::drawShadowText(const std::string& text, float x, float y, const ofColor& color) {
	ofSetColor(0, 0, 0, 180);
	ofDrawBitmapString(text, x + 1.0f, y + 1.0f);
	ofSetColor(color);
	ofDrawBitmapString(text, x, y);
}

void DebugRenderer::drawScaledShadowText(const std::string& text, float x, float y, float scale, const ofColor& color) {
	ofPushMatrix();
	ofTranslate(x, y);
	ofScale(scale, scale);
	drawShadowText(text, 0.0f, 0.0f, color);
	ofPopMatrix();
}

void DebugRenderer::drawBadge(const std::string& text, float x, float y, const ofColor& fillColor, const ofColor& textColor) {
	const ofRectangle box = estimateBitmapTextBounds(text);
	const float paddingX = 12.0f;
	const float paddingY = 8.0f;

	ofSetColor(fillColor);
	ofDrawRectangle(x, y, box.width + (paddingX * 2.0f), box.height + (paddingY * 2.0f));
	ofNoFill();
	ofSetColor(textColor);
	ofSetLineWidth(1.5f);
	ofDrawRectangle(x, y, box.width + (paddingX * 2.0f), box.height + (paddingY * 2.0f));
	ofFill();

	drawShadowText(text, x + paddingX, y + paddingY + box.height - 2.0f, textColor);
}

void DebugRenderer::drawCrosshair(const glm::vec2& centerPx, float radiusPx, const ofColor& color) {
	ofSetColor(color);
	ofSetLineWidth(2.0f);
	ofDrawLine(centerPx.x - radiusPx, centerPx.y, centerPx.x + radiusPx, centerPx.y);
	ofDrawLine(centerPx.x, centerPx.y - radiusPx, centerPx.x, centerPx.y + radiusPx);
}

}
