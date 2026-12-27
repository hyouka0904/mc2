// SPDX-License-Identifier: GPL-3.0-only
#include "mk_audio.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <cstring>

namespace mc2mk {

bool probeWav(const Bytes& wav, AudioFormat* out)
{
    if (wav.size() < 12 || memcmp(wav.data(), "RIFF", 4) || memcmp(wav.data() + 8, "WAVE", 4))
        return false;
    size_t pos = 12;
    uint32_t byte_rate = 0, data_size = 0;
    bool fmt = false;
    while (pos + 8 <= wav.size()) {
        Reader r(wav.data() + pos, 8);
        char id[4];
        r.read(id, 4);
        const uint32_t size = r.u32();
        const size_t body = pos + 8;
        if (!memcmp(id, "fmt ", 4) && body + 16 <= wav.size()) {
            Reader f(wav.data() + body, 16);
            uint8_t b[16];
            f.read(b, 16);
            out->codec = b[0] | b[1] << 8;
            out->channels = b[2] | b[3] << 8;
            out->rate = int(b[4] | b[5] << 8 | b[6] << 16 | uint32_t(b[7]) << 24);
            byte_rate = b[8] | b[9] << 8 | b[10] << 16 | uint32_t(b[11]) << 24;
            out->bits = b[14] | b[15] << 8;
            fmt = true;
        } else if (!memcmp(id, "data", 4)) {
            data_size = size;
        }
        pos = body + size + (size & 1);
    }
    if (fmt && byte_rate)
        out->seconds = double(data_size) / byte_rate;
    return fmt;
}

Bytes makeWav(const std::vector<int16_t>& samples, int channels, int rate)
{
    Writer w;
    const uint32_t data = uint32_t(samples.size() * 2);
    w.put("RIFF", 4);
    w.u32(36 + data);
    w.put("WAVE", 4);
    w.put("fmt ", 4);
    w.u32(16);
    const uint16_t fmt[2] = {1, uint16_t(channels)};
    w.put(fmt, 4);
    w.u32(uint32_t(rate));
    w.u32(uint32_t(rate * channels * 2));
    const uint16_t align[2] = {uint16_t(channels * 2), 16};
    w.put(align, 4);
    w.put("data", 4);
    w.u32(data);
    w.put(samples.data(), data);
    return w.data;
}

namespace {
struct MixerInit {
    bool ok;
    MixerInit() : ok(MIX_Init()) {}
};
} // namespace

static bool decode(const Bytes& input, int want_channels, int want_rate, int* channels, int* rate,
                   std::vector<int16_t>* samples, std::string* error)
{
    static MixerInit init;
    if (!init.ok) {
        if (error)
            *error = std::string("audio: ") + SDL_GetError();
        return false;
    }
    // closed here: the mixer leaves it open when it cannot read the file
    SDL_IOStream* io = SDL_IOFromConstMem(input.data(), input.size());
    MIX_AudioDecoder* dec = MIX_CreateAudioDecoder_IO(io, false, 0);
    if (!dec) {
        if (error)
            *error = std::string("audio: cannot decode this file (WAV, OGG, MP3 or FLAC): ") + SDL_GetError();
        if (io)
            SDL_CloseIO(io);
        return false;
    }
    SDL_AudioSpec src;
    MIX_GetAudioDecoderFormat(dec, &src);
    SDL_AudioSpec dst;
    dst.format = SDL_AUDIO_S16LE;
    dst.channels = want_channels > 0 ? want_channels : src.channels;
    dst.freq = want_rate > 0 ? want_rate : src.freq;
    samples->clear();
    std::vector<int16_t> buf(16384);
    int n;
    while ((n = MIX_DecodeAudio(dec, buf.data(), int(buf.size() * 2), &dst)) > 0)
        samples->insert(samples->end(), buf.begin(), buf.begin() + n / 2);
    MIX_DestroyAudioDecoder(dec);
    SDL_CloseIO(io);
    if (n < 0) {
        if (error)
            *error = std::string("audio: decoding failed: ") + SDL_GetError();
        return false;
    }
    *channels = dst.channels;
    *rate = dst.freq;
    return true;
}

bool decodeAudio(const Bytes& input, int* channels, int* rate, std::vector<int16_t>* samples, std::string* error)
{
    return decode(input, 0, 0, channels, rate, samples, error);
}

bool convertToWav(const Bytes& input, const std::string& name_hint, int channels, int rate, Bytes* wav,
                  AudioFormat* source, std::string* error)
{
    (void)name_hint;
    if (source) {
        *source = AudioFormat();
        if (!probeWav(input, source))
            source->codec = 0;
    }
    if (channels < 0 || channels > 2 || rate < 0 || rate > 96000) {
        if (error)
            *error = "audio: channels must be 1 or 2 and the rate at most 96000 Hz";
        return false;
    }
    int ch = 0, r = 0;
    std::vector<int16_t> samples;
    if (!decode(input, channels, rate, &ch, &r, &samples, error))
        return false;
    if (source && !source->codec) {
        source->channels = ch;
        source->rate = r;
        source->seconds = ch && r ? double(samples.size()) / ch / r : 0;
    }
    if (samples.empty()) {
        if (error)
            *error = "audio: the file has no samples";
        return false;
    }
    *wav = makeWav(samples, ch, r);
    return true;
}

} // namespace mc2mk
