#include "DatasetBuilder.h"

namespace baseball {

namespace {

constexpr std::array<const char*, 12> kPitchLabels = {
	"FF", "FT", "SI", "FC", "SL", "CU", "KC", "ST", "CH", "FS", "FO", "KN"
};

std::string joinStrings(const std::vector<std::string>& values, const std::string& delimiter) {
	std::string result;
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i > 0) {
			result += delimiter;
		}
		result += values[i];
	}
	return result;
}

}

void DatasetBuilder::setup(const Config& config) {
	config_ = config;
	currentSequence_ = GripSequence();
	status_ = DatasetStatus();
	autoLabelCounts_.fill(0);
	sequenceCounter_ = 0;
	selectedLabelIndex_ = -1;
	autoLabelAssist_.clear();

	ofDirectory outputDirectory(ofToDataPath(config_.outputDirectory, true));
	outputDirectory.create(true);
	refreshStatus();
}

void DatasetBuilder::setup() {
	setup(Config());
}

void DatasetBuilder::beginSequence(double timestampSec) {
	currentSequence_ = GripSequence();
	currentSequence_.sequenceId = "grip_" + ofGetTimestampString("%Y%m%d_%H%M%S") + "_" + ofToString(sequenceCounter_++);
	currentSequence_.createdAt = ofGetTimestampString("%Y-%m-%dT%H:%M:%S%z");
	currentSequence_.startTimestampSec = timestampSec;
	currentSequence_.manualLabel = getSelectedLabel();
	autoLabelCounts_.fill(0);
	status_.recording = true;
	refreshStatus();
}

bool DatasetBuilder::endSequence(double timestampSec) {
	if (!status_.recording) {
		return false;
	}

	currentSequence_.endTimestampSec = timestampSec;
	status_.recording = false;
	const bool saved = saveSequence(currentSequence_);
	currentSequence_ = GripSequence();
	refreshStatus();
	return saved;
}

void DatasetBuilder::cancelSequence() {
	status_.recording = false;
	currentSequence_ = GripSequence();
	autoLabelCounts_.fill(0);
	refreshStatus();
}

void DatasetBuilder::toggleRecording(double timestampSec) {
	if (status_.recording) {
		endSequence(timestampSec);
	} else {
		beginSequence(timestampSec);
	}
}

void DatasetBuilder::update(
	const HandState* hand,
	const BallState& ball,
	const GripFeatures& features,
	const PitchClassification& classification,
	double timestampSec,
	std::uint64_t frameIndex
) {
	autoLabelAssist_ = labelForClassification(classification, config_.minAutoLabelConfidence);

	if (!status_.recording) {
		refreshStatus();
		return;
	}

	if (currentSequence_.samples.empty()) {
		currentSequence_.startTimestampSec = timestampSec;
	}

	currentSequence_.manualLabel = getSelectedLabel();
	currentSequence_.endTimestampSec = timestampSec;

	GripSample sample = buildSample(hand, ball, features, classification, timestampSec, frameIndex);
	applyCleaningRules(sample);
	currentSequence_.samples.push_back(sample);

	if (currentSequence_.handSide.empty() && hand && hand->detected) {
		currentSequence_.handSide = hand->isRightHand ? "right" : "left";
	}

	if (!sample.autoLabel.empty()) {
		const int labelIndex = indexForLabel(sample.autoLabel);
		if (labelIndex >= 0) {
			autoLabelCounts_[labelIndex]++;
		}
	}

	refreshStatus();
}

bool DatasetBuilder::isRecording() const {
	return status_.recording;
}

void DatasetBuilder::selectNextLabel() {
	if (selectedLabelIndex_ < 0) {
		selectedLabelIndex_ = 0;
	} else {
		selectedLabelIndex_ = (selectedLabelIndex_ + 1) % static_cast<int>(kPitchLabels.size());
	}

	if (status_.recording) {
		currentSequence_.manualLabel = getSelectedLabel();
	}
	refreshStatus();
}

void DatasetBuilder::selectPreviousLabel() {
	if (selectedLabelIndex_ < 0) {
		selectedLabelIndex_ = static_cast<int>(kPitchLabels.size()) - 1;
	} else {
		selectedLabelIndex_--;
		if (selectedLabelIndex_ < 0) {
			selectedLabelIndex_ = static_cast<int>(kPitchLabels.size()) - 1;
		}
	}

	if (status_.recording) {
		currentSequence_.manualLabel = getSelectedLabel();
	}
	refreshStatus();
}

