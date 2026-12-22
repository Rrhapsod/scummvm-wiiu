// Linux host regression test for the Wii U Talkie decoder. GPL-3.0-or-later.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <vorbis/vorbisfile.h>
#include "common/memstream.h"
#include "audio/decoders/vorbis.h"
#include "audio/audiostream.h"
#include "backends/platform/sdl/wiiu/wiiu-talkie.h"

class OSystem;
OSystem *g_system = nullptr;
void warning(const char *msg, ...) { fprintf(stderr, "%s\n", msg); }
void error(const char *, ...) { std::abort(); }

static int calls;
extern "C" long __real_ov_read(OggVorbis_File *, char *, int, int, int, int, int *);
extern "C" long __wrap_ov_read(OggVorbis_File *f, char *s, int n, int be, int word, int sign, int *bs) {
	++calls;
	return __real_ov_read(f, s, n, be, word, sign, bs);
}

static void compareDecoders(const char *file) {
	std::ifstream input(file, std::ios::binary);
	std::vector<byte> data((std::istreambuf_iterator<char>(input)), {});
	assert(data.size() > 100);
	auto original = Audio::makeVorbisStream(new Common::MemoryReadStream(data.data(), data.size()), DisposeAfterUse::YES);
	auto talkie = Audio::makeTalkieVorbisStream(new Common::MemoryReadStream(data.data(), data.size()));
	assert(original && talkie && original->isStereo() == talkie->isStereo());
	assert(original->getRate() == talkie->getRate() && original->getLength() == talkie->getLength());

	int16 a[4096], b[4096];
	long total = 0;
	int peakOriginal = 0, peakTalkie = 0;
	while (!original->endOfData()) {
		calls = 0;
		int n = original->readBuffer(a, 256);
		peakOriginal = std::max(peakOriginal, calls);
		calls = 0;
		int m = talkie->readBuffer(b, 256);
		peakTalkie = std::max(peakTalkie, calls);
		assert(n > 0 && n == m && !memcmp(a, b, sizeof(int16) * n));
		assert(original->endOfData() == talkie->endOfData());
		total += n;
	}

	// Track 17 can start 141 seconds into the file. Also test rewind.
	for (uint ms : {0u, 100u, 141000u, 0u}) {
		if (ms >= original->getLength().msecs())
			continue;
		assert(original->seek(ms) && talkie->seek(ms));
		int n = original->readBuffer(a, 4096);
		int m = talkie->readBuffer(b, 4096);
		assert(n > 0 && n == m && !memcmp(a, b, sizeof(int16) * n));
	}
	printf("PASS: %ld PCM samples, rate=%d, channels=%d, identical samples/EOF/seek, peak ov_read calls per 256 samples %d -> %d\n",
	       total, original->getRate(), original->isStereo() ? 2 : 1, peakOriginal, peakTalkie);
	delete original;
	delete talkie;
}

int main(int argc, char **argv) {
	assert(argc >= 2);
	for (int i = 1; i < argc; ++i)
		compareDecoders(argv[i]);
}
