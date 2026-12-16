# Sourced from parity-sdk/rebuild.sh and its component scripts.
: "${PARITY_WORK:?Prepare a new parity source tree first}"
: "${DEVKITPRO:?Select the destination Wii U SDK}"
cd "$PARITY_WORK"
export prefix="$(pwd)/extra"
export CC=powerpc-eabi-gcc CXX=powerpc-eabi-g++ AR=powerpc-eabi-ar RANLIB=powerpc-eabi-ranlib
export CFLAGS="-Os -mcpu=750 -meabi -mhard-float -I$WUT_ROOT/include -ffunction-sections -fdata-sections"
export CXXFLAGS="$CFLAGS -std=gnu++11"
export LDFLAGS="-mcpu=750 -specs=$WUT_ROOT/share/wut.specs -L$WUT_ROOT/lib"
