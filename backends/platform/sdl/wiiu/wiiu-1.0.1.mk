# Retain the tested audio and movement settings. At -Os, obstacles.cpp
# causes McCoy to walk in place after a click in RC01 and CT01.
wiiu_speed_objects := audio/decoders/vorbis.o audio/mixer.o audio/rate.o \
	engines/scumm/sound.o engines/scumm/soundcd.o engines/scumm/file_engine.o \
	engines/scumm/gfx.o engines/scumm/scumm.o engines/scumm/actor.o \
	engines/bladerunner/actor.o engines/bladerunner/actor_walk.o \
	engines/bladerunner/obstacles.o engines/bladerunner/scene_objects.o \
	engines/bladerunner/set.o engines/bladerunner/slice_animations.o \
	math/sinetables.o math/cosinetables.o
# Keep Munt and its mixer callback at the 0.9.0 optimization level.
# The historical test makefile sets WIIU_101 only on individual targets.
ifneq ($(filter -DWIIU_101,$(CXXFLAGS)),)
ifdef USE_MT32EMU
ifeq ($(strip $(MODULE_OBJS-audio/softsynth/mt32)),)
$(error Expected the Munt module before the Wii U release rules)
endif
wiiu_speed_objects += audio/softsynth/mt32.o $(MODULE_OBJS-audio/softsynth/mt32)
endif
endif
wiiu_profile_objects := $(wiiu_speed_objects) engines/neverhood/resourceman.o audio/audiostream.o base/plugins.o backends/platform/sdl/wiiu/wiiu.o \
	backends/platform/sdl/wiiu/wiiu-main.o backends/platform/sdl/sdl.o
# The parity CRT normally closes sockets after ProcUI. Close
# sockets once in the foreground and retain the CRT fallback for other exits.
LDFLAGS += -Wl,--wrap=__fini_wut_socket
# Link the patched video driver ahead of libSDL2.a for the parity SDK.
exit_dir := $(srcdir)/backends/platform/sdl/wiiu
exit_video := backends/platform/sdl/wiiu/SDL_wiiuvideo-exit.o
scummvm.elf: $(exit_video)
$(exit_video): $(exit_dir)/sdl2-exit.patch $(exit_dir)/build-exit-video.py
	python3 $(exit_dir)/build-exit-video.py $@
$(wiiu_speed_objects): private CXXFLAGS += -O2
$(wiiu_profile_objects) base/version.o: $(exit_dir)/wiiu-1.0.1.mk
