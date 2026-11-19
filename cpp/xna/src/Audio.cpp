// Software mixer on one SDL audio device: SoundEffectInstance voices (decoded 16-bit PCM, linear resampling) plus one
// music track that stays MS-ADPCM in memory and is decoded block by block in the callback. All voice and music state is
// changed on the game thread under SDL_LockAudioDevice; the callback only reads it and advances positions.
#include "stubs/stubs.h"

#include "xna/Audio.h"

#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace xa = ::Microsoft::Xna::Framework::Audio;
namespace xm = ::Microsoft::Xna::Framework::Media;

namespace bj::audio {

// ---- formats -------------------------------------------------------------------------------------------------------

namespace {

constexpr int kAdaptation[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
constexpr int kDefaultCoef[7][2] = {{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}};

uint16_t U16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t U32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
int16_t S16(const uint8_t* p) { return int16_t(U16(p)); }

struct WaveFormat
{
    int tag = 0;  // 1 = PCM, 2 = MS-ADPCM
    int channels = 0;
    int rate = 0;
    int blockAlign = 0;
    int bits = 0;
    int samplesPerBlock = 0;
    std::vector<int> coef1, coef2;
};

bool ParseFormat(const uint8_t* p, size_t n, WaveFormat& f)
{
    if (n < 16) return false;
    f.tag = U16(p);
    f.channels = U16(p + 2);
    f.rate = int(U32(p + 4));
    f.blockAlign = U16(p + 12);
    f.bits = U16(p + 14);
    if (f.channels < 1 || f.channels > 2 || f.rate <= 0) return false;
    if (f.tag == 1) return f.bits == 16 || f.bits == 8;
    if (f.tag != 2 || f.blockAlign < 7 * f.channels) return false;
    f.samplesPerBlock = (f.blockAlign - 7 * f.channels) * 2 / f.channels + 2;
    int numCoef = 0;
    if (n >= 22)
    {
        f.samplesPerBlock = U16(p + 18);
        numCoef = U16(p + 20);
    }
    if (numCoef > 0 && n >= size_t(22 + numCoef * 4))
        for (int i = 0; i < numCoef; ++i)
        {
            f.coef1.push_back(S16(p + 22 + i * 4));
            f.coef2.push_back(S16(p + 24 + i * 4));
        }
    else
        for (auto& c : kDefaultCoef)
        {
            f.coef1.push_back(c[0]);
            f.coef2.push_back(c[1]);
        }
    return true;
}

// Decodes one MS-ADPCM block (possibly short, at the end of the data) to interleaved samples; returns the frame count.
size_t DecodeAdpcmBlock(const WaveFormat& f, const uint8_t* in, size_t bytes, int16_t* out)
{
    const int ch = f.channels;
    if (bytes < size_t(7 * ch)) return 0;
    int c1[2] = {}, c2[2] = {}, delta[2] = {}, s1[2] = {}, s2[2] = {};
    const uint8_t* p = in;
    for (int c = 0; c < ch; ++c)
    {
        size_t idx = std::min<size_t>(*p++, f.coef1.size() - 1);
        c1[c] = f.coef1[idx];
        c2[c] = f.coef2[idx];
    }
    for (int c = 0; c < ch; ++c, p += 2) delta[c] = S16(p);
    for (int c = 0; c < ch; ++c, p += 2) s1[c] = S16(p);
    for (int c = 0; c < ch; ++c, p += 2) s2[c] = S16(p);

    size_t frames = 2 + (bytes - size_t(7 * ch)) * 2 / size_t(ch);
    if (f.samplesPerBlock > 0) frames = std::min(frames, size_t(f.samplesPerBlock));
    int16_t* o = out;
    for (int c = 0; c < ch; ++c) *o++ = int16_t(s2[c]);
    for (int c = 0; c < ch; ++c) *o++ = int16_t(s1[c]);

    const size_t total = frames * size_t(ch);
    size_t produced = size_t(2 * ch);
    const uint8_t* end = in + bytes;
    int c = 0;
    auto expand = [&](int nibble) {
        int signedNibble = nibble >= 8 ? nibble - 16 : nibble;
        int predictor = ((s1[c] * c1[c]) + (s2[c] * c2[c])) >> 8;
        predictor += signedNibble * delta[c];
        predictor = std::clamp(predictor, -32768, 32767);
        s2[c] = s1[c];
        s1[c] = predictor;
        delta[c] = (kAdaptation[nibble] * delta[c]) >> 8;
        if (delta[c] < 16) delta[c] = 16;
        *o++ = int16_t(predictor);
        ++produced;
        c = (c + 1) % ch;
    };
    while (p < end && produced < total)
    {
        uint8_t b = *p++;
        expand(b >> 4);
        if (produced < total) expand(b & 15);
    }
    return produced / size_t(ch);
}

}  // namespace

std::shared_ptr<Pcm> DecodeWaveFormat(const uint8_t* format, size_t formatSize, const uint8_t* data, size_t dataSize)
{
    WaveFormat f;
    if (!ParseFormat(format, formatSize, f)) return nullptr;
    auto pcm = std::make_shared<Pcm>();
    pcm->channels = f.channels;
    pcm->sampleRate = f.rate;
    if (f.tag == 1 && f.bits == 16)
    {
        pcm->samples.resize(dataSize / 2);
        for (size_t i = 0; i < pcm->samples.size(); ++i) pcm->samples[i] = S16(data + i * 2);
    }
    else if (f.tag == 1)
    {
        pcm->samples.resize(dataSize);
        for (size_t i = 0; i < dataSize; ++i) pcm->samples[i] = int16_t((int(data[i]) - 128) << 8);
    }
    else
    {
        size_t blocks = (dataSize + size_t(f.blockAlign) - 1) / size_t(f.blockAlign);
        pcm->samples.resize(blocks * size_t(f.samplesPerBlock) * size_t(f.channels));
        size_t frames = 0;
        for (size_t off = 0; off < dataSize; off += size_t(f.blockAlign))
        {
            size_t n = std::min(size_t(f.blockAlign), dataSize - off);
            frames += DecodeAdpcmBlock(f, data + off, n, pcm->samples.data() + frames * size_t(f.channels));
        }
        pcm->samples.resize(frames * size_t(f.channels));
    }
    return pcm;
}

// ---- mixer ---------------------------------------------------------------------------------------------------------

struct Voice
{
    std::shared_ptr<const Pcm> pcm;
    double position = 0;  // in source frames
    xa::SoundState state = xa::SoundState::Stopped;
    bool looped = false;
    float volume = 1.0f;
    bool mixing = false;  // in Mixer::voices
};

struct MusicTrack
{
    std::string path;
    std::vector<uint8_t> file;
    WaveFormat format;
    size_t dataOffset = 0, dataSize = 0;
    size_t nextByte = 0;  // relative to dataOffset
    std::vector<int16_t> block;
    size_t blockFrames = 0;
    double blockPosition = 0;  // frames into block
};

namespace {

struct Mixer
{
    SDL_AudioDeviceID device = 0;
    int rate = 44100;
    std::vector<std::shared_ptr<Voice>> voices;
    std::shared_ptr<MusicTrack> music;
    xm::MediaState musicState = xm::MediaState::Stopped;
    bool repeat = false;
    float musicVolume = 1.0f;
    std::atomic<bool> musicEnded{false};
    bool stateChanged = false;  // game thread only
    std::vector<float> mix;
};

Mixer& M()
{
    static Mixer m;
    return m;
}

struct Lock
{
    Lock() { if (M().device) SDL_LockAudioDevice(M().device); }
    ~Lock() { if (M().device) SDL_UnlockAudioDevice(M().device); }
};

// Returns false when the track ended.
bool RefillMusic(MusicTrack& t, bool repeat)
{
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        if (t.nextByte < t.dataSize)
        {
            const uint8_t* src = t.file.data() + t.dataOffset + t.nextByte;
            const int ch = t.format.channels;
            if (t.format.tag == 2)
            {
                size_t n = std::min(size_t(t.format.blockAlign), t.dataSize - t.nextByte);
                t.block.resize(size_t(t.format.samplesPerBlock) * size_t(ch));
                t.blockFrames = DecodeAdpcmBlock(t.format, src, n, t.block.data());
                t.nextByte += n;
            }
            else
            {
                size_t frameBytes = size_t(ch) * 2;
                size_t n = std::min<size_t>(4096 * frameBytes, (t.dataSize - t.nextByte) / frameBytes * frameBytes);
                if (n == 0)
                {
                    t.nextByte = t.dataSize;
                    continue;
                }
                t.block.resize(n / 2);
                for (size_t i = 0; i < t.block.size(); ++i) t.block[i] = S16(src + i * 2);
                t.blockFrames = n / frameBytes;
                t.nextByte += n;
            }
            if (t.blockFrames > 0) return true;
            continue;
        }
        if (!repeat) return false;
        t.nextByte = 0;
    }
    return false;
}

void MixMusic(Mixer& m, float* out, int frames)
{
    if (!m.music || m.musicState != xm::MediaState::Playing) return;
    MusicTrack& t = *m.music;
    const double step = double(t.format.rate) / double(m.rate);
    const int ch = t.format.channels;
    const float gain = m.musicVolume / 32768.0f;
    for (int i = 0; i < frames; ++i)
    {
        while (t.blockPosition >= double(t.blockFrames))
        {
            t.blockPosition -= double(t.blockFrames);
            if (!RefillMusic(t, m.repeat))
            {
                m.musicState = xm::MediaState::Stopped;
                m.musicEnded = true;
                return;
            }
        }
        size_t f = size_t(t.blockPosition);
        float l = t.block[f * size_t(ch)];
        float r = ch == 2 ? t.block[f * 2 + 1] : l;
        out[i * 2] += l * gain;
        out[i * 2 + 1] += r * gain;
        t.blockPosition += step;
    }
}

void MixVoice(Mixer& m, Voice& v, float* out, int frames)
{
    const Pcm& pcm = *v.pcm;
    const int ch = pcm.channels;
    const size_t total = pcm.samples.size() / size_t(ch);
    if (total == 0)
    {
        v.state = xa::SoundState::Stopped;
        return;
    }
    const double step = double(pcm.sampleRate) / double(m.rate);
    const bool region = pcm.LoopLength > 0 && size_t(pcm.LoopStart + pcm.LoopLength) <= total;
    const double loopEnd = region ? double(pcm.LoopStart + pcm.LoopLength) : double(total);
    const double loopStart = region ? double(pcm.LoopStart) : 0.0;
    const float gain = v.volume / 32768.0f;
    for (int i = 0; i < frames; ++i)
    {
        if (v.looped && v.position >= loopEnd) v.position -= loopEnd - loopStart;
        if (v.position >= double(total))
        {
            v.state = xa::SoundState::Stopped;
            v.position = 0;
            return;
        }
        size_t f = size_t(v.position);
        double frac = v.position - double(f);
        size_t g = f + 1 < total ? f + 1 : f;
        const int16_t* s = pcm.samples.data();
        float l = float(s[f * size_t(ch)] + (s[g * size_t(ch)] - s[f * size_t(ch)]) * frac);
        float r = ch == 2 ? float(s[f * 2 + 1] + (s[g * 2 + 1] - s[f * 2 + 1]) * frac) : l;
        out[i * 2] += l * gain;
        out[i * 2 + 1] += r * gain;
        v.position += step;
    }
}

void SDLCALL Callback(void*, Uint8* stream, int len)
{
    Mixer& m = M();
    const int frames = len / 4;
    m.mix.assign(size_t(frames) * 2, 0.0f);
    MixMusic(m, m.mix.data(), frames);
    for (auto& v : m.voices)
        if (v->state == xa::SoundState::Playing) MixVoice(m, *v, m.mix.data(), frames);
    // Finished voices leave the list here; the game thread sees them as Stopped.
    m.voices.erase(std::remove_if(m.voices.begin(), m.voices.end(),
                                  [](const std::shared_ptr<Voice>& v) {
                                      if (v->state != xa::SoundState::Stopped) return false;
                                      v->mixing = false;
                                      return true;
                                  }),
                   m.voices.end());
    auto* o = reinterpret_cast<int16_t*>(stream);
    for (size_t i = 0; i < m.mix.size(); ++i) o[i] = int16_t(std::clamp(m.mix[i], -1.0f, 1.0f) * 32767.0f);

    // Debug aid: BJ_AUDIO_DUMP=<file> records the first minute of the mix as raw 16-bit stereo at the device rate
    // (logged at start-up), to check the output without listening.
    static std::FILE* dump = [] {
        const char* path = std::getenv("BJ_AUDIO_DUMP");
        return path && *path ? std::fopen(path, "wb") : nullptr;
    }();
    static long dumped = 0;
    if (dump != nullptr && dumped < 60L * m.rate)
    {
        std::fwrite(stream, 1, size_t(len), dump);
        std::fflush(dump);
        dumped += frames;
    }
}

bool LoadMusic(MusicTrack& t, const std::string& path)
{
    std::FILE* fp = std::fopen(path.c_str(), "rb");
    if (fp == nullptr) return false;
    std::fseek(fp, 0, SEEK_END);
    long size = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    t.file.resize(size > 0 ? size_t(size) : 0);
    size_t read = t.file.empty() ? 0 : std::fread(t.file.data(), 1, t.file.size(), fp);
    std::fclose(fp);
    if (read != t.file.size() || t.file.size() < 12 || std::memcmp(t.file.data(), "RIFF", 4) != 0 ||
        std::memcmp(t.file.data() + 8, "WAVE", 4) != 0)
        return false;
    bool haveFormat = false;
    for (size_t off = 12; off + 8 <= t.file.size();)
    {
        const uint8_t* chunk = t.file.data() + off;
        size_t size = U32(chunk + 4);
        size_t body = off + 8;
        size_t avail = std::min(size, t.file.size() - body);
        if (std::memcmp(chunk, "fmt ", 4) == 0) haveFormat = ParseFormat(chunk + 8, avail, t.format);
        else if (std::memcmp(chunk, "data", 4) == 0)
        {
            t.dataOffset = body;
            t.dataSize = avail;
        }
        off = body + size + (size & 1);
    }
    if (!haveFormat || t.dataSize == 0 || (t.format.tag == 1 && t.format.bits != 16)) return false;
    t.path = path;
    return true;
}

}  // namespace

void Initialize()
{
    Mixer& m = M();
    if (m.device) return;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
    {
        SDL_Log("audio: SDL_InitSubSystem failed: %s", SDL_GetError());
        return;
    }
    SDL_AudioSpec want{}, have{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &Callback;
    m.device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (m.device == 0)
    {
        SDL_Log("audio: SDL_OpenAudioDevice failed: %s", SDL_GetError());
        return;
    }
    m.rate = have.freq;
    SDL_Log("audio: %d Hz, %d channels, %d-frame buffer", have.freq, int(have.channels), int(have.samples));
    SDL_PauseAudioDevice(m.device, 0);
}

void Shutdown()
{
    Mixer& m = M();
    if (m.device) SDL_CloseAudioDevice(m.device);
    m.device = 0;
    for (auto& v : m.voices) v->mixing = false;
    m.voices.clear();
    m.music.reset();
}

void SetSuspended(bool suspended)
{
    if (M().device) SDL_PauseAudioDevice(M().device, suspended ? 1 : 0);
}

}  // namespace bj::audio

// ---- SoundEffect ---------------------------------------------------------------------------------------------------

namespace Microsoft::Xna::Framework::Audio {

using bj::audio::Lock;
using bj::audio::M;

::cs::Ref<SoundEffectInstance> SoundEffect::CreateInstance()
{
    auto instance = ::cs::New<SoundEffectInstance>();
    if (pcm_) instance->Attach(pcm_);
    return instance;
}

void SoundEffectInstance::Attach(std::shared_ptr<const ::bj::audio::Pcm> pcm)
{
    voice_ = std::make_shared<::bj::audio::Voice>();
    voice_->pcm = std::move(pcm);
}

SoundEffectInstance::~SoundEffectInstance() { Dispose(); }

void SoundEffectInstance::Dispose()
{
    if (!voice_) return;
    Stop();
    voice_.reset();
}

bool SoundEffectInstance::IsLooped() { return voice_ && voice_->looped; }

void SoundEffectInstance::SetIsLooped(bool v)
{
    if (!voice_) return;
    Lock lock;
    voice_->looped = v;
}

void SoundEffectInstance::Pause()
{
    if (!voice_) return;
    Lock lock;
    if (voice_->state == SoundState::Playing) voice_->state = SoundState::Paused;
}

void SoundEffectInstance::Play()
{
    if (!voice_ || !M().device) return;
    Lock lock;
    if (voice_->state == SoundState::Playing) return;
    if (voice_->state == SoundState::Stopped) voice_->position = 0;
    voice_->state = SoundState::Playing;
    if (!voice_->mixing)
    {
        voice_->mixing = true;
        M().voices.push_back(voice_);
    }
}

void SoundEffectInstance::Resume()
{
    if (!voice_) return;
    Lock lock;
    if (voice_->state == SoundState::Paused) voice_->state = SoundState::Playing;
}

SoundState SoundEffectInstance::State()
{
    if (!voice_) return SoundState::Stopped;
    Lock lock;
    return voice_->state;
}

void SoundEffectInstance::Stop()
{
    if (!voice_) return;
    Lock lock;
    voice_->state = SoundState::Stopped;
    voice_->position = 0;
    if (voice_->mixing)
    {
        auto& voices = M().voices;
        voices.erase(std::remove(voices.begin(), voices.end(), voice_), voices.end());
        voice_->mixing = false;
    }
}

float SoundEffectInstance::Volume() { return voice_ ? voice_->volume : 1.0f; }

void SoundEffectInstance::SetVolume(float v)
{
    if (!voice_) return;
    Lock lock;
    voice_->volume = std::clamp(v, 0.0f, 1.0f);
}

}  // namespace Microsoft::Xna::Framework::Audio

// ---- MediaPlayer ---------------------------------------------------------------------------------------------------

namespace Microsoft::Xna::Framework::Media {

using bj::audio::Lock;
using bj::audio::M;

namespace {

::cs::Ref<MediaQueue>& QueueRef()
{
    static ::cs::Ref<MediaQueue> queue = ::cs::New<MediaQueue>();
    return queue;
}

void SetState(MediaState state)
{
    auto& m = M();
    if (m.musicState != state) m.stateChanged = true;
    m.musicState = state;
}

}  // namespace

bool MediaPlayer::IsRepeating() { return M().repeat; }

void MediaPlayer::SetIsRepeating(bool v)
{
    Lock lock;
    M().repeat = v;
}

void MediaPlayer::Play(const ::cs::Ref<Song>& song)
{
    auto& m = M();
    QueueRef()->active_ = song;
    std::shared_ptr<bj::audio::MusicTrack> track;
    if (song)
    {
        std::string path = song->Path().ToUtf8();
        if (m.music && m.music->path == path)
            track = m.music;
        else
        {
            track = std::make_shared<bj::audio::MusicTrack>();
            if (!bj::audio::LoadMusic(*track, path))
            {
                SDL_Log("audio: cannot play music %s", path.c_str());
                track.reset();
            }
            else
                SDL_Log("audio: music %s", path.c_str());
        }
    }
    {
        Lock lock;
        if (track)
        {
            track->nextByte = 0;
            track->blockFrames = 0;
            track->blockPosition = 0;
        }
        m.music = track;
        m.musicEnded = false;
        SetState(track && m.device ? MediaState::Playing : MediaState::Stopped);
    }
}

void MediaPlayer::Pause()
{
    Lock lock;
    if (M().musicState == MediaState::Playing) SetState(MediaState::Paused);
}

void MediaPlayer::Resume()
{
    Lock lock;
    if (M().musicState == MediaState::Paused && M().music) SetState(MediaState::Playing);
}

void MediaPlayer::Stop()
{
    Lock lock;
    SetState(MediaState::Stopped);
    if (M().music)
    {
        M().music->nextByte = 0;
        M().music->blockFrames = 0;
        M().music->blockPosition = 0;
    }
}

::cs::Ref<MediaQueue> MediaPlayer::Queue() { return QueueRef(); }

MediaState MediaPlayer::State()
{
    Lock lock;
    return M().musicState;
}

float MediaPlayer::Volume() { return M().musicVolume; }

void MediaPlayer::SetVolume(float v)
{
    Lock lock;
    M().musicVolume = std::clamp(v, 0.0f, 1.0f);
}

void MediaPlayer::Pump()
{
    auto& m = M();
    if (m.musicEnded.exchange(false)) m.stateChanged = true;
    if (!m.stateChanged) return;
    m.stateChanged = false;
    if (MediaStateChanged) MediaStateChanged->Invoke(::cs::Ref<::cs::Object>(), ::cs::New<::System::EventArgs>());
}

}  // namespace Microsoft::Xna::Framework::Media
