#!/usr/bin/env python3
"""Exercise actual USB owner with mocks; no USB hardware/driver claims."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[6]
with tempfile.TemporaryDirectory(prefix='scummvm-usb-') as temp:
    p = Path(temp)
    for folder in ('mocha', 'sys', 'coreinit'):
        (p/folder).mkdir()
    (p/'coreinit/ios.h').write_text('''#pragma once
#include <stdint.h>
typedef int IOSHandle;
#define IOS_OPEN_READWRITE 3
int IOS_Open(const char *, int);
int IOS_Close(int);
''')
    (p/'mocha/fsa.h').write_text('''#include <stdint.h>
int FSAEx_RawOpenEx(int, const char *, int32_t *);
int FSAEx_RawCloseEx(int, int);
int FSAEx_RawReadEx(int, void *, uint32_t, uint32_t, uint64_t, int);
int FSAEx_RawWriteEx(int, const void *, uint32_t, uint32_t, uint64_t, int);
''')
    (p/'fat.h').write_text('''#pragma once
#include <stdint.h>
typedef uint32_t sec_t;
enum { DEVICE_TYPE_WII_U_USB = 1, FEATURE_MEDIUM_CANREAD = 1,
       FEATURE_MEDIUM_CANWRITE = 2, FEATURE_WII_U_USB = 4 };
struct DISC_INTERFACE {
 unsigned type, features;
 bool (*startup)();
 bool (*isInserted)();
 bool (*readSectors)(sec_t, uint32_t, void *);
 bool (*writeSectors)(sec_t, uint32_t, const void *);
 bool (*clearStatus)();
 bool (*shutdown)();
};
bool fatMount(const char *, const DISC_INTERFACE *, unsigned, unsigned, unsigned);
void fatUnmount(const char *);
''')
    (p/'mocha/mocha.h').write_text('''#pragma once
#define MOCHA_RESULT_SUCCESS 0
int Mocha_InitLibrary();
int Mocha_DeInitLibrary();
int Mocha_UnlockFSClientEx(int);
''')
    (p/'sys/iosupport.h').write_text('int FindDevice(const char *);\n')
    (p/'test.cpp').write_text(r'''
#include <cassert>
#include <cstring>
#include <cstdlib>
#include "fat.h"
#include "backends/platform/sdl/wiiu/wiiu-usb.h"

enum Disk { Missing, NonFat, ReadError, Fat };
static Disk disks[2] = {Fat, Missing};
static int opens, selected, clients, writes, initializations;
static bool occupied, unavailable, unlockFailure;
static const DISC_INTERFACE *mounted;

int FindDevice(const char *s) { assert(!strcmp(s,"usb:")); return occupied ? 4 : -1; }
int Mocha_InitLibrary() {
 assert(!initializations);
 if (unavailable) return -1;
 ++initializations;
 return 0;
}
int Mocha_DeInitLibrary() {
 assert(!clients && !selected && !mounted && initializations == 1);
 --initializations;
 return 0;
}
int IOS_Open(const char *path, int mode) {
 assert(!strcmp(path, "/dev/fsa") && mode == 3 && !clients && initializations == 1);
 ++clients;
 return 9;
}
int IOS_Close(int client) {
 assert(client == 9 && clients == 1 && !selected);
 --clients;
 return 0;
}
int Mocha_UnlockFSClientEx(int client) { assert(client == 9); return unlockFailure ? -1 : 0; }
int FSAEx_RawOpenEx(int client, const char *path, int32_t *handle) {
 assert(client == 9 && clients == 1 && !selected && opens < 2);
 assert(!strcmp(path, opens ? "/dev/usb02" : "/dev/usb01"));
 if (disks[opens++] == Missing) return -1;
 *handle = selected = opens;
 return 0;
}
int FSAEx_RawCloseEx(int client, int handle) {
 assert(client == 9 && selected == handle && !mounted);
 selected = 0;
 return 0;
}
int FSAEx_RawReadEx(int client, void *buf, uint32_t size, uint32_t count, uint64_t pos, int handle) {
 assert(client == 9 && handle == selected && size == 512 && count == 1 && pos == 0);
 *(unsigned char *)buf = disks[selected - 1] == Fat;
 return disks[selected - 1] == ReadError ? -1 : 0;
}
int FSAEx_RawWriteEx(int client, const void *, uint32_t size, uint32_t count, uint64_t pos, int handle) {
 assert(client == 9 && handle == selected && mounted && disks[selected - 1] == Fat);
 assert(size == 512 && count == 1 && pos == 12);
 ++writes;
 return 0;
}
bool fatMount(const char *s, const DISC_INTERFACE *d, unsigned start, unsigned pages, unsigned sectors) {
 assert(!strcmp(s,"usb") && !mounted && d->startup() && d->isInserted());
 assert(start == 0 && pages * sectors * 512 == 131072);
 unsigned char sector[512] = {};
 assert(!d->writeSectors(12, 1, sector));
 if (!d->readSectors(0, 1, sector) || !sector[0]) return false;
 mounted = d;
 return true;
}
void fatUnmount(const char *s) {
 assert(!strcmp(s,"usb:") && mounted);
 unsigned char sector[512] = {};
 assert(mounted->writeSectors(12, 1, sector));
 mounted = nullptr;
}
static void checkClosed() {
 assert(!clients && !selected && !mounted && !initializations);
}
static void check(Disk first, Disk second, int expected, int attempts) {
 disks[0] = first;
 disks[1] = second;
 opens = writes = 0;
 {
  WiiUUSBStorage usb;
  assert(!usb.root());
  usb.mount();
  usb.mount();
  assert(opens == attempts && selected == expected);
  if (expected) {
   assert(!strcmp(usb.root(), "usb:/"));
   assert(strstr(usb.status(), expected == 1 ? "/dev/usb01" : "/dev/usb02"));
  } else {
   assert(!usb.root());
   checkClosed();
  }
 }
 checkClosed();
 assert(writes == (expected ? 1 : 0));
}
int main(int argc, char **) {
 if (argc > 1) {
  std::atexit([] { checkClosed(); assert(writes == 1); });
  WiiUUSBStorage &usb = WiiUUSBStorage::instance();
  usb.mount();
  if (argc > 2) {
   assert(usb.root());
   usb.unmount();
   assert(!usb.root());
   checkClosed();
   usb.unmount();
   assert(writes == 1);
  }
  std::exit(0);
 }
 occupied = true;
 check(Fat, Fat, 0, 0);
 occupied = false;
 unavailable = true;
 check(Fat, Fat, 0, 0);
 unavailable = false;
 unlockFailure = true;
 check(Fat, Fat, 0, 0);
 unlockFailure = false;
 check(Fat, NonFat, 1, 1);
 check(NonFat, Fat, 2, 2);
 check(ReadError, Fat, 2, 2);
 check(Missing, Fat, 2, 2);
 check(Fat, Fat, 1, 1);
 check(NonFat, NonFat, 0, 2);
 check(Missing, Missing, 0, 2);
}
''')
    out=p/'test'
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-no-pie',
                    '-I'+str(p),'-I'+str(root),str(p/'test.cpp'),
                    str(root/'backends/platform/sdl/wiiu/wiiu-usb.cpp'),'-o',str(out)], check=True)
    subprocess.run([str(out)],check=True)
    subprocess.run([str(out), "exit-path"],check=True)
    subprocess.run([str(out), "normal", "shutdown"],check=True)
main=(root/'backends/platform/sdl/wiiu/wiiu-main.cpp').read_text()
assert main.index('WiiUUSBStorage &usb = WiiUUSBStorage::instance();') < main.index('new OSystem_WiiU(usb)') < main.index('g_system->destroy();')
sdl=(root/'backends/platform/sdl/sdl.cpp').read_text()
teardown=sdl[sdl.index('OSystem_SDL::~OSystem_SDL()'):sdl.index('void OSystem_SDL::init()')]
shutdown = ['delete _savefileManager;', 'delete _window;', 'delete _eventSource;',
            'delete _mixerManager;', 'delete _timerManager;', 'WiiUUSBStorage::instance().unmount();',
            'delete _logger;', 'SDLNet_Quit();', 'wiiuCloseSocketsBeforeMenu();',
            '\n\tSDL_Quit();', 'WIIU_ExitTrace("SDL_Quit returned");']
positions = [teardown.index(step) for step in shutdown]
assert positions == sorted(positions)
assert 'SDL_QuitSubSystem(SDL_INIT_VIDEO);' not in teardown
backend=(root/'backends/platform/sdl/wiiu/wiiu.cpp').read_text()
assert 'if (_usb.root())\n\t\tfactory->addDrive(_usb.root());' in backend
assert 'new DefaultSaveFileManager(Common::Path(kDataRoot).join("saves"))' in backend
print('PASS: actual USB owner, unavailable API/device, name collision, both device orders, failed reads, probe write protection, repeat mount, exit() cleanup, flush/close order and SD/save defaults (host mocks)')
