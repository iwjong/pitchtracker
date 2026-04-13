#include "BaseballTypes.h"

namespace baseball {

const char* pitchTypeToString(PitchType type) {
	switch (type) {
		case PitchType::FourSeamFastball: return "4-Seam Fastball";
		case PitchType::TwoSeamFastball: return "2-Seam Fastball";
		case PitchType::Slider: return "Slider";
		case PitchType::Curveball: return "Curveball";
		case PitchType::Changeup: return "Changeup";
		case PitchType::Cutter: return "Cutter";
		case PitchType::Splitter: return "Splitter";
		case PitchType::Knuckleball: return "Knuckleball";
		default: return "Unknown";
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

}
