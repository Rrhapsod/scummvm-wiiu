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

#if defined(__WIIU__)

#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include "backends/fs/posix/wiiu-read-ahead.h"
#include "common/textconsole.h"
#include "common/util.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Reads from the SD card of the Wii U stall for 150-450 ms every now and then,
// even when a file is read sequentially. If the main thread reads a movie or a
// voice line, the picture freezes for that time.

namespace {

enum {
	kMinFileSize = 8 * 1024 * 1024,
	kRingSize = 4 * 1024 * 1024,
	kBlockSize = 256 * 1024,
	kThreshold = 128 * 1024, // sequential bytes before the thread starts
	kMaxThreads = 4
};

bool s_enabled = false;
SDL_atomic_t s_numThreads; // streams may be read by the audio thread

class ReadAheadStream : public Common::SeekableReadStream {
public:
	ReadAheadStream(Common::SeekableReadStream *direct, const Common::String &path)
		: _direct(direct), _path(path), _size(direct->size()), _pos(0), _sequential(0),
		  _eos(false), _useThread(true), _thread(nullptr), _mutex(nullptr), _cond(nullptr),
		  _ring(nullptr), _start(0), _end(0), _generation(0), _stop(false), _finished(false) {}

	~ReadAheadStream() override {
		stopThread();
		delete _direct;
	}

	bool err() const override { return _direct->err(); }
	void clearErr() override {
		_eos = false;
		_direct->clearErr();
	}
	bool eos() const override { return _eos; }
	int64 pos() const override { return _pos; }
	int64 size() const override { return _size; }

	bool seek(int64 offs, int whence = SEEK_SET) override {
		if (whence == SEEK_CUR)
			offs += _pos;
		else if (whence == SEEK_END)
			offs += _size;
		if (offs < 0 || offs > _size)
			return false;
		if (offs != _pos)
			_sequential = 0;
		_pos = offs;
		_eos = false;
		return true;
	}

	uint32 read(void *dataPtr, uint32 dataSize) override {
		byte *dest = (byte *)dataPtr;
		uint32 done = 0;
		if ((int64)dataSize > _size - _pos) {
			dataSize = (uint32)(_size - _pos);
			_eos = true;
		}

		if (_thread) {
			done = readFromRing(dest, dataSize);
			if (done == dataSize)
				return done;
			// The thread has given up. Read the rest directly, which also
			// reports a real error to the caller.
			stopThread();
			_useThread = false;
		}

		if (done < dataSize) {
			if (_direct->pos() != _pos && !_direct->seek(_pos, SEEK_SET))
				return done;
			uint32 n = _direct->read(dest + done, dataSize - done);
			done += n;
			_pos += n;
			_sequential += n;
			if (done < dataSize)
				_eos = _direct->eos();
			else if (_useThread && _sequential >= kThreshold && _size - _pos > kBlockSize)
				startThread();
		}
		return done;
	}

private:
	/** Returns less than requested only if the thread has finished */
	uint32 readFromRing(byte *dest, uint32 len) {
		uint32 done = 0;
		SDL_LockMutex(_mutex);
		while (done < len) {
			if (_pos < _start || _pos > _end) {
				// Seek out of the window: start over and drop a pending read
				_start = _end = _pos;
				_generation++;
				SDL_CondBroadcast(_cond);
			}
			if (_end == _pos) {
				if (_finished)
					break;
				_start = _pos;
				SDL_CondBroadcast(_cond);
				SDL_CondWait(_cond, _mutex);
				continue;
			}
			const uint32 n = (uint32)MIN<int64>(_end - _pos, len - done);
			const uint32 offset = (uint32)(_pos % kRingSize);
			const uint32 first = MIN<uint32>(n, kRingSize - offset);
			memcpy(dest + done, _ring + offset, first);
			memcpy(dest + done + first, _ring, n - first);
			done += n;
			_pos += n;
			_start = _pos;
			SDL_CondBroadcast(_cond);
		}
		SDL_UnlockMutex(_mutex);
		return done;
	}

