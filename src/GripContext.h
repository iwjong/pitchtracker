#pragma once

#include "BaseballTypes.h"

namespace baseball {

class GripContextSystem {
public:
	struct Config {
		float virtualBallRadiusGrip = 0.72f;
		float contactPaddingPx = 8.0f;
		float contactDistanceScale = 1.15f;
		float virtualBallSmoothing = 0.35f;
	};

	GripContext update(const HandState* hand, const BallState& ballState);
	void reset();

	Config& getConfig();
	const Config& getConfig() const;

private:
	Config config_;
	glm::vec3 smoothedVirtualBall_ = glm::vec3(0.0f);
	bool hasVirtualBall_ = false;
};

}
