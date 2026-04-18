#pragma once

#include "BaseballTypes.h"
#include <cstdint>
#include <vector>

namespace baseball {

struct DatasetStatus {
	bool recording = false;
	std::string selectedLabel;
	std::string manualLabel;
	std::string autoLabel;
	std::string resolvedLabel;
	std::string lastSavedPath;
	std::size_t totalFrames = 0;
	std::size_t keptFrames = 0;
};

class DatasetBuilder {
public:
	struct Config {
		std::string outputDirectory = "dataset/grips";
		bool writeCsv = true;
		bool includeRejectedSamples = true;
		bool allowVirtualBall = true;
		bool requireStableBall = false;
		bool requireStableFeatures = false;
		float minHandQuality = 0.48f;
		float minPresenceScore = 0.55f;
		float minBallConfidence = 0.20f;
		float minTemporalStability = 0.58f;
		float minAutoLabelConfidence = 0.60f;
		int maxMissingLandmarks = 0;
		int minContactCount = 0;
	};

	void setup();
	void setup(const Config& config);
	void beginSequence(double timestampSec);
	bool endSequence(double timestampSec);
	void cancelSequence();
	void toggleRecording(double timestampSec);

	void update(
		const HandState* hand,
		const BallState& ball,
		const GripFeatures& features,
		const PitchClassification& classification,
		double timestampSec,
		std::uint64_t frameIndex
	);

	bool isRecording() const;
	void selectNextLabel();
	void selectPreviousLabel();
	void setSelectedLabel(const std::string& label);
	std::string getSelectedLabel() const;
	const std::string& getAutoLabelAssist() const;
	const DatasetStatus& getStatus() const;
	const GripSequence& getCurrentSequence() const;

	Config& getConfig();
	const Config& getConfig() const;

	static const std::array<std::string, 12>& getPitchLabels();

private:
	GripSample buildSample(
		const HandState* hand,
		const BallState& ball,
		const GripFeatures& features,
		const PitchClassification& classification,
		double timestampSec,
		std::uint64_t frameIndex
	) const;

	void applyCleaningRules(GripSample& sample) const;
	bool saveSequence(GripSequence& sequence);
	void refreshStatus();

	static int indexForLabel(const std::string& label);
	static std::string labelForClassification(const PitchClassification& classification, float minConfidence);
	static std::string resolveLabel(const GripSequence& sequence);
	static std::string csvEscape(const std::string& value);
	static ofJson vec2ToJson(const glm::vec2& value);
	static ofJson vec3ToJson(const glm::vec3& value);
	static ofJson landmarkToJson(const LandmarkSample& landmark);
	static ofJson featuresToJson(const GripFeatures& features);
	static ofJson sampleToJson(const GripSample& sample);
	static ofJson sequenceToJson(const GripSequence& sequence, bool includeRejectedSamples);

	Config config_;
	GripSequence currentSequence_;
	DatasetStatus status_;
	std::array<int, 12> autoLabelCounts_ = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	std::size_t sequenceCounter_ = 0;
	int selectedLabelIndex_ = -1;
	std::string autoLabelAssist_;
};

}
