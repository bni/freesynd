/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "sdlmixersound.h"

#include <algorithm>

#include "fs-utils/log/log.h"
#include "sdlmixeraudio.h"

namespace fs_eng {

/*!
 * Class constructor. Initialize date with NULL.
 */
SdlMixerSound::SdlMixerSound(SdlMixerAudio *pMixerAudio)
    : pMixerAudio_(pMixerAudio), pAudioData_(nullptr), volume_(SdlMixerAudio::kMaxVolume)
{
}

/*!
 * Class destructor. free the sound data if it
 * was allocated.
 */
SdlMixerSound::~SdlMixerSound()
{
    if (pAudioData_) {
        MIX_DestroyAudio(pAudioData_);
    }
}

/*!
 * Plays the sound a number of times.
 * The method checks if the sound system has been initialized before
 * playing the sound.
 * \param loops The number of times the sound is played. Value of -1
 * plays the sound indefinitly until the sound is stopped.
 * \param channel
 */
void SdlMixerSound::play(int channel, int loops) const
{
    if (pMixerAudio_ != nullptr) {
        pMixerAudio_->playAudio(pAudioData_, channel, loops, volume_);
    }
}

/*!
 * Stops the sound from playing.
 * \param channel
 */
void SdlMixerSound::stop(int channel) const
{
    if (pMixerAudio_ != nullptr) {
        pMixerAudio_->stopSound(channel);
    }
}

/*!
 * Each sample has its own volume wich is taken into account
 * on the mixing phase. This method sets the volume of this
 * sample.
 * \param A value between 0 and maximum volume.
 * \return true if the volume has been correctly set.
 */
bool SdlMixerSound::setVolume(int volume)
{
    volume_ = std::clamp(volume, 0, SdlMixerAudio::kMaxVolume);
    return true;
}

/*!
 * Loads the sample from the given data.
 * \param soundData Data as loaded from original resource
 * \param size The size of the input data
 */
bool SdlMixerSound::loadSound(uint8_t *soundData, uint32_t size)
{
    if (pMixerAudio_ == nullptr) {
        FSERR(Log::k_FLG_SND, "SdlMixerSound", "loadSound", ("The sound system is not available"));
        return false;
    }

    MIX_Audio *pNewAudio = pMixerAudio_->loadAudio(soundData, size);
    if (!pNewAudio) {
        FSERR(Log::k_FLG_SND, "SdlMixerSound", "loadSound", ("Failed loading sound from memory buffer: %s", SDL_GetError()));
        return false;
    }

    if (pAudioData_ != nullptr) {
        MIX_DestroyAudio(pAudioData_);
    }
    pAudioData_ = pNewAudio;
    return true;
}
}
