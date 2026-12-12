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

// Vorlauf fuer grosse Dateien auf der Wii U (12.12.2026).
//
// Die SD-Karte der Wii U haengt beim Lesen immer wieder 150-450 ms, auch bei
// rein fortlaufendem Lesen (gemessen im Grim-Vorspann: etwa jeder zehnte
// 64-KB-Nachschub). Liest das Spiel einen Film oder eine Sprachzeile im
// Hauptfaden, steht in dieser Zeit das Bild. Dieser Strom liest deshalb,
// sobald jemand eine Datei fortlaufend liest, in einem eigenen Faden ein paar
// MB voraus. Der Hauptfaden bedient sich aus dem Ring und wartet nur noch,
// wenn der Vorlauf wirklich aufgebraucht ist.
//
// Kleine Zugriffe (Modelle, Texturen beim Laden) starten keinen Faden: erst
// ab kSchwelle fortlaufend gelesenen Bytes seit dem letzten Sprung.

#if defined(__WIIU__)

#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include "backends/fs/posix/wiiu-vorlauf.h"
#include "common/textconsole.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

enum {
	kRing    = 4 * 1024 * 1024,   // so viel liegt hoechstens im Voraus
	kBlock   = 256 * 1024,         // so viel holt der Faden auf einmal
	kSchwelle = 128 * 1024         // ab so viel fortlaufendem Lesen geht es los
};

class VorlaufStrom : public Common::SeekableReadStream {
public:
	VorlaufStrom(Common::SeekableReadStream *direkt, const Common::String &pfad)
		: _direkt(direkt), _pfad(pfad), _groesse(direkt->size()), _pos(0), _fortlaufend(0),
		  _eos(false), _faden(nullptr), _mutex(nullptr), _cond(nullptr), _ring(nullptr),
		  _anfang(0), _ende(0), _generation(0), _halt(false), _fehler(false) {}

	~VorlaufStrom() override {
		if (_faden) {
			SDL_LockMutex(_mutex);
			_halt = true;
			SDL_CondBroadcast(_cond);
			SDL_UnlockMutex(_mutex);
			SDL_WaitThread(_faden, nullptr);
			SDL_DestroyCond(_cond);
			SDL_DestroyMutex(_mutex);
			free(_ring);
		}
		delete _direkt;
	}

	bool err() const override { return _fehler || _direkt->err(); }
	void clearErr() override { _fehler = false; _eos = false; _direkt->clearErr(); }
	bool eos() const override { return _eos; }
	int64 pos() const override { return _pos; }
	int64 size() const override { return _groesse; }

	bool seek(int64 offs, int whence = SEEK_SET) override {
		int64 neu = offs;
		if (whence == SEEK_CUR)
			neu = _pos + offs;
		else if (whence == SEEK_END)
			neu = _groesse + offs;
		if (neu < 0 || neu > _groesse)
			return false;
		if (neu != _pos)
			_fortlaufend = 0;
		_pos = neu;
		_eos = false;
		if (!_faden)
			return _direkt->seek(_pos, SEEK_SET);
		return true;
	}

