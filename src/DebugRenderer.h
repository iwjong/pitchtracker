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
	};

	void draw(
		const ofTexture& videoTexture,
		const HandState* hand,
		const BallState& ball,
		const GripContext& context,
		const GripFeatures& features,
		const PitchClassification& classification
	) const;

	Config& getConfig();
	const Config& getConfig() const;

private:
	static void drawShadowText(const std::string& text, float x, float y);

	Config config_;
};

}
