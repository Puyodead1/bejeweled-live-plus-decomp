// Microsoft.Xna.Framework.Audio and .Media: SoundEffect / SoundEffectInstance voices and MediaPlayer music, mixed
// in software on one SDL audio device (xna/src/Audio.cpp). Sound effects are XNB MS-ADPCM or PCM, decoded to 16-bit
// PCM on load; music is the WMA converted once to MS-ADPCM WAV (tools/convert-music) and streamed from disk.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "bcl/System.h"

#include <memory>
#include <vector>

namespace bj::audio {

// Decoded sound data: interleaved 16-bit samples.
struct Pcm
{
    int channels = 1;
    int sampleRate = 44100;
    std::vector<int16_t> samples;
    int LoopStart = 0, LoopLength = 0;  // in frames
};

struct Voice;      // a playing sound, owned by the mixer and its instance
struct MusicTrack; // a streamed song

// Opens the audio device (idempotent; a failure leaves the game silent).
void Initialize();
void Shutdown();
// Pauses or resumes all output, for app focus changes.
void SetSuspended(bool suspended);

}  // namespace bj::audio

namespace Microsoft::Xna::Framework::Audio {

class SoundEffectInstance;

class SoundEffect : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    SoundEffect() {}
    explicit SoundEffect(std::shared_ptr<const ::bj::audio::Pcm> pcm) : pcm_(std::move(pcm)) {}
    ::cs::Ref<SoundEffectInstance> CreateInstance();
    void Dispose() override { pcm_.reset(); }

    const std::shared_ptr<const ::bj::audio::Pcm>& Data() const { return pcm_; }

private:
    std::shared_ptr<const ::bj::audio::Pcm> pcm_;
};

class SoundEffectInstance : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    SoundEffectInstance() {}
    ~SoundEffectInstance() override;
    void Dispose() override;
    virtual bool IsLooped();
    virtual void SetIsLooped(bool v);
    virtual void Pause();
    virtual void Play();
    virtual void Resume();
    virtual SoundState State();
    virtual void Stop();
    float Volume();
    void SetVolume(float v);

    // ---- used by SoundEffect ----
    void Attach(std::shared_ptr<const ::bj::audio::Pcm> pcm);

private:
    std::shared_ptr<::bj::audio::Voice> voice_;
};

}  // namespace Microsoft::Xna::Framework::Audio

namespace Microsoft::Xna::Framework::Media {

class Song : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    Song() {}
    Song(const ::cs::String& name, const ::cs::String& path) : name_(name), path_(path) {}
    void Dispose() override {}
    ::cs::String Name() { return name_; }
    // File the music streams from (relative to the working directory or absolute).
    ::cs::String Path() const { return path_; }

private:
    ::cs::String name_, path_;
};

class MediaQueue : public virtual ::cs::Object
{
public:
    MediaQueue() {}
    ::cs::Ref<Song> ActiveSong() { return active_; }

    ::cs::Ref<Song> active_;
};

class MediaPlayer : public virtual ::cs::Object
{
public:
    MediaPlayer() {}
    static bool GameHasControl() { return true; }
    static bool IsRepeating();
    static void SetIsRepeating(bool v);
    static inline ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<::System::EventArgs>)>> MediaStateChanged{};
    static void Pause();
    static void Play(const ::cs::Ref<Song>& song);
    static ::cs::Ref<MediaQueue> Queue();
    static void Resume();
    static MediaState State();
    static void Stop();
    static float Volume();
    static void SetVolume(float v);

    // Raises MediaStateChanged on the game thread when the music stopped by itself; called once per frame by Game.
    static void Pump();
};

}  // namespace Microsoft::Xna::Framework::Media