void DatasetBuilder::setSelectedLabel(const std::string& label) {
	selectedLabelIndex_ = indexForLabel(label);
	if (status_.recording) {
		currentSequence_.manualLabel = getSelectedLabel();
	}
	refreshStatus();
}

std::string DatasetBuilder::getSelectedLabel() const {
	if (selectedLabelIndex_ < 0 || selectedLabelIndex_ >= static_cast<int>(kPitchLabels.size())) {
		return "";
	}
	return kPitchLabels[selectedLabelIndex_];
}

const std::string& DatasetBuilder::getAutoLabelAssist() const {
	return autoLabelAssist_;
}

const DatasetStatus& DatasetBuilder::getStatus() const {
	return status_;
}

const GripSequence& DatasetBuilder::getCurrentSequence() const {
	return currentSequence_;
}

DatasetBuilder::Config& DatasetBuilder::getConfig() {
	return config_;
}

const DatasetBuilder::Config& DatasetBuilder::getConfig() const {
	return config_;
}

const std::array<std::string, 12>& DatasetBuilder::getPitchLabels() {
	static const std::array<std::string, 12> labels = {
		"FF", "FT", "SI", "FC", "SL", "CU", "KC", "ST", "CH", "FS", "FO", "KN"
	};
	return labels;
}

GripSample DatasetBuilder::buildSample(
	const HandState* hand,
	const BallState& ball,
	const GripFeatures& features,
	const PitchClassification& classification,
	double timestampSec,
	std::uint64_t frameIndex
) const {
	GripSample sample;
	sample.frameIndex = frameIndex;
	sample.timestampSec = timestampSec;
	sample.manualLabel = currentSequence_.manualLabel;
	sample.autoLabel = labelForClassification(classification, config_.minAutoLabelConfidence);
	sample.classifierLabel = classification.type == PitchType::Unknown ? "" : pitchTypeToString(classification.type);
	sample.classifierConfidence = classification.confidence;
	sample.classifierStable = classification.stable;
	sample.ballDetected = ball.detected;
	sample.ballStable = ball.stable;
	sample.ballConfidence = ball.confidence;
	sample.ballRadiusPx = ball.radiusPx;
	sample.ballPositionPx = ball.centerPx;
	sample.features = features;
	sample.usingVirtualBall = features.usingVirtualBall;

	if (!hand) {
		return sample;
	}

	sample.handDetected = hand->detected;
	sample.handValid = hand->valid;
	sample.isRightHand = hand->isRightHand;
	sample.handQualityScore = hand->qualityScore;
	sample.handPresenceScore = hand->presenceScore;
	sample.palmCenterPixel = hand->palmCenterPixel;
	sample.palmCenterWorld = hand->palmCenterWorld;
	sample.palmNormal = hand->palmNormal;
	sample.landmarks = hand->landmarks;
	return sample;
}

void DatasetBuilder::applyCleaningRules(GripSample& sample) const {
	sample.keep = true;
	sample.rejectionReasons.clear();

	if (!sample.handDetected) {
		sample.rejectionReasons.push_back("hand_not_detected");
	}
	if (!sample.handValid) {
		sample.rejectionReasons.push_back("hand_invalid");
	}
	if (sample.handQualityScore < config_.minHandQuality) {
		sample.rejectionReasons.push_back("low_hand_quality");
	}
	if (sample.handPresenceScore < config_.minPresenceScore) {
		sample.rejectionReasons.push_back("low_presence");
	}
	if (sample.features.missingLandmarks || sample.features.missingLandmarkCount > config_.maxMissingLandmarks) {
		sample.rejectionReasons.push_back("missing_landmarks");
	}
	if (sample.features.temporalStability < config_.minTemporalStability) {
		sample.rejectionReasons.push_back("unstable_tracking");
	}
	if (sample.features.lowConfidence) {
		sample.rejectionReasons.push_back("low_confidence");
	}
	if (sample.features.contactCount < config_.minContactCount) {
		sample.rejectionReasons.push_back("insufficient_contact");
	}
	if (!config_.allowVirtualBall && sample.usingVirtualBall) {
		sample.rejectionReasons.push_back("virtual_ball_disallowed");
	}
	if (config_.requireStableBall && sample.ballDetected && !sample.ballStable) {
		sample.rejectionReasons.push_back("ball_not_stable");
	}
	if (config_.requireStableFeatures && !sample.features.stable) {
		sample.rejectionReasons.push_back("features_not_stable");
	}
	if (sample.ballDetected && sample.ballConfidence < config_.minBallConfidence) {
		sample.rejectionReasons.push_back("low_ball_confidence");
	}

	sample.keep = sample.rejectionReasons.empty();
}

