/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2023-2025  Benoit Blancard <benblan@users.sourceforge.net>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as 
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of 
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *  See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>. 
 * 
 */

#include "sdlmixeraudio.h"

#include <algorithm>
#include <atomic>
#include <vector>

#include "adlmidi.h"

#include "fs-utils/log/log.h"
#include "sdlmixersound.h"

namespace {

/*!
 * This flag is used to control the execution of the music callback
 */
std::atomic<bool> is_playing { false };
/*!
 * The music gain, applied by the post mix callback. SDL3_mixer mixes in
 * 32bits float samples, so we work in this format for ADLMIDI too.
 */
std::atomic<float> s_musicGain { 1.0f };
//! The final format for audio
struct ADLMIDI_AudioFormat s_audioFormat;
/*!
 * It's the midi player who is in charge of playing all music.
 * This midi player allows us to use AIL 2.0 banks which were used originally in Syndicate
 * The bank corresponding to Syndicate was 19.
 */
struct ADL_MIDIPlayer *pMidiPlayer = nullptr;
/*!
 * Scratch buffer used to render the music before adding it to the mixed
 * output. Only used by the audio thread.
 */
std::vector<float> s_musicBuffer;

/**
 * This is the post mix callback that SDL3_mixer will call once all the
 * samples have been mixed. ADLMIDI output is added to the float32 buffer
 * that SDL3_mixer is about to send to the audio device, so that music and
 * sound effects are mixed together.
 * See https://github.com/Wohlstand/libADLMIDI/blob/master/examples/
 */
void SDLCALL fs_post_mix_callback(void *userdata, [[maybe_unused]] MIX_Mixer *pMixer,
                                  const SDL_AudioSpec *spec, float *pcm, int samples) {
    if (!is_playing.load(std::memory_order_relaxed)) {
        return;
    }

    struct ADL_MIDIPlayer *p = static_cast<struct ADL_MIDIPlayer *>(userdata);
    if (p == nullptr || spec == nullptr || pcm == nullptr || spec->channels <= 0) {
        return;
    }

    const int channels = spec->channels;
    const int frames = samples / channels;
    if (frames <= 0) {
        return;
    }

    // ADLMIDI always generates an interleaved stereo signal.
    // Note that adl_playFormat() expects the sample count for ALL the
    // channels (ie 2 * frames for a stereo output).
    s_musicBuffer.resize(static_cast<size_t>(frames) * 2);
    int renderedSamples = adl_playFormat(p, frames * 2,
                                         reinterpret_cast<ADL_UInt8 *>(s_musicBuffer.data()),
                                         reinterpret_cast<ADL_UInt8 *>(s_musicBuffer.data() + 1),
                                         &s_audioFormat);
    if (renderedSamples <= 0) {
        is_playing.store(false, std::memory_order_relaxed);
        return;
    }
    const int renderedFrames = renderedSamples / 2;

    const float gain = s_musicGain.load(std::memory_order_relaxed);
    for (int frame = 0; frame < renderedFrames; frame++) {
        const float left = s_musicBuffer[frame * 2] * gain;
        const float right = s_musicBuffer[frame * 2 + 1] * gain;
        if (channels == 2) {
            pcm[frame * 2] += left;
            pcm[frame * 2 + 1] += right;
        } else {
            // Mono mixer: downmix the stereo music
            const float mono = (left + right) * 0.5f;
            for (int channel = 0; channel < channels; channel++) {
                pcm[frame * channels + channel] += mono;
            }
        }
    }
}

}

namespace fs_eng {

SdlMixerAudio::SdlMixerAudio() {
    initialized_ = false;
    pMixer_ = nullptr;
    tracks_.fill(nullptr);
    channelVolumes_.fill(kMaxVolume);
    soundVolume_ = kMaxVolume;
    musicVolume_ = kMaxVolume;
    pMidiPlayer = nullptr;
}

SdlMixerAudio::~SdlMixerAudio() {}

float SdlMixerAudio::toGain(int volume) {
    return static_cast<float>(std::clamp(volume, 0, kMaxVolume)) / static_cast<float>(kMaxVolume);
}

/*!
 * Initialize the audio system using SDL3_mixer.
 * \param freq The frequency
 * \param fmt A format (unused: SDL3_mixer always mixes in 32bits float)
 * \param chan Mono or stereo
 * \param chunksize Chunksize (unused: SDL3_mixer manages its own buffering)
 * \return True is initialization is ok.
 */
bool SdlMixerAudio::init(EFrequency freq, [[maybe_unused]] EFormat fmt, EChannel chan,
                         [[maybe_unused]] int chunksize) {

    LOG(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Initializing sound system with SDL3_mixer..."));

    if (initialized_) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("SDL Mixer has already been initialized."));
        return true;
    }

