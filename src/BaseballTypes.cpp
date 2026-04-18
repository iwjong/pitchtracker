#include "BaseballTypes.h"

namespace baseball {

namespace {

constexpr std::array<PitchType, kPitchClassCount> kAllPitchTypes = {
	PitchType::FourSeamFastball,
	PitchType::TwoSeamFastball,
	PitchType::Sinker,
	PitchType::Cutter,
	PitchType::Slider,
	PitchType::Curveball,
	PitchType::KnuckleCurve,
	PitchType::Sweeper,
	PitchType::Changeup,
	PitchType::Splitter,
	PitchType::Forkball,
	PitchType::Knuckleball
};

}

const char* pitchTypeToString(PitchType type) {
	switch (type) {
		case PitchType::FourSeamFastball: return "4-Seam Fastball";
		case PitchType::TwoSeamFastball: return "2-Seam Fastball";
		case PitchType::Sinker: return "Sinker";
		case PitchType::Cutter: return "Cutter";
		case PitchType::Slider: return "Slider";
		case PitchType::Curveball: return "Curveball";
		case PitchType::KnuckleCurve: return "Knuckle Curve";
		case PitchType::Sweeper: return "Sweeper";
		case PitchType::Changeup: return "Changeup";
		case PitchType::Splitter: return "Splitter";
		case PitchType::Forkball: return "Forkball";
		case PitchType::Knuckleball: return "Knuckleball";
		default: return "Unknown";
	}
}

const char* pitchTypeToCode(PitchType type) {
	switch (type) {
		case PitchType::FourSeamFastball: return "FF";
		case PitchType::TwoSeamFastball: return "FT";
		case PitchType::Sinker: return "SI";
		case PitchType::Cutter: return "FC";
		case PitchType::Slider: return "SL";
		case PitchType::Curveball: return "CU";
		case PitchType::KnuckleCurve: return "KC";
		case PitchType::Sweeper: return "ST";
		case PitchType::Changeup: return "CH";
		case PitchType::Splitter: return "FS";
		case PitchType::Forkball: return "FO";
		case PitchType::Knuckleball: return "KN";
		default: return "UN";
	}
}

PitchType pitchTypeFromCode(const std::string& code) {
	for (PitchType type : kAllPitchTypes) {
		if (code == pitchTypeToCode(type)) {
			return type;
		}
	}
	return PitchType::Unknown;
}

const char* ballTrackingSourceToString(BallTrackingSource source) {
	switch (source) {
		case BallTrackingSource::HSV: return "HSV";
		case BallTrackingSource::KalmanPrediction: return "Kalman";
		case BallTrackingSource::YOLOFallback: return "YOLO";
		default: return "None";
	}
}

const char* fingerToString(FingerId finger) {
	switch (finger) {
		case FingerId::Thumb: return "Thumb";
		case FingerId::Index: return "Index";
		case FingerId::Middle: return "Middle";
		case FingerId::Ring: return "Ring";
		case FingerId::Pinky: return "Pinky";
		default: return "Unknown";
	}
}

std::size_t toIndex(FingerId finger) {
	return static_cast<std::size_t>(finger);
}

const std::array<PitchType, kPitchClassCount>& allPitchTypes() {
	return kAllPitchTypes;
}

}
