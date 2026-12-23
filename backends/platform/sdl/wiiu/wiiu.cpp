/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */


#include <sysapp/switch.h>

#include "backends/platform/sdl/wiiu/wiiu.h"
#include "backends/platform/sdl/wiiu/wiiu-usb.h"
#include "backends/platform/sdl/wiiu/release-version.h"
#include "backends/platform/sdl/wiiu/wiiu-diagnostics.h"
#include "backends/platform/sdl/wiiu/wiiu-events.h"
#include "backends/platform/sdl/wiiu/wiiu-log.h"
#include "backends/fs/posix-drives/posix-drives-fs-factory.h"
#include "backends/saves/default/default-saves.h"
#include "common/config-manager.h"
#include "common/fs.h"
#ifdef USE_TTS
#include "backends/platform/sdl/wiiu/wiiu-tts.h"
#include "common/text-to-speech.h"
#endif
#include "common/textconsole.h"

static const char *const kDataRoot = "/vol/external01/scummvm";

OSystem_WiiU::~OSystem_WiiU() {
#ifdef USE_TTS
	// Join synthesis before SDL tears down the mixer.
	delete _textToSpeechManager;
	_textToSpeechManager = nullptr;
#endif
	// Discard text while the event source/window still exist, before SDL's
	// base destructor tears down graphics, audio and finally the video device.
	setFeatureState(kFeatureVirtualKeyboard, false);
	debug(0, "Wii U backend teardown: entering SDL cleanup");
}

void OSystem_WiiU::engineDone() {
	debug(0, "Wii U engineDone: clearing keyboard input");
	setFeatureState(kFeatureVirtualKeyboard, false);
	OSystem_SDL::engineDone();
	debug(0, "Wii U engineDone: hook complete; engine destruction still pending");
}

void OSystem_WiiU::quit() {
	debug(0, "Wii U quit requested");
	setFeatureState(kFeatureVirtualKeyboard, false);
	OSystem_SDL::quit();
}

void OSystem_WiiU::init() {
	DrivesPOSIXFilesystemFactory *factory = new DrivesPOSIXFilesystemFactory();
	factory->addDrive("/vol/external01");
	if (_usb.root())
		factory->addDrive(_usb.root());
	_fsFactory = factory;

	// Do not depend on Aroma's current working directory or HOME.
	const Common::FSNode root(kDataRoot);
	if (!root.exists() && !root.createDirectory())
		warning("Could not create %s", kDataRoot);
	const Common::FSNode saves(Common::Path(kDataRoot).join("saves"));
	if (!saves.exists() && !saves.createDirectory())
		warning("Could not create the Wii U save directory");

	OSystem_SDL::init();
}

// Track the foreground. SDL sends WILLENTERBACKGROUND before it releases the
// foreground to ProcUI. No GX2 command may follow, or an updateScreen ends in
// SDL_UpdateTexture -> GX2Invalidate and crashes the console.
static volatile bool s_wiiuForeground = true;

static int wiiuForegroundWatch(void *, SDL_Event *e) {
	if (e->type == SDL_APP_WILLENTERBACKGROUND || e->type == SDL_APP_TERMINATING)
		s_wiiuForeground = false;
	else if (e->type == SDL_APP_DIDENTERFOREGROUND)
		s_wiiuForeground = true;
	return 1;
}

// Called by ModularGraphicsBackend::updateScreen (modular-backend.cpp)
bool wiiuCanDraw() {
	return s_wiiuForeground;
}

void OSystem_WiiU::initBackend() {
	ConfMan.registerDefault("joystick_num", 0);
	ConfMan.registerDefault("touchpad_mouse_mode", false);
	ConfMan.registerDefault("output_rate", 48000);
	ConfMan.registerDefault("fullscreen", true);
	ConfMan.registerDefault("browser_lastpath", Common::Path("/vol/external01"));
	ConfMan.registerDefault("extrapath", Common::Path(kDataRoot).join("data"));

	ConfMan.setBool("fullscreen", true);
	// Wii U SDL generates touch events from the opened GamePad joystick.
	if (ConfMan.getInt("joystick_num") < 0)
		ConfMan.setInt("joystick_num", 0);

	if (!_savefileManager)
		_savefileManager = new DefaultSaveFileManager(Common::Path(kDataRoot).join("saves"));
	_eventSource = new WiiUEventSource();
	OSystem_SDL::initBackend();
	SDL_AddEventWatch(wiiuForegroundWatch, nullptr);
#ifdef USE_TTS
	_textToSpeechManager = createWiiUSpeechManager(getMixer());
#endif
	logMessage(LogMessageType::kInfo, "ScummVM Wii U port " WIIU_PORT_VERSION "\n");
	WIIU_TRACE("BUILD " WIIU_PORT_VERSION "; automatic lifecycle tracing enabled");
	debug(0, "Wii U SDL backend initialized; config and default saves under %s", kDataRoot);
	debug(0, "Wii U USB: %s", _usb.status());
}

bool OSystem_WiiU::hasFeature(Feature f) {
	if (f == kFeatureVirtualKeyboard)
		return SDL_HasScreenKeyboardSupport() == SDL_TRUE;
	if (f == kFeatureOpenUrl)
		return true;
	if (f == kFeatureFullscreenMode || f == kFeatureIconifyWindow || f == kFeatureClipboardSupport)
		return false;
	return OSystem_SDL::hasFeature(f);
}

bool OSystem_WiiU::openUrl(const Common::String &url) {
	if (!url.hasPrefixIgnoreCase("https://") && !url.hasPrefixIgnoreCase("http://"))
		return false;

	Common::String address(url);
	SysAppBrowserArgs args = {};
	args.url = address.begin();
	args.urlSize = address.size() + 1;
	return SYSSwitchToBrowserForViewer(&args) == 0;
}

void OSystem_WiiU::setFeatureState(Feature f, bool enable) {
	if (f == kFeatureVirtualKeyboard) {
		if (_eventSource)
			static_cast<WiiUEventSource *>(_eventSource)->setKeyboardVisible(enable);
		return;
	}
	OSystem_SDL::setFeatureState(f, enable);
}

bool OSystem_WiiU::getFeatureState(Feature f) {
	if (f == kFeatureVirtualKeyboard)
		return _eventSource && static_cast<WiiUEventSource *>(_eventSource)->isKeyboardActive();
	return OSystem_SDL::getFeatureState(f);
}

void OSystem_WiiU::setVirtualKeyboardText(const Common::U32String &text) {
	if (_eventSource)
		static_cast<WiiUEventSource *>(_eventSource)->setKeyboardText(text);
}

Common::Path OSystem_WiiU::getDefaultConfigFileName() {
	return Common::Path(kDataRoot).join("scummvm.ini");
}

Common::Path OSystem_WiiU::getDefaultLogFileName() {
#ifdef WIIU_COMPAT_DIAGNOSTICS
	return Common::Path(kDataRoot).join("scummvm-compat-diagnostic.log");
#else
	return Common::Path(kDataRoot).join("scummvm.log");
#endif
}

#ifdef WIIU_COMPAT_DIAGNOSTICS
Common::WriteStream *OSystem_WiiU::createLogFile() {
	_logFilePath.clear();
	const Common::Path path = getDefaultLogFileName();
	StdioStream *stream = openWiiUDiagnosticLog(path.toString(Common::Path::kNativeSeparator));
	if (stream)
		_logFilePath = path;
	return stream;
}
#endif