	void startThread() {
		if (SDL_AtomicAdd(&s_numThreads, 1) >= kMaxThreads) {
			SDL_AtomicAdd(&s_numThreads, -1);
			return;
		}
		_ring = (byte *)malloc(kRingSize);
		_mutex = SDL_CreateMutex();
		_cond = SDL_CreateCond();
		_start = _end = _pos;
		_stop = _finished = false;
		if (_ring && _mutex && _cond)
			_thread = SDL_CreateThread(threadEntry, "ReadAhead", this);
		if (!_thread) {
			SDL_AtomicAdd(&s_numThreads, -1);
			_useThread = false;
			freeBuffers();
		}
	}

	void stopThread() {
		if (!_thread)
			return;
		SDL_LockMutex(_mutex);
		_stop = true;
		SDL_CondBroadcast(_cond);
		SDL_UnlockMutex(_mutex);
		SDL_WaitThread(_thread, nullptr);
		_thread = nullptr;
		SDL_AtomicAdd(&s_numThreads, -1);
		freeBuffers();
	}

	void freeBuffers() {
		if (_cond)
			SDL_DestroyCond(_cond);
		if (_mutex)
			SDL_DestroyMutex(_mutex);
		free(_ring);
		_cond = nullptr;
		_mutex = nullptr;
		_ring = nullptr;
	}

	static int threadEntry(void *data) {
		((ReadAheadStream *)data)->run();
		return 0;
	}

	void run() {
		// A separate file handle, the main thread keeps using _direct
		FILE *file = fopen(_path.c_str(), "rb");
		byte *buffer = (byte *)malloc(kBlockSize);
		if (file)
			setvbuf(file, nullptr, _IONBF, 0);

		SDL_LockMutex(_mutex);
		while (file && buffer && !_stop) {
			if (_end >= _size || kRingSize - (_end - _start) < kBlockSize) {
				SDL_CondWait(_cond, _mutex);
				continue;
			}
			const int64 from = _end;
			const uint32 generation = _generation;
			const uint32 len = (uint32)MIN<int64>(kBlockSize, _size - from);
			SDL_UnlockMutex(_mutex);

			uint32 n = 0;
			if (fseeko(file, from, SEEK_SET) == 0)
				n = fread(buffer, 1, len, file);

			SDL_LockMutex(_mutex);
			if (generation != _generation)
				continue; // the reader has moved elsewhere
			if (n == 0)
				break;
			const uint32 offset = (uint32)(from % kRingSize);
			const uint32 first = MIN<uint32>(n, kRingSize - offset);
			memcpy(_ring + offset, buffer, first);
			memcpy(_ring, buffer + first, n - first);
			_end += n;
			SDL_CondBroadcast(_cond);
		}
		// Every way out ends here, so that the reader never waits for a thread
		// that is gone
		_finished = true;
		SDL_CondBroadcast(_cond);
		SDL_UnlockMutex(_mutex);
		free(buffer);
		if (file)
			fclose(file);
	}

	Common::SeekableReadStream *_direct;
	Common::String _path;
	int64 _size, _pos, _sequential;
	bool _eos, _useThread;

	SDL_Thread *_thread;
	SDL_mutex *_mutex;
	SDL_cond *_cond;

	// Shared with the thread, protected by _mutex
	byte *_ring;
	int64 _start, _end; // the ring holds [_start, _end)
	uint32 _generation;
	bool _stop, _finished;
};

} // namespace

void wiiuSetReadAhead(bool enabled) {
	s_enabled = enabled;
}

bool wiiuReadAheadEnabled() {
	return s_enabled;
}

Common::SeekableReadStream *wiiuWrapReadAhead(Common::SeekableReadStream *direct, const Common::String &path) {
	if (!direct || direct->size() < kMinFileSize)
		return direct;
	return new ReadAheadStream(direct, path);
}

#endif
