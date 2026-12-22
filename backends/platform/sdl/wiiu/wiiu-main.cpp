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


#ifdef WIIU_101
#include <proc_ui/procui.h>
#include <stdlib.h>
#endif
#include "backends/platform/sdl/wiiu/wiiu.h"
#include "backends/platform/sdl/wiiu/wiiu-diagnostics.h"
#include "base/main.h"
#include "backends/platform/sdl/wiiu/wiiu-usb.h"

#ifdef WIIU_101
// This parity build links WUT's socket runtime in addition to SDL_net.
// Both the backend and CRT run on the main thread. Preserve the original
// finalizer on early exits and never invoke it twice.
extern "C" void __real___fini_wut_socket();
static bool socketsClosed;

extern "C" void __wrap___fini_wut_socket() {
	if (!socketsClosed) {
		__real___fini_wut_socket();
		socketsClosed = true;
	}
}

void wiiuCloseSocketsBeforeMenu() {
	if (ProcUIIsRunning() && ProcUIInForeground() && !ProcUIInShutdown()) {
		WIIU_ExitTrace("closing WUT sockets");
		__wrap___fini_wut_socket();
		WIIU_ExitTrace("WUT sockets closed");
	}
}

static void traceExitHandlers() {
	WIIU_ExitTrace("reached early-registered exit handler");
}
#endif

int main(int argc, char *argv[]) {
	// WUT's CRT initializes libc and the SD filesystem. SDL owns ProcUI/GX2.
#ifdef WIIU_101
	// Registered before the app's static owners, called after their cleanup.
	atexit(traceExitHandlers);
#endif
	WiiUUSBStorage &usb = WiiUUSBStorage::instance();
	usb.mount();
	g_system = new OSystem_WiiU(usb);
	g_system->init();
	const int result = scummvm_main(argc, argv);
	g_system->destroy();
#ifdef WIIU_101
	WIIU_ExitTrace("backend destroyed, returning from main");
#endif
	return result;
}
