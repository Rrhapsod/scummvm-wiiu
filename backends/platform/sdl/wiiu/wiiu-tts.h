// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BACKENDS_PLATFORM_SDL_WIIU_TTS_H
#define BACKENDS_PLATFORM_SDL_WIIU_TTS_H

namespace Audio { class Mixer; }
namespace Common { class TextToSpeechManager; }
Common::TextToSpeechManager *createWiiUSpeechManager(Audio::Mixer *mixer);
#endif
