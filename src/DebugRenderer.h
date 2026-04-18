#pragma once

#include "BaseballTypes.h"

namespace baseball {

class DebugRenderer {
public:
	struct Config {
		bool enabled = true;
		bool minimalMode = false;
		bool showLandmarkIds = true;
		bool showFingerMetrics = true;
		bool showClassifierScores = true;
		bool showBallTrackingDiagnostics = true;
		bool showLargePitchBanner = true;
	};

	void draw(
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
	) const;

	Config& getConfig();
	const Config& getConfig() const;

private:
	static void drawShadowText(const std::string& text, float x, float y, const ofColor& color = ofColor::white);
	static void drawScaledShadowText(const std::string& text, float x, float y, float scale, const ofColor& color = ofColor::white);
	static void drawBadge(const std::string& text, float x, float y, const ofColor& fillColor, const ofColor& textColor = ofColor::white);
	static void drawCrosshair(const glm::vec2& centerPx, float radiusPx, const ofColor& color);

	Config config_;
};

}
