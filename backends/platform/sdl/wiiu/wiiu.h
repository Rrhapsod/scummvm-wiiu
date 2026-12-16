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


#ifndef PLATFORM_SDL_WIIU_H
#define PLATFORM_SDL_WIIU_H

#include "backends/platform/sdl/sdl.h"

class WiiUUSBStorage;

class OSystem_WiiU : public OSystem_SDL {
public:
	explicit OSystem_WiiU(const WiiUUSBStorage &usb) : _usb(usb) {}
	~OSystem_WiiU() override;
	void init() override;
	void initBackend() override;
	void engineDone() override;
	void quit() override;
	bool hasFeature(Feature f) override;
	bool openUrl(const Common::String &url) override;
	void setFeatureState(Feature f, bool enable) override;
	bool getFeatureState(Feature f) override;
	void setVirtualKeyboardText(const Common::U32String &text) override;

protected:
	const WiiUUSBStorage &_usb;
#ifdef WIIU_COMPAT_DIAGNOSTICS
	Common::WriteStream *createLogFile() override;
#endif
	Common::Path getDefaultConfigFileName() override;
	Common::Path getDefaultLogFileName() override;
};

#endif
