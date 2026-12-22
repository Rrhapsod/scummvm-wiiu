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


#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "backends/platform/sdl/wiiu/wiiu-usb.h"

#include <coreinit/ios.h>
#include <fat.h>
#include <mocha/fsa.h>
#include <mocha/mocha.h>
#include <sys/iosupport.h>

namespace {

// libfat's callbacks have no context parameter. The app owns a single usb:.
// Open each logical device explicitly: Mocha's default USB interface stops
// at the first successful raw open, even when that disk has no FAT volume.
IOSHandle usbClient = -1;
int32_t usbDevice = -1;
bool writesEnabled = false;

bool deviceOpen() {
	return usbDevice >= 0;
}

bool readSectors(sec_t sector, uint32_t count, void *buffer) {
	return deviceOpen() && FSAEx_RawReadEx(usbClient, buffer, 512, count, sector, usbDevice) >= 0;
}

bool writeSectors(sec_t sector, uint32_t count, const void *buffer) {
	// libfat may try to update FSInfo during discovery or a failed mount.
	return writesEnabled && FSAEx_RawWriteEx(usbClient, buffer, 512, count, sector, usbDevice) >= 0;
}

bool closeDevice() {
	writesEnabled = false;
	if (deviceOpen()) {
		FSAEx_RawCloseEx(usbClient, usbDevice);
		usbDevice = -1;
	}
	if (usbClient >= 0) {
		IOS_Close(usbClient);
		usbClient = -1;
	}
	return true;
}

const DISC_INTERFACE usbDisc = {
	DEVICE_TYPE_WII_U_USB,
	FEATURE_MEDIUM_CANREAD | FEATURE_MEDIUM_CANWRITE | FEATURE_WII_U_USB,
	deviceOpen, deviceOpen, readSectors, writeSectors, deviceOpen, closeDevice
};

bool mountDevice(const char *path) {
	usbClient = IOS_Open("/dev/fsa", IOS_OPEN_READWRITE);
	if (usbClient < 0)
		return false;

	// First valid partition, bounded 128 KiB sector cache. Leave SD to WUT.
	if (Mocha_UnlockFSClientEx(usbClient) != MOCHA_RESULT_SUCCESS ||
	    FSAEx_RawOpenEx(usbClient, path, &usbDevice) < 0 ||
	    !fatMount("usb", &usbDisc, 0, 4, 64)) {
		closeDevice();
		return false;
	}
	writesEnabled = true;
	return true;
}

} // namespace

WiiUUSBStorage &WiiUUSBStorage::instance() {
	static WiiUUSBStorage storage;
	return storage;
}

WiiUUSBStorage::WiiUUSBStorage() : _attempted(false), _mounted(false),
	_status("not attempted") {
}

void WiiUUSBStorage::mount() {
	if (_attempted)
		return;
	_attempted = true;

	// fatMount accepts an existing name as success. Never claim or unmount
	// another owner's device, including a mount registered by a loader.
	if (FindDevice("usb:") >= 0) {
		_status = "usb: is already owned by another driver; skipped";
		return;
	}
	if (Mocha_InitLibrary() != MOCHA_RESULT_SUCCESS) {
		_status = "Mocha API unavailable; SD remains available";
		return;
	}
	if (mountDevice("/dev/usb01")) {
		_status = "FAT USB mounted at usb:/ from /dev/usb01";
	} else if (mountDevice("/dev/usb02")) {
		_status = "FAT USB mounted at usb:/ from /dev/usb02";
	} else {
		_status = "no readable FAT USB partition on usb01 or usb02; SD remains available";
		Mocha_DeInitLibrary();
		return;
	}
	_mounted = true;
}

void WiiUUSBStorage::unmount() {
	if (!_mounted)
		return;

	// Keep raw writes enabled until libfat has flushed its sector cache.
	fatUnmount("usb:");
	closeDevice();
	Mocha_DeInitLibrary();
	_mounted = false;
	_status = "unmounted";
}

WiiUUSBStorage::~WiiUUSBStorage() {
	// Fallback for an early exit before normal backend teardown.
	unmount();
}
