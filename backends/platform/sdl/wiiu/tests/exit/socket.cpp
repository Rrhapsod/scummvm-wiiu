/* Wii U socket finalization order. GPL-3.0-or-later. */
#include <cassert>
#include <cstring>

int calls;
static bool running, foreground, shutdown;
static bool ProcUIIsRunning() { return running; }
static bool ProcUIInForeground() { return foreground; }
static bool ProcUIInShutdown() { return shutdown; }
static void WIIU_ExitTrace(const char *) {}
extern "C" void __attribute__((weak)) __fini_wut_socket();
#include "socket.h"

int main(int argc, char **argv) {
	assert(argc == 2);
	running = strcmp(argv[1], "inactive") != 0;
	foreground = strcmp(argv[1], "background") != 0;
	shutdown = strcmp(argv[1], "shutdown") == 0;
	wiiuCloseSocketsBeforeMenu();
	assert(calls == (running && foreground && !shutdown ? 1 : 0));
	if (__fini_wut_socket)
		__fini_wut_socket();
	assert(calls == 1);
	return 0;
}
