/* ScummVM Wii U Talkie audio support. GPL-3.0-or-later. */
#ifndef PLATFORM_SDL_WIIU_TALKIE_H
#define PLATFORM_SDL_WIIU_TALKIE_H

#include "common/str.h"
#include "common/util.h"

namespace Common {
class SeekableReadStream;
}

namespace Audio {
class SeekableAudioStream;
// Takes ownership of the compressed clip, including on decoder failure.
SeekableAudioStream *makeTalkieVorbisStream(Common::SeekableReadStream *clip);
}

namespace WiiUTalkie {

// Basenames used by DefaultAudioCDManager, including zero-padded tracks.
inline bool isTrack(const Common::String &name) {
	if (name.size() <= 5 || !name.hasPrefix("track"))
		return false;
	uint i = name[5] == '_' ? 6 : 5;
	if (i == name.size())
		return false;
	for (; i < name.size(); ++i) {
		if (!Common::isDigit(name[i]))
			return false;
	}
	return true;
}

} // namespace WiiUTalkie

#endif
