/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010, 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-engine/sound/soundmanager.h"

#include <cstring>
#include <memory>

#include "fs-engine/sound/audio.h"
#include "fs-utils/io/file.h"
#include "fs-utils/log/log.h"
#include "fs-engine/appcontext.h"

namespace fs_eng {

namespace {
/*!
 * Returns the length of a VOC sample up to (and including) its terminator byte.
 * Samples in the data files are padded with leftover bytes after the VOC
 * terminator, and that padding differs between releases (floppy vs GOG).
 * SDL_mixer's VOC loader reads past the terminator and can interpret the
 * padding as another block, overflowing its buffer, so the padding must be
 * trimmed before the sample is handed over.
 *
 * The returned buffer deliberately ends right after the terminator type byte:
 * a loader that looks for a 3-byte block length before checking for the
 * terminator then reads past the end and fails cleanly instead of overrunning.
 *
 * \param sample Start of the VOC sample.
 * \param size Size of the sample as given by the TAB file.
 * \return The trimmed size, or size if the sample is not a VOC file.
 */
uint32_t vocLength(const uint8_t *sample, uint32_t size) {
    if (size < 26 || memcmp(sample, "Creative Voice File", 19) != 0) {
        return size;
    }

    uint32_t pos = fs_utl::READ_LE_UINT16(sample + 20);
    while (pos < size) {
        if (sample[pos] == 0) {
            // Terminator block: keep the type byte, drop what follows.
            return pos + 1;
        }
        if (pos + 4 > size) {
            break;
        }
        uint32_t blockLen = sample[pos + 1] | (sample[pos + 2] << 8) | (sample[pos + 3] << 16);
        // Guard against a bogus length that would overflow the offset.
        if (blockLen > size - pos - 4) {
            break;
        }
        pos += 4 + blockLen;
    }
    return size;
}
}  // namespace

SoundManager::SoundManager():tabentry_startoffset_(58), tabentry_offset_(32)
{
    volumeBeforeMute_ = -1;
    disabled_ = false;
}

SoundManager::~SoundManager() = default;

Sound *SoundManager::soundFromInGame(size_t sample)
{
    if (sample >= sounds_.size() )
        return nullptr;
    return sounds_.at(sample).get();
}

Sound *SoundManager::soundFromIntro(size_t sample)
{
    if (sample >= introSounds_.size())
        return nullptr;
    return introSounds_.at(sample).get();
}

void SoundManager::initialize(Audio* audio, bool disabled, bool doLoadIntroSounds) {
    audio_ = audio;
    disabled_ = disabled;

    LOG(Log::k_FLG_INFO, "SoundManager", "initialize", ("Loading sounds..."))

    if (disabled_) {
        FSINFO(Log::k_FLG_SND, "SoundManager", "initialize", ("Sound will be disabled\n"))
    } else {
        // Always load ingame sounds
        loadSounds(SAMPLES_GAME);
        if (doLoadIntroSounds) {
            loadSounds(SAMPLES_INTRO);
        }
    }

    audio_->setSoundVolume(g_Ctx.getSoundVolume());

    // MENU_UP and MENU_CHANGE are UI transition sounds that are too loud
    // relative to gameplay audio — reduce them to 25% of max volume.
    if (!disabled_) {
        int quietVol = audio_->getMaxVolume() / 4;
        Sound *menuUp = soundFromInGame(MENU_UP);
        if (menuUp) menuUp->setVolume(quietVol);
        Sound *menuChange = soundFromInGame(MENU_CHANGE);
        if (menuChange) menuChange->setVolume(quietVol);
    }
}

void SoundManager::loadSounds(SampleSet set)
{
    switch (set) {
    case SAMPLES_INTRO:
        {
            LOG(Log::k_FLG_SND, "SoundManager", "loadSounds", ("Loading intro sounds 1/2"))
            loadSounds("ISNDS-0.TAB", "ISNDS-0.DAT", introSounds_);

            LOG(Log::k_FLG_SND, "SoundManager", "loadSounds", ("Loading intro sounds 2/2"))
            loadSounds("ISNDS-1.TAB", "ISNDS-1.DAT", introSounds_);
        }
        break;
    case SAMPLES_GAME:
        {
            LOG(Log::k_FLG_SND, "SoundManager", "loadSounds", ("Loading game sounds 1/2"))
            loadSounds("SOUND-0.TAB", "SOUND-0.DAT", sounds_);

            LOG(Log::k_FLG_SND, "SoundManager", "loadSounds", ("Loading game sounds 2/2"))
            loadSounds("SOUND-1.TAB", "SOUND-1.DAT", sounds_);
        }
        break;
    default:
        break;
    }
}

void SoundManager::loadSounds(const std::string &tabFile, const std::string &datFile, std::vector<std::unique_ptr<Sound>> &sounds)
{
    size_t tabSize, datSize;

    uint8_t *tabDataOri = fs_utl::File::loadOriginalFile(tabFile, tabSize);
    uint8_t *soundDataOri = fs_utl::File::loadOriginalFile(datFile, datSize);

    uint8_t *tabData = tabDataOri;
    uint8_t *soundData = soundDataOri;

    tabData += tabentry_startoffset_;
    uint32_t offset = 0;

    for (int i = 0; i < int(tabSize) - tabentry_offset_;
        i += tabentry_offset_)
    {
        uint32_t soundsize = fs_utl::READ_LE_UINT32(tabData);

        // Samples with size < 144 are bogus
        if (soundsize > 144) {
            sounds.push_back(audio_->createSound());
            auto sample = new uint8_t[soundsize];
            memcpy(sample, soundData, soundsize);
            // patching wrong sample rate
            if (sounds.size() == 13)
                sample[0x1e] = 0x9c;
            else if (sounds.size() == 24)
                sample[0x1e] = 0x9c;
            else if (sounds.size() == 25)
                sample[0x1e] = 0x38;

            sounds.back()->loadSound(sample, vocLength(sample, soundsize));
            LOG(Log::k_FLG_SND, "SoundManager", "loadSounds", ("Sound loaded at offset %d", i))
            delete []sample;
        }
        soundData += soundsize;
        offset += soundsize;

        tabData += tabentry_offset_;
    }

    delete[] tabDataOri;
    delete[] soundDataOri;
}

bool SoundManager::canUseAudio() {
    return !disabled_ &&
            audio_ != nullptr &&
            audio_->isInitialized();
}

/** \brief Play a sound from in game library
 *
 * \param sample InGameSample
 * \param channel int
 * \param loops int
 * \return void
 *
 */
void SoundManager::play(size_t sample, int channel, int loops) {
    if (canUseAudio()) {
        Sound *pSound = soundFromInGame(sample);

        if (pSound) {
            // Sound is played on first available channel (value -1)
            pSound->play(channel, loops);
        }
    }
}

/** \brief Play a sound from in intro library
 *
 * \param sample sample to play
 * \param channel int
 * \param loops int
 * \return void
 *
 */
void SoundManager::playIntro(size_t sample, int channel, int loops) {
    if (canUseAudio()) {
        Sound *pSound = soundFromIntro(sample);

        if (pSound) {
            // Sound is played on first available channel (value -1)
            pSound->play(channel, loops);
        }
    }
}


/**
 *
 * \param channel channel to stop
 * \return void
 *
 */
void SoundManager::stop(int channel) {
    if (canUseAudio()) {
        audio_->stopSound(channel);
    }
}

void SoundManager::setVolume(int volume) {
    if (canUseAudio()) {
        audio_->setSoundVolume(volume);
    }
}

int SoundManager::getVolume() {
    if (canUseAudio()) {
        return audio_->getSoundVolume();
    }
    return 0;
}


/*!
 * Increase volume with the given percentage (0-100).
 * Cannot be higher the max volume.
 * @param percentage 
 * @return the new volume
 */
int SoundManager::increaseVolume(int percentage) {
    int incr = percentage * audio_->getMaxVolume() / 100;
    setVolume(getVolume() + incr);
    return getVolume();
}


/*!
 * Decrease volume with the given percentage (0-100).
 * Cannot be lower than zero
 * @param percentage 
 * @return the new volume
 */
int SoundManager::decreaseVolume(int percentage) {
    int decr = percentage * audio_->getMaxVolume() / 100;
    if (decr > getVolume()) {
        setVolume(0);
    } else {
        setVolume(getVolume() - decr);
    }
    
    return getVolume();
}

/*!
 * Turns the music on/off.
 * The method watches for the value of field volumeBeforeMute_ :
 *  - if it's value is -1 : then music volume is on. So the method
 *    saves the level into volumeBeforeMute_ and sets the volume to zero
 *  - else it means volume is mute so the methods restores the original
 *    volume level.
 */
void SoundManager::toggleSound() {
    if (canUseAudio()) {
        if (volumeBeforeMute_ == -1) {
            volumeBeforeMute_ = audio_->getSoundVolume();
            LOG(Log::k_FLG_SND, "SoundManager", "toggleSound", ("Turning sound off : %d", volumeBeforeMute_))
            audio_->setSoundVolume(0);
        } else {
            LOG(Log::k_FLG_SND, "SoundManager", "toggleSound", ("Turning sound on : %d", volumeBeforeMute_))
            audio_->setSoundVolume(volumeBeforeMute_);
            volumeBeforeMute_ = -1;
        }
    }
}
}