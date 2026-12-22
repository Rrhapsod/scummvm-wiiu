# Apply after the 1.0.0 parity Makefile to reproduce the December 20 test.
include $(srcdir)/backends/platform/sdl/wiiu/wiiu-1.0.1.mk
$(wiiu_profile_objects): private CXXFLAGS += -DWIIU_101 -DWIIU_101_TEST
.PHONY: force-wiiu-test
$(wiiu_profile_objects) base/version.o $(exit_video): force-wiiu-test
