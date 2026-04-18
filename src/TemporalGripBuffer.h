#pragma once

#include "BaseballTypes.h"

namespace baseball {

class TemporalGripBuffer {
public:
	struct Config {
		std::size_t maxSamples = 36;
		bool requireBallOrVirtualBall = true;
		bool requireStableFeatures = false;
	};

	void setup();
	void setup(const Config& config);
	void reset();
	void update(
		const HandState* hand,
		const BallState& ball,
		const GripFeatures& features,
		double timestampSec,
		std::uint64_t frameIndex
	);

	const GripSequence& getSequence() const;

private:
	GripSample buildSample(
		const HandState* hand,
		const BallState& ball,
		const GripFeatures& features,
		double timestampSec,
		std::uint64_t frameIndex
	) const;
	void trimToWindow();
	void refreshStats();

	Config config_;
	GripSequence sequence_;
	std::size_t sequenceCounter_ = 0;
};

}
