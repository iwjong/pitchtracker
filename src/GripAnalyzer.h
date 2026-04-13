#pragma once

#include "BaseballTypes.h"

namespace baseball {

class GripAnalyzer {
public:
	struct Config {
		float fingerOpenCurlThreshold = 0.30f;
	};

	GripFeatures analyze(const HandState* hand, const GripContext& context) const;

	Config& getConfig();
	const Config& getConfig() const;

private:
	static float computeCurl(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d);
	static float segmentAngle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);

	Config config_;
};

}