    if (!MIX_Init()) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Failed to initialize SDL Mixer: %s", SDL_GetError()));
        return false;
    }

    // Choosing the frequency
    int frequency;
    switch (freq) {
        case FRQ_11025:
            frequency = 11025;
            break;
        case FRQ_22050:
            frequency = 22050;
            break;
        case FRQ_44100:
            frequency = 44100;
            break;
        default:
            frequency = 44100;
    }

    // Choosing the channel
    int channelCount;
    switch (chan) {
        case MONO :
            channelCount = 1;
            break;
        case STEREO:
            channelCount = 2;
            break;
        default:
            channelCount = 2;
            break;
    }

    SDL_AudioSpec requestedSpec;
    SDL_zero(requestedSpec);
    requestedSpec.format = SDL_AUDIO_F32;
    requestedSpec.channels = channelCount;
    requestedSpec.freq = frequency;

    // MIX_CreateMixerDevice() initializes the SDL audio subsystem itself.
    pMixer_ = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &requestedSpec);
    if (pMixer_ == nullptr) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Failed to initialize SDL Mixer: %s", SDL_GetError()));
        MIX_Quit();
        return false;
    }

    SDL_AudioSpec obtainedSpec;
    SDL_zero(obtainedSpec);
    if (!MIX_GetMixerFormat(pMixer_, &obtainedSpec)) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Could not get the mixer format: %s", SDL_GetError()));
    }

    // Allocate the tracks that are used as the engine sound channels
    for (int i = 0; i < kChannelCount; i++) {
        tracks_[i] = MIX_CreateTrack(pMixer_);
        if (tracks_[i] == nullptr) {
            FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Could not create mixer track: %s", SDL_GetError()));
            return false;
        }
    }

    // SDL3_mixer always mixes in 32bits float samples.
    // containerSize is the size of one sample of the type and sampleOffset
    // the distance between two samples of the same channel.
    s_audioFormat.type = ADLMIDI_SampleType_F32;
    s_audioFormat.containerSize = sizeof(float);
    s_audioFormat.sampleOffset = sizeof(float) * 2;

    // initialize the player
    int mixerFrequency = obtainedSpec.freq > 0 ? obtainedSpec.freq : frequency;
    pMidiPlayer = adl_init(mixerFrequency);
    if (!pMidiPlayer) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "init", ("Couldn't initialize ADLMIDI: %s\n", adl_errorString()));
        return false;
    }

    adl_switchEmulator(pMidiPlayer, ADLMIDI_EMU_NUKED);

    // We no longer use the SDL_Mixer music API: the ADLMIDI output is added
    // to the mixed buffer by the post mix callback.
    MIX_SetPostMixCallback(pMixer_, fs_post_mix_callback, pMidiPlayer);

    adl_setNumChips(pMidiPlayer, 1);
    // We are using the Bank 19 which is the one for syndicate
    adl_setBank(pMidiPlayer, 19);

    LOG(Log::k_FLG_SND, "Audio", "init", ("Sound system initialized"));

    initialized_ = true;
    return true;
}

/*!
 * Destroy the audio system.
 * \return True if ok.
 */
bool SdlMixerAudio::quit(void) {
    if (!initialized_) {
        return false;
    }

    is_playing.store(false, std::memory_order_relaxed);

    if (pMidiPlayer) {
        adl_close(pMidiPlayer);
        pMidiPlayer = nullptr;
    }

    if (pMixer_) {
        MIX_SetPostMixCallback(pMixer_, nullptr, nullptr);
        // Destroying the mixer destroys its tracks as well
        MIX_DestroyMixer(pMixer_);
        pMixer_ = nullptr;
    }
    tracks_.fill(nullptr);
    MIX_Quit();

    initialized_ = false;
    return true;
}

/*!
 * Sets the music volume.
 * \param volume The volume level. If greater than the maximum
 * volume, then the maximum is set.
 */
void SdlMixerAudio::setMusicVolume(int volume)
{
    musicVolume_ = std::clamp(volume, 0, kMaxVolume);
    s_musicGain.store(toGain(musicVolume_), std::memory_order_relaxed);
}

/*!
 * Returns the music volume.
 * \return -1 if the system has not been initialized.
 */
int SdlMixerAudio::getMusicVolume() {
    if (initialized_) {
        return musicVolume_;
    } else {
        return -1;
    }
}

/*!
 * Sets the sound volume.
 * \param volume The volume level. If greater than the maximum
 * volume, then the maximum is set.
 * \param channel The channel on which the volume is set. if -1, then it's all channels
 */
void SdlMixerAudio::setSoundVolume(int volume, int channel)
{
    if (!initialized_) {
        return;
    }

    volume = std::clamp(volume, 0, kMaxVolume);
    if (channel < 0) {
        soundVolume_ = volume;
        for (int i = 0; i < kChannelCount; i++) {
            applyChannelGain(i);
        }
    } else if (channel < kChannelCount) {
        channelVolumes_[channel] = volume;
        applyChannelGain(channel);
    }
}

/*!
 * Returns the sound volume.
 * \return -1 if the system has not been initialized.
 */
