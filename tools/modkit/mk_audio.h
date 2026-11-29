// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_AUDIO_H
#define MC2_MK_AUDIO_H

// Sound conversion (F4): WAV (PCM or ADPCM), OGG Vorbis, MP3 and FLAC to the
// uncompressed WAV the game plays. Decoding goes through SDL_mixer.
//
// The game's sounds are 16-bit (some 8-bit) PCM or MS-ADPCM, mono or stereo,
// at 11025, 22050 or 44100 Hz. A replacement is written as 16-bit PCM with
// the channels and rate of the file it replaces, so it mixes the same way.

#include "mk_util.h"

namespace mc2mk {

struct AudioFormat {
    int channels = 1;
    int rate = 22050;
    int bits = 16;      // of the stored samples (ADPCM: 4)
    int codec = 1;      // WAVE format tag: 1 PCM, 2 MS-ADPCM
    double seconds = 0; // length
};

// Reads the fmt chunk of a WAV file without decoding it.
bool probeWav(const Bytes& wav, AudioFormat* out);

// Decodes any supported file and writes 16-bit PCM WAV with `channels` and
// `rate` (0 keeps the source value).
bool convertToWav(const Bytes& input, const std::string& name_hint, int channels, int rate, Bytes* wav,
                  AudioFormat* source, std::string* error);

// Decodes to interleaved 16-bit samples (for previews).
bool decodeAudio(const Bytes& input, int* channels, int* rate, std::vector<int16_t>* samples, std::string* error);

Bytes makeWav(const std::vector<int16_t>& samples, int channels, int rate);

} // namespace mc2mk

#endif
