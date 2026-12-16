// SPDX-License-Identifier: GPL-3.0-or-later
#include "backends/platform/sdl/wiiu/wiiu-tts.h"
#include <espeak-ng/espeak_ng.h>
#include "backends/platform/sdl/sdl-sys.h"

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"
#include "audio/mixer.h"
#include "common/mutex.h"
#include "common/queue.h"
#include "common/text-to-speech.h"
#include "common/textconsole.h"

namespace {

struct Utterance {
	Common::String text, voice;
	int rate, pitch, volume;
};

class WiiUSpeech final : public Common::TextToSpeechManager {
public:
	explicit WiiUSpeech(Audio::Mixer *mixer) : _mixer(mixer) {}
	~WiiUSpeech() override;
	bool say(const Common::U32String &text, Action action) override;
	bool stop() override;
	bool pause() override;
	bool resume() override;
	bool isSpeaking() override { Common::StackLock lock(_mutex); return !_paused && (!_current.empty() || !_queue.empty()); }
	bool isPaused() override { Common::StackLock lock(_mutex); return _paused; }
	bool isReady() override { Common::StackLock lock(_mutex); return _current.empty() && _queue.empty(); }
	void setLanguage(Common::String language) override;
	void setVoice(unsigned index) override {
		if (index < _ttsState->_availableVoices.size())
			_ttsState->_activeVoice = index;
	}
	void freeVoiceData(void *data) override { delete static_cast<Common::String *>(data); }
protected:
	void updateVoices() override;
private:
	struct Voice { Common::String language, id, name; Common::TTSVoice::Gender gender; };
	bool initialize();
	static int run(void *context);
	static int collect(short *samples, int count, espeak_EVENT *events);
	void speak(const Utterance &utterance);
	void cancelLocked();
	Audio::Mixer *_mixer;
	Audio::SoundHandle _handle;
	Audio::QueuingAudioStream *_stream = nullptr;
	Common::Mutex _mutex;
	Common::Queue<Utterance> _queue;
	Common::Array<Voice> _voices;
	Common::String _current;
	SDL_Thread *_worker = nullptr;
	SDL_sem *_wake = nullptr;
	bool _initialized = false, _shutdown = false, _cancel = false, _paused = false;
};

bool WiiUSpeech::initialize() {
	if (_worker)
		return true;
	espeak_ng_InitializePath("/vol/external01/scummvm/data");
	espeak_ng_ERROR_CONTEXT context = nullptr;
	if (espeak_ng_Initialize(&context) != ENS_OK) {
		espeak_ng_ClearErrorContext(&context);
		warning("Wii U speech could not load espeak-ng-data");
		return false;
	}
	_initialized = true;
	if (espeak_ng_InitializeOutput(ENOUTPUT_MODE_SYNCHRONOUS, 60, nullptr) != ENS_OK)
		return false;
	espeak_SetSynthCallback(collect);
	const espeak_VOICE **voices = espeak_ListVoices(nullptr);
	for (; voices && *voices; ++voices) {
		const espeak_VOICE &v = **voices;
		if (!v.languages || !*v.languages || !v.identifier)
			continue;
		Voice voice;
		voice.language = v.languages + 1; // The first byte is the language priority.
		voice.id = v.identifier;
		voice.name = v.name;
		voice.gender = v.gender == 2 ? Common::TTSVoice::FEMALE : Common::TTSVoice::MALE;
		_voices.push_back(voice);
	}
	_wake = SDL_CreateSemaphore(0);
	if (_wake)
		_worker = SDL_CreateThread(run, "ScummVM speech", this);
	return _worker != nullptr;
}

WiiUSpeech::~WiiUSpeech() {
	{
		Common::StackLock lock(_mutex);
		_shutdown = true;
		cancelLocked();
	}
	if (_worker) {
		SDL_SemPost(_wake);
		SDL_WaitThread(_worker, nullptr);
	}
	if (_wake) SDL_DestroySemaphore(_wake);
	if (_initialized) espeak_ng_Terminate();
	clearState();
}

void WiiUSpeech::setLanguage(Common::String language) {
	language.toLowercase();
	for (uint i = 0; i < language.size(); ++i)
		if (language[i] == '_') language.setChar('-', i);
	_ttsState->_language = language;
	updateVoices();
}

void WiiUSpeech::updateVoices() {
	_ttsState->_availableVoices.clear();
	_ttsState->_activeVoice = 0;
	if (!_ttsState->_enabled) { stop(); return; }
	if (!_worker && (_initialized || !initialize()))
		return;
	Common::String lang = _ttsState->_language;
	Common::String base = lang.substr(0, lang.find('-'));
	for (const Voice &v : _voices) {
		if (v.language != base && !v.language.hasPrefix(base + "-"))
			continue;
		if (v.language == lang)
			_ttsState->_activeVoice = _ttsState->_availableVoices.size();
		_ttsState->_availableVoices.push_back(Common::TTSVoice(v.gender, Common::TTSVoice::ADULT,
			new Common::String(v.id), v.name));
	}
}

void WiiUSpeech::cancelLocked() {
	_queue.clear();
	_cancel = true;
	_paused = false;
	if (_stream) _mixer->stopHandle(_handle);
	_current.clear();
}

bool WiiUSpeech::stop() {
	Common::StackLock lock(_mutex);
	cancelLocked();
	return false;
}

bool WiiUSpeech::pause() {
	Common::StackLock lock(_mutex);
	if (_current.empty() && _queue.empty()) return true;
	if (!_paused && _stream) _mixer->pauseHandle(_handle, true);
	_paused = true;
	return false;
}

bool WiiUSpeech::resume() {
	Common::StackLock lock(_mutex);
	if (!_paused) return true;
	if (_stream) _mixer->pauseHandle(_handle, false);
	_paused = false;
	return false;
}

bool WiiUSpeech::say(const Common::U32String &text, Action action) {
	if (!_worker || text.empty() || _ttsState->_availableVoices.empty())
		return true;
	Utterance job;
	job.text = text.encode();
	job.voice = *static_cast<Common::String *>(_ttsState->_availableVoices[_ttsState->_activeVoice].getData());
	job.rate = _ttsState->_rate;
	job.pitch = _ttsState->_pitch;
	job.volume = _ttsState->_volume;
	Common::StackLock lock(_mutex);
	if (action == DROP && (!_current.empty() || !_queue.empty())) return true;
	if (action == QUEUE_NO_REPEAT && job.text == (_queue.empty() ? _current : _queue.back().text)) return true;
	if (action == INTERRUPT_NO_REPEAT && job.text == _current) {
		_queue.clear();
		return true;
	}
	if (action == INTERRUPT || action == INTERRUPT_NO_REPEAT) cancelLocked();
	const bool wake = _queue.empty();
	_queue.push(job);
	if (wake) SDL_SemPost(_wake);
	return false;
}

int WiiUSpeech::collect(short *samples, int count, espeak_EVENT *events) {
	if (!samples || count <= 0) return 0;
	WiiUSpeech *self = static_cast<WiiUSpeech *>(events[0].user_data);
	if (!self) return 1;
	// Bound decoded PCM while the mixer drains, including during a pause.
	for (;;) {
		{
			Common::StackLock lock(self->_mutex);
			if (self->_cancel || !self->_mixer->isSoundHandleActive(self->_handle)) return 1;
			if (!self->_paused && self->_stream->numQueuedStreams() < 12) {
				const uint32 size = count * sizeof(short);
				byte *copy = static_cast<byte *>(malloc(size));
				if (!copy) return 1;
				memcpy(copy, samples, size);
				self->_stream->queueBuffer(copy, size, DisposeAfterUse::YES, Audio::FLAG_16BITS);
				return 0;
			}
		}
		SDL_Delay(10);
	}
}

void WiiUSpeech::speak(const Utterance &job) {
	if (espeak_SetVoiceByName(job.voice.c_str()) != EE_OK) return;
	espeak_SetParameter(espeakRATE, job.rate < 0 ? 175 + job.rate : 175 + job.rate * 2, 0);
	espeak_SetParameter(espeakPITCH, 50 + job.pitch / 2, 0);
	espeak_SetParameter(espeakVOLUME, job.volume, 0);
	{
		Common::StackLock lock(_mutex);
		if (_cancel) return;
		_stream = Audio::makeQueuingAudioStream(espeak_ng_GetSampleRate(), false);
		_mixer->playStream(Audio::Mixer::kSpeechSoundType, &_handle, _stream, -1,
		                  Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO);
		if (_paused) _mixer->pauseHandle(_handle, true);
	}
	espeak_Synth(job.text.c_str(), job.text.size()+1, 0, POS_CHARACTER, 0, espeakCHARS_UTF8, nullptr, this);
	_stream->finish();
	while (_mixer->isSoundHandleActive(_handle)) SDL_Delay(10);
	Common::StackLock lock(_mutex);
	delete _stream;
	_stream = nullptr;
}

int WiiUSpeech::run(void *context) {
	WiiUSpeech *self = static_cast<WiiUSpeech *>(context);
	for (;;) {
		SDL_SemWait(self->_wake);
		for (;;) {
			Utterance job;
			{
				Common::StackLock lock(self->_mutex);
				if (self->_shutdown) return 0;
				if (self->_queue.empty()) break;
				job = self->_queue.pop();
				self->_cancel = false;
				self->_current = job.text;
			}
			self->speak(job);
			Common::StackLock lock(self->_mutex);
			self->_current.clear();
		}
	}
}
}

Common::TextToSpeechManager *createWiiUSpeechManager(Audio::Mixer *mixer) {
	return new WiiUSpeech(mixer);
}
