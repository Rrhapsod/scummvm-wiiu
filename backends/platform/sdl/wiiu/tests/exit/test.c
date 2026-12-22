/* Wii U SDL2 exit regression test. GPL-3.0-or-later. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

typedef uint32_t Uint32;
typedef bool SDL_bool;
#define TRUE true
#define SDL_TRUE true
#define SDL_FALSE false
typedef struct {
	bool handleProcUI, exitingProcUI, enteringBackground;
} WIIU_VideoData;
enum {
	PROCUI_STATUS_IN_FOREGROUND = 'F', PROCUI_STATUS_IN_BACKGROUND = 'B',
	PROCUI_STATUS_RELEASE_FOREGROUND = 'R', PROCUI_STATUS_EXITING = 'X'
};
static int launches, releases, timeouts, polls;
static const char *events;
static bool running = true;
static Uint32 ticks;
static bool ProcUIIsRunning(void) { return running; }
static void ProcUIDrawDoneRelease(void) { ++releases; }
static void SYSLaunchMenu(void) { ++launches; }
static Uint32 SDL_GetTicks(void) { return ticks; }
static void SDL_Delay(Uint32 delay) { ticks += delay; }
static int ProcUIProcessMessages(bool block) {
	assert(block && ++polls < 2000);
	return *events ? *events++ : 'F';
}
static void WIIU_ExitTrace(const char *message) {
	if (strstr(message, "timeout"))
		++timeouts;
}
#include "request.h"

int main(void) {
	WIIU_VideoData video = { true, false, false };
	events = "FFRBX";
	WIIU_RequestMenu(&video);
	assert(video.exitingProcUI && launches == 1 && releases == 1 && !timeouts);
	WIIU_RequestMenu(&video);
	assert(polls == 5);

	video.exitingProcUI = false;
	video.enteringBackground = true;
	events = "BX";
	WIIU_RequestMenu(&video);
	assert(video.exitingProcUI && !video.enteringBackground && releases == 2 && launches == 1);

	video.exitingProcUI = false;
	video.handleProcUI = false;
	WIIU_RequestMenu(&video);
	video.handleProcUI = true;
	running = false;
	WIIU_RequestMenu(&video);
	assert(polls == 7 && launches == 1);

	running = true;
	ticks = UINT32_MAX - 100;
	WIIU_RequestMenu(&video);
	assert(!video.exitingProcUI && timeouts == 1 && launches == 2 && ticks == 4899);
	return 0;
}