bool DatasetBuilder::saveSequence(GripSequence& sequence) {
	if (sequence.samples.empty()) {
		return false;
	}

	sequence.totalFrames = sequence.samples.size();
	sequence.keptFrames = 0;
	for (const auto& sample : sequence.samples) {
		if (sample.keep) {
			sequence.keptFrames++;
		}
	}
	sequence.rejectedFrames = sequence.totalFrames - sequence.keptFrames;

	int bestIndex = -1;
	int bestCount = 0;
	for (std::size_t i = 0; i < autoLabelCounts_.size(); ++i) {
		if (autoLabelCounts_[i] > bestCount) {
			bestCount = autoLabelCounts_[i];
			bestIndex = static_cast<int>(i);
		}
	}
	sequence.autoLabel = bestIndex >= 0 ? kPitchLabels[bestIndex] : "";
	sequence.resolvedLabel = resolveLabel(sequence);
	if (sequence.handSide.empty()) {
		sequence.handSide = "unknown";
	}

	ofDirectory rootDirectory(ofToDataPath(config_.outputDirectory, true));
	rootDirectory.create(true);
	const std::string labelDirectoryName = sequence.resolvedLabel.empty() ? "UNLABELED" : sequence.resolvedLabel;
	ofDirectory labelDirectory(rootDirectory.getAbsolutePath() + "/" + labelDirectoryName);
	labelDirectory.create(true);

	const std::string basePath = labelDirectory.getAbsolutePath() + "/" + sequence.sequenceId;
	const ofJson json = sequenceToJson(sequence, config_.includeRejectedSamples);

	ofFile jsonFile(basePath + ".json", ofFile::WriteOnly);
	jsonFile << json.dump(2);
	jsonFile.close();

	if (config_.writeCsv) {
		std::string csv;
		csv += "sequence_id,frame_index,timestamp_sec,manual_label,auto_label,classifier_label,classifier_confidence,keep,rejection_reasons,hand_detected,hand_valid,ball_detected,ball_stable,using_virtual_ball,temporal_stability,contact_count,thumb_curl,index_curl,middle_curl,ring_curl,pinky_curl,thumb_index_dist,index_middle_spread,middle_ring_spread,ring_pinky_spread,hand_ball_distance_px,ball_normal_offset,mean_landmark_motion\n";
		for (const auto& sample : sequence.samples) {
			if (!config_.includeRejectedSamples && !sample.keep) {
				continue;
			}
			csv += csvEscape(sequence.sequenceId) + ",";
			csv += ofToString(sample.frameIndex) + ",";
			csv += ofToString(sample.timestampSec, 6) + ",";
			csv += csvEscape(sample.manualLabel) + ",";
			csv += csvEscape(sample.autoLabel) + ",";
			csv += csvEscape(sample.classifierLabel) + ",";
			csv += ofToString(sample.classifierConfidence, 4) + ",";
			csv += sample.keep ? "1," : "0,";
			csv += csvEscape(joinStrings(sample.rejectionReasons, "|")) + ",";
			csv += sample.handDetected ? "1," : "0,";
			csv += sample.handValid ? "1," : "0,";
			csv += sample.ballDetected ? "1," : "0,";
			csv += sample.ballStable ? "1," : "0,";
			csv += sample.usingVirtualBall ? "1," : "0,";
			csv += ofToString(sample.features.temporalStability, 4) + ",";
			csv += ofToString(sample.features.contactCount) + ",";
			csv += ofToString(sample.features.thumbCurl, 4) + ",";
			csv += ofToString(sample.features.indexCurl, 4) + ",";
			csv += ofToString(sample.features.middleCurl, 4) + ",";
			csv += ofToString(sample.features.ringCurl, 4) + ",";
			csv += ofToString(sample.features.pinkyCurl, 4) + ",";
			csv += ofToString(sample.features.thumbIndexDist, 4) + ",";
			csv += ofToString(sample.features.indexMiddleSpread, 4) + ",";
			csv += ofToString(sample.features.middleRingSpread, 4) + ",";
			csv += ofToString(sample.features.ringPinkySpread, 4) + ",";
			csv += ofToString(sample.features.handBallDistancePx, 4) + ",";
			csv += ofToString(sample.features.ballNormalOffset, 4) + ",";
			csv += ofToString(sample.features.meanLandmarkMotion, 4) + "\n";
		}

		ofFile csvFile(basePath + ".csv", ofFile::WriteOnly);
		csvFile << csv;
		csvFile.close();
	}

	status_.lastSavedPath = basePath + ".json";
	autoLabelCounts_.fill(0);
	return true;
}

