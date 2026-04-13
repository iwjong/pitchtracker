# Attempt to load a config.make file.
# If none is found, project defaults in config.project.make will be used.
ifneq ($(wildcard config.make),)
	include config.make
endif

# make sure the the OF_ROOT location is defined
ifndef OF_ROOT
	OF_ROOT=../../..
endif

# After Release/Debug build, copy addon dylibs into the .app bundle so the app works when launched from Finder (avoids "check with the developer" crash).
PROJECT_AFTER := $(MAKE) fix-app-bundle

# call the project makefile!
include $(OF_ROOT)/libs/openFrameworksCompiled/project/makefileCommon/compile.project.mk

# Copy addon dylibs (e.g. libpython3.11.dylib) into the app bundle so the app finds them when launched from Finder or make RunRelease.
APP_BIN_NAME ?= $(APPNAME)
fix-app-bundle:
	@mkdir -p bin/$(APP_BIN_NAME).app/Contents/MacOS
	@cp -f bin/*.dylib bin/$(APP_BIN_NAME).app/Contents/MacOS/ 2>/dev/null || true

# Alias: "make release" same as "make Release"
release: Release

# Run release: build if needed (source changed), then run. One command to build + run.
RunRelease: Release
	@cd bin/$(APP_BIN_NAME).app/Contents/MacOS/ && ./$(APP_BIN_NAME)