	uint32 read(void *ziel, uint32 len) override {
		if (_pos >= _groesse) {
			_eos = true;
			return 0;
		}
		if ((int64)len > _groesse - _pos)
			len = (uint32)(_groesse - _pos);

		if (!_faden) {
			// Noch ohne Vorlauf: direkt lesen, und mitzaehlen, ob fortlaufend gelesen wird
			if (_direkt->pos() != _pos)
				_direkt->seek(_pos, SEEK_SET);
			uint32 n = _direkt->read(ziel, len);
			_pos += n;
			_fortlaufend += n;
			if (n < len)
				_eos = _direkt->eos();
			if (_fortlaufend >= kSchwelle && _groesse - _pos > kBlock)
				starten();
			return n;
		}

		byte *z = (byte *)ziel;
		uint32 gelesen = 0;
		SDL_LockMutex(_mutex);
		while (gelesen < len) {
			if (_pos < _anfang || _pos > _ende) {
				// Sprung aus dem Fenster: neu aufsetzen, laufende Lesung verwerfen
				_anfang = _ende = _pos;
				_generation++;
				SDL_CondBroadcast(_cond);
			}
			int64 da = _ende - _pos;
			if (da <= 0) {
				if (_fehler || _ende >= _groesse)
					break;
				SDL_CondWait(_cond, _mutex);
				continue;
			}
			uint32 stueck = (uint32)MIN<int64>(da, len - gelesen);
			uint32 i = (uint32)(_pos % kRing);
			uint32 bisRand = kRing - i;
			uint32 a = MIN(stueck, bisRand);
			memcpy(z + gelesen, _ring + i, a);
			if (stueck > a)
				memcpy(z + gelesen + a, _ring, stueck - a);
			gelesen += stueck;
			_pos += stueck;
			// Gelesenes freigeben, damit der Faden nachlegen kann
			_anfang = _pos;
			SDL_CondBroadcast(_cond);
		}
		SDL_UnlockMutex(_mutex);
		if (gelesen < len)
			_eos = true;
		return gelesen;
	}

private:
	void starten() {
		_ring = (byte *)malloc(kRing);
		if (!_ring)
			return;
		_mutex = SDL_CreateMutex();
		_cond = SDL_CreateCond();
		_anfang = _ende = _pos;
		_faden = SDL_CreateThread(fadenEinstieg, "Vorlauf", this);
		if (!_faden) {
			SDL_DestroyCond(_cond);
			SDL_DestroyMutex(_mutex);
			free(_ring);
			_ring = nullptr;
			_mutex = nullptr;
			_cond = nullptr;
		}
	}

	static int fadenEinstieg(void *p) {
		((VorlaufStrom *)p)->faden();
		return 0;
	}

	void faden() {
		// Eigene Datei fuer den Faden: der Hauptfaden fasst _direkt nicht mehr an
		FILE *f = fopen(_pfad.c_str(), "rb");
		if (!f) {
			SDL_LockMutex(_mutex);
			_fehler = true;
			SDL_CondBroadcast(_cond);
			SDL_UnlockMutex(_mutex);
			return;
		}
		setvbuf(f, nullptr, _IONBF, 0);
		byte *puffer = (byte *)malloc(kBlock);
		SDL_LockMutex(_mutex);
		while (!_halt && puffer) {
			int64 frei = kRing - (_ende - _anfang);
			if (_ende >= _groesse || frei < kBlock) {
				SDL_CondWait(_cond, _mutex);
				continue;
			}
			int64 von = _ende;
			uint32 gen = _generation;
			uint32 menge = (uint32)MIN<int64>(kBlock, _groesse - von);
			SDL_UnlockMutex(_mutex);

			uint32 n = 0;
			if (fseeko(f, von, SEEK_SET) == 0)
				n = fread(puffer, 1, menge, f);

			SDL_LockMutex(_mutex);
			if (gen != _generation || von != _ende)
				continue;   // waehrenddessen gesprungen: verwerfen
			if (n == 0) {
				_fehler = true;
				SDL_CondBroadcast(_cond);
				break;
			}
			uint32 i = (uint32)(von % kRing);
			uint32 a = MIN<uint32>(n, kRing - i);
			memcpy(_ring + i, puffer, a);
			if (n > a)
				memcpy(_ring, puffer + a, n - a);
			_ende += n;
			SDL_CondBroadcast(_cond);
		}
		SDL_UnlockMutex(_mutex);
		free(puffer);
		fclose(f);
	}

	Common::SeekableReadStream *_direkt;
	Common::String _pfad;
	int64 _groesse, _pos, _fortlaufend;
	bool _eos;

	SDL_Thread *_faden;
	SDL_mutex *_mutex;
	SDL_cond *_cond;
	byte *_ring;
	int64 _anfang, _ende;   // im Ring liegt [_anfang, _ende)
	uint32 _generation;
	bool _halt, _fehler;
};

} // namespace

Common::SeekableReadStream *wiiuMitVorlauf(Common::SeekableReadStream *direkt, const Common::String &pfad) {
	if (!direkt)
		return nullptr;
	// Nur grosse Dateien: LAB-Archive, Filme, Musik. Alles andere bleibt direkt.
	if (direkt->size() < 8 * 1024 * 1024)
		return direkt;
	return new VorlaufStrom(direkt, pfad);
}

#endif