void DatasetBuilder::refreshStatus() {
	status_.selectedLabel = getSelectedLabel();
	status_.manualLabel = currentSequence_.manualLabel;
	status_.autoLabel = autoLabelAssist_;
	status_.resolvedLabel = currentSequence_.resolvedLabel;
	status_.totalFrames = currentSequence_.samples.size();
	status_.keptFrames = 0;
	for (const auto& sample : currentSequence_.samples) {
		if (sample.keep) {
			status_.keptFrames++;
		}
	}
}

int DatasetBuilder::indexForLabel(const std::string& label) {
	for (std::size_t i = 0; i < kPitchLabels.size(); ++i) {
		if (label == kPitchLabels[i]) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

std::string DatasetBuilder::labelForClassification(const PitchClassification& classification, float minConfidence) {
	PitchType candidateType = classification.type;
	if (candidateType == PitchType::Unknown && !classification.scores.empty() && classification.scores.front().score >= minConfidence) {
		candidateType = classification.scores.front().type;
	}
	if (classification.confidence < minConfidence || candidateType == PitchType::Unknown) {
		return "";
	}
	return pitchTypeToCode(candidateType);
}

std::string DatasetBuilder::resolveLabel(const GripSequence& sequence) {
	if (!sequence.manualLabel.empty()) {
		return sequence.manualLabel;
	}
	if (!sequence.autoLabel.empty()) {
		return sequence.autoLabel;
	}
	return "UNLABELED";
}

std::string DatasetBuilder::csvEscape(const std::string& value) {
	std::string escaped = value;
	std::size_t position = 0;
	while ((position = escaped.find('"', position)) != std::string::npos) {
		escaped.insert(position, 1, '"');
		position += 2;
	}
	return "\"" + escaped + "\"";
}

ofJson DatasetBuilder::vec2ToJson(const glm::vec2& value) {
	return ofJson{
		{ "x", value.x },
		{ "y", value.y }
	};
}

ofJson DatasetBuilder::vec3ToJson(const glm::vec3& value) {
	return ofJson{
		{ "x", value.x },
		{ "y", value.y },
		{ "z", value.z }
	};
}

ofJson DatasetBuilder::landmarkToJson(const LandmarkSample& landmark) {
	return ofJson{
		{ "pixel", vec3ToJson(landmark.pixel) },
		{ "normalized", vec3ToJson(landmark.normalized) },
		{ "world", vec3ToJson(landmark.world) },
		{ "grip", vec3ToJson(landmark.grip) },
		{ "motion", landmark.motion },
		{ "valid", landmark.valid }
	};
}

ofJson DatasetBuilder::featuresToJson(const GripFeatures& features) {
	ofJson curls = ofJson::array();
	ofJson fingerCurled = ofJson::array();
	ofJson spreads = ofJson::array();
	ofJson fingerBallDistancePx = ofJson::array();
	ofJson fingerBallDistanceGrip = ofJson::array();
	ofJson fingerToBallGrip = ofJson::array();
	ofJson touchingBall = ofJson::array();

	for (std::size_t finger = 0; finger < kFingerCount; ++finger) {
		curls.push_back(features.fingerCurl[finger]);
		fingerCurled.push_back(features.fingerCurled[finger]);
		fingerBallDistancePx.push_back(features.fingerBallDistancePx[finger]);
		fingerBallDistanceGrip.push_back(features.fingerBallDistanceGrip[finger]);
		fingerToBallGrip.push_back(vec3ToJson(features.fingerToBallGrip[finger]));
		touchingBall.push_back(features.touchingBall[finger]);
	}
	for (float spread : features.adjacentSpread) {
		spreads.push_back(spread);
	}

	return ofJson{
		{ "valid", features.valid },
		{ "stable", features.stable },
		{ "stableFrames", features.stableFrames },
		{ "lowConfidence", features.lowConfidence },
		{ "unstableTracking", features.unstableTracking },
		{ "missingLandmarks", features.missingLandmarks },
		{ "missingLandmarkCount", features.missingLandmarkCount },
		{ "usingVirtualBall", features.usingVirtualBall },
		{ "thumbCurl", features.thumbCurl },
		{ "indexCurl", features.indexCurl },
		{ "middleCurl", features.middleCurl },
		{ "ringCurl", features.ringCurl },
		{ "pinkyCurl", features.pinkyCurl },
		{ "thumbIndexDist", features.thumbIndexDist },
		{ "thumbMiddleDist", features.thumbMiddleDist },
		{ "thumbRingDist", features.thumbRingDist },
		{ "thumbPinkyDist", features.thumbPinkyDist },
		{ "thumbBallDistanceGrip", features.thumbBallDistanceGrip },
		{ "indexMiddleSpread", features.indexMiddleSpread },
		{ "middleRingSpread", features.middleRingSpread },
		{ "ringPinkySpread", features.ringPinkySpread },
		{ "fingerSpread", features.fingerSpread },
		{ "palmPitch", features.palmPitch },
		{ "palmYaw", features.palmYaw },
		{ "ballNormalOffset", features.ballNormalOffset },
		{ "handBallDistancePx", features.handBallDistancePx },
		{ "handBallDistanceGrip", features.handBallDistanceGrip },
		{ "handQualityScore", features.handQualityScore },
		{ "handPresenceScore", features.handPresenceScore },
		{ "ballConfidence", features.ballConfidence },
		{ "meanLandmarkMotion", features.meanLandmarkMotion },
		{ "landmarkMotionJitter", features.landmarkMotionJitter },
		{ "ballSpeedPxPerSec", features.ballSpeedPxPerSec },
		{ "contactStability", features.contactStability },
		{ "temporalStability", features.temporalStability },
		{ "contactCount", features.contactCount },
		{ "ballOffsetFromPalmPx", vec2ToJson(features.ballOffsetFromPalmPx) },
		{ "ballOffsetFromPalmGrip", vec3ToJson(features.ballOffsetFromPalmGrip) },
		{ "fingerCurl", curls },
		{ "fingerCurled", fingerCurled },
		{ "adjacentSpread", spreads },
		{ "fingerBallDistancePx", fingerBallDistancePx },
		{ "fingerBallDistanceGrip", fingerBallDistanceGrip },
		{ "fingerToBallGrip", fingerToBallGrip },
		{ "touchingBall", touchingBall }
	};
}

ofJson DatasetBuilder::sampleToJson(const GripSample& sample) {
	ofJson landmarks = ofJson::array();
	for (const auto& landmark : sample.landmarks) {
		landmarks.push_back(landmarkToJson(landmark));
	}

	return ofJson{
		{ "frameIndex", sample.frameIndex },
		{ "timestampSec", sample.timestampSec },
		{ "manualLabel", sample.manualLabel },
		{ "autoLabel", sample.autoLabel },
		{ "classifierLabel", sample.classifierLabel },
		{ "classifierConfidence", sample.classifierConfidence },
		{ "classifierStable", sample.classifierStable },
		{ "keep", sample.keep },
		{ "rejectionReasons", sample.rejectionReasons },
		{ "handDetected", sample.handDetected },
		{ "handValid", sample.handValid },
		{ "isRightHand", sample.isRightHand },
		{ "ballDetected", sample.ballDetected },
		{ "ballStable", sample.ballStable },
		{ "usingVirtualBall", sample.usingVirtualBall },
		{ "handQualityScore", sample.handQualityScore },
		{ "handPresenceScore", sample.handPresenceScore },
		{ "ballConfidence", sample.ballConfidence },
		{ "ballRadiusPx", sample.ballRadiusPx },
		{ "ballPositionPx", vec2ToJson(sample.ballPositionPx) },
		{ "palmCenterPixel", vec3ToJson(sample.palmCenterPixel) },
		{ "palmCenterWorld", vec3ToJson(sample.palmCenterWorld) },
		{ "palmNormal", vec3ToJson(sample.palmNormal) },
		{ "landmarks", landmarks },
		{ "features", featuresToJson(sample.features) }
	};
}

ofJson DatasetBuilder::sequenceToJson(const GripSequence& sequence, bool includeRejectedSamples) {
	ofJson samples = ofJson::array();
	for (const auto& sample : sequence.samples) {
		if (!includeRejectedSamples && !sample.keep) {
			continue;
		}
		samples.push_back(sampleToJson(sample));
	}

	return ofJson{
		{ "sequenceId", sequence.sequenceId },
		{ "createdAt", sequence.createdAt },
		{ "manualLabel", sequence.manualLabel },
		{ "autoLabel", sequence.autoLabel },
		{ "resolvedLabel", sequence.resolvedLabel },
		{ "handSide", sequence.handSide },
		{ "startTimestampSec", sequence.startTimestampSec },
		{ "endTimestampSec", sequence.endTimestampSec },
		{ "totalFrames", sequence.totalFrames },
		{ "keptFrames", sequence.keptFrames },
		{ "rejectedFrames", sequence.rejectedFrames },
		{ "samples", samples }
	};
}

}