int SdlMixerAudio::getSoundVolume(int channel) {
    if (!initialized_) {
        return -1;
    }
    if (channel < 0 || channel >= kChannelCount) {
        return soundVolume_;
    }
    return channelVolumes_[channel];
}

void SdlMixerAudio::applyChannelGain(int channel) {
    if (tracks_[channel] == nullptr) {
        return;
    }
    float gain = toGain(channelVolumes_[channel]) * toGain(soundVolume_);
    MIX_SetTrackGain(tracks_[channel], gain);
}

void SdlMixerAudio::stopSound(int channel) {
    if (!initialized_) {
        return;
    }
    if (channel < 0) {
        MIX_StopAllTracks(pMixer_, 0);
    } else if (channel < kChannelCount) {
        MIX_StopTrack(tracks_[channel], 0);
    }
}

/*!
 * Returns the maximum volume possible
 * \return The maximum for the underneath system.
 */
int SdlMixerAudio::getMaxVolume() {
    return kMaxVolume;
}

/*!
 * Loads an audio sample from a memory buffer.
 * \param soundData Data as loaded from original resource
 * \param size The size of the input data
 * \return The audio data or nullptr if loading failed.
 */
MIX_Audio *SdlMixerAudio::loadAudio(uint8_t *soundData, uint32_t size) {
    if (!initialized_ || pMixer_ == nullptr) {
        return nullptr;
    }

    SDL_IOStream *pIO = SDL_IOFromMem(soundData, size);
    if (pIO == nullptr) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "loadAudio", ("Failed creating SDL_IOStream from memory"));
        return nullptr;
    }

    // closeio = true so that the stream is closed with the audio
    return MIX_LoadAudio_IO(pMixer_, pIO, true, true);
}

/*!
 * Plays the given audio on the given channel.
 * \param pAudio The audio data to play
 * \param channel The channel to use. If -1, the first free channel is used.
 * \param loops Number of times the sound is looped (0 plays it once, -1 loops forever)
 * \param volume The volume of the sample (0..kMaxVolume)
 */
void SdlMixerAudio::playAudio(MIX_Audio *pAudio, int channel, int loops, int volume) {
    if (!initialized_ || pMixer_ == nullptr || pAudio == nullptr) {
        return;
    }

    int channelIndex = channel;
    if (channelIndex < 0 || channelIndex >= kChannelCount) {
        // Use the first free channel if none is given
        channelIndex = -1;
        for (int i = 0; i < kChannelCount; i++) {
            if (!MIX_TrackPlaying(tracks_[i])) {
                channelIndex = i;
                break;
            }
        }
        if (channelIndex < 0) {
            // All channels are busy: steal the first one
            channelIndex = 0;
        }
    } else {
        // The requested channel may still be playing a previous sound
        MIX_StopTrack(tracks_[channelIndex], 0);
    }

    MIX_Track *pTrack = tracks_[channelIndex];
    channelVolumes_[channelIndex] = std::clamp(volume, 0, kMaxVolume);
    MIX_SetTrackAudio(pTrack, pAudio);
    applyChannelGain(channelIndex);

    if (loops == 0) {
        MIX_PlayTrack(pTrack, 0);
    } else {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, loops);
        MIX_PlayTrack(pTrack, props);
        SDL_DestroyProperties(props);
    }
}

/*!
 * Returns an instance of Sound for this implementation of Audio
 * \return Returns an instance of SdlMixerSound.
 */
std::unique_ptr<Sound> SdlMixerAudio::createSound() {
    return std::make_unique<SdlMixerSound>(this);
}

bool SdlMixerAudio::openFile(std::string path) {
    if (adl_openFile(pMidiPlayer, path.c_str()) < 0) {
        FSERR(Log::k_FLG_SND, "SdlMixerAudio", "openFile", ("Couldn't open music file: %s\n", adl_errorInfo(pMidiPlayer)));
        return false;
    }
    is_playing.store(false, std::memory_order_relaxed);

    return true;
}

/*!
 * A XMI file used in Syndicate can contain multiple songs.
 * @param songNb The song to play
 * @param loop True to play the sing indefinitly
 */
void SdlMixerAudio::playMusic(int songNb, bool loop) {
    pauseMusic();
    // We use the loop marker that are in the file
    adl_setLoopEnabled(pMidiPlayer, loop ? 1 : 0);
    adl_selectSongNum(pMidiPlayer, songNb);
    resumeMusic();
}

/*!
 * @brief 
 */
void SdlMixerAudio::pauseMusic() {
    is_playing.store(false, std::memory_order_relaxed);
}

/*!
 * @brief 
 */
void SdlMixerAudio::resumeMusic() {
    is_playing.store(true, std::memory_order_relaxed);
}

/*!
 * @brief 
 */
void SdlMixerAudio::stopMusic() {
    is_playing.store(false, std::memory_order_relaxed);
}

}
