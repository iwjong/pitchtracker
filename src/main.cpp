#include "ofMain.h"
#include "ofApp.h"

namespace {
	constexpr int kWindowWidth = 1920;
	constexpr int kWindowHeight = 1080;
}

//========================================================================
int main( ){

	ofGLFWWindowSettings settings;
	settings.setSize(kWindowWidth, kWindowHeight);
	settings.windowMode = OF_WINDOW;
	settings.resizable = true;

	auto window = ofCreateWindow(settings);

	ofRunApp(window, std::make_shared<ofApp>());
	ofRunMainLoop();

}
