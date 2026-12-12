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
#include "backends/platform/sdl/wiiu/wiiu.h"
#include "base/main.h"
#include "backends/platform/sdl/wiiu/wiiu-usb.h"

#include <stdio.h>
#include <string.h>

// Fernstart fuer Messungen (11.12.2026): liegt sd:/scummvm/gx2-start.txt da,
// stehen darin Startargumente (z. B. "monkey4-win-de" oder
// "--save-slot=1 monkey4-win-de"). Die Datei wird beim Lesen geloescht,
// gilt also genau einmal - der naechste Start von Hand geht ins Menue.
static int wiiuStartArgumente(int argc, char *argv[], char **neu, int max) {
	static char puffer[512];
	FILE *f = fopen("/vol/external01/scummvm/gx2-start.txt", "rb");
	int n = 0;
	if (!f)
		return 0;
	size_t lang = fread(puffer, 1, sizeof(puffer) - 1, f);
	fclose(f);
	remove("/vol/external01/scummvm/gx2-start.txt");
	puffer[lang] = 0;
	neu[n++] = argc > 0 ? argv[0] : (char *)"scummvm";
	for (char *t = strtok(puffer, " \t\r\n"); t && n < max - 1; t = strtok(nullptr, " \t\r\n"))
		neu[n++] = t;
	neu[n] = nullptr;
	return n;
}

int main(int argc, char *argv[]) {
	// WUT's CRT initializes libc and the SD filesystem. SDL owns ProcUI/GX2.
	// Static lifetime also covers SDL quit/fatalError paths using exit().
	static WiiUUSBStorage usb;
	usb.mount();
	g_system = new OSystem_WiiU(usb);
	g_system->init();
	char *startArgv[16];
	const int startArgc = wiiuStartArgumente(argc, argv, startArgv, 16);
	const int result = startArgc > 1 ? scummvm_main(startArgc, startArgv) : scummvm_main(argc, argv);
	g_system->destroy();
	return result;
}
