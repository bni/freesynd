/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2013, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-engine/appcontext.h"

#include <locale>
#include <format>

#include "fs-utils/io/file.h"
#include "fs-utils/log/log.h"
#include "fs-engine/system/system.h"

namespace fs_eng {

AppContext::AppContext() {
    fullscreen_ = false;
    playIntro_ = true;
    language_ = NULL;
    soundVolume_ = 0;
    scaleFactor_ = 0;
}

AppContext::~AppContext() {
    if (language_) {
        delete language_;
        language_ = NULL;
    }
}

/*!
 * Reads the user configuration and sets up the data and save folders.
 * @param dataDir Optional absolute path overriding the FreeSynd asset root (from --data-dir).
 * @throw InitializationFailedException if any problem during reading config file
 */
void AppContext::readConfiguration(const std::string& dataDir) {
    // Resolve the FreeSynd asset root first: the original data default and the
    // language file are relative to it.
    fs_utl::File::setFreesyndDataFolder(dataDir);

    readOrCreateUserConf();
}

/** \brief
 * Reads (or creates) the per-user configuration file and applies its values.
 * @throw InitializationFailedException if any problem during reading config file
 */
void AppContext::readOrCreateUserConf() {
    if (!fs_utl::File::getOrCreateUserConfFolder()) {
        throw InitializationFailedException("Failed to create or read the user configuration folder");
    }

    fs::path userConfFullpath;
    bool confExist = fs_utl::File::getUserConfFullPath(userConfFullpath);

    if (confExist) {
        // Load file
        FSINFO(Log::k_FLG_IO, "AppContext", "readOrCreateUserConf", ("Reading user configuration from existing file: %s", userConfFullpath.c_str()));
        std::ifstream in( userConfFullpath );

        if( !in ) {
            throw InitializationFailedException("Failed to read user configuration");
        }

        in >> userConf_;
    }

    // Fullscreen is default in this fork
    fullscreen_ = userConf_.read("fullscreen", true);
    playIntro_ = userConf_.read("play_intro", true);
    test_files_ = userConf_.read("test_data", true);
    soundVolume_ = userConf_.read("sound_volume", 100);
    scaleFactor_ = userConf_.read("scale_factor", 0);
    const int languageID = userConf_.read("language", 0);

    std::string originalDataDir;
    userConf_.readInto(originalDataDir, "original_data_dir", std::string());
    fs_utl::File::setOriginalDataFolder(originalDataDir);

    // Saved games always live in the per-user config folder.
    std::string saveDataDir;
    fs_utl::File::getDefaultSaveFolder(saveDataDir);
    fs_utl::File::upsertSaveDataFolder(saveDataDir);

    userConfPath_ = userConfFullpath;

    if (!confExist) {
        FSINFO(Log::k_FLG_IO, "AppContext", "readOrCreateUserConf", ("Initializing user configuration file in %s\n", userConfFullpath.string().c_str()));
        userConf_.add("original_data_dir", std::string());
        userConf_.add("fullscreen", fullscreen_);
        userConf_.add("play_intro", playIntro_);
        userConf_.add("test_data", test_files_);
        userConf_.add("language", languageID);
        userConf_.add("sound_volume", soundVolume_);
        userConf_.add("scale_factor", scaleFactor_);

        if (!saveUserConf()) {
            throw InitializationFailedException(std::format("Failed to write user configuration file: {}", userConfFullpath.string()));
        }
    }

    readLanguage(languageID);
}

bool AppContext::saveUserConf() {
    try {
        std::ofstream file(userConfPath_.c_str(), std::ios::out | std::ios::trunc);
        if (file) {
            file << userConf_;
            file.close();
        } else {
            FSERR(Log::k_FLG_IO, "AppContext", "saveUserConf", ("Cannot write user configuration to file %s", userConfPath_.string().c_str()))
            return false;
        }
        return true;
    } catch (...) {
        FSERR(Log::k_FLG_IO, "AppContext", "saveUserConf", ("Error while writing user configuration to file"))
        return false;
    }
}

/*!
 * Loads the right language file based on the given language id.
 * If id is 0, then look in the CTYPE category of the system Locale,
 * to find the language. By default, the language is English.
 * @param languageId const int
 * @throw InitializationFailedException if any problem during reading language file
 *
 */
void AppContext::readLanguage(const int languageId) {
    std::string filename;
        
    switch (languageId) {
    case 1:
        curr_language_ = fs_eng::FRENCH;
        break;
    case 2:
        curr_language_ = fs_eng::ITALIAN;
        break;
    case 3:
        curr_language_ = fs_eng::GERMAN;
        break;
    case 4:
        curr_language_ = fs_eng::ENGLISH;
        break;
    default: // In this case, we use the OS locale to define the language
        curr_language_ = g_System.getLanguageFromSystem();
        break;
    }

    switch (curr_language_) {
        case fs_eng::FRENCH:
            filename = "lang/french.lng";
            break;
        case fs_eng::ITALIAN:
            filename = "lang/italian.lng";
            break;
        case fs_eng::GERMAN:
            filename = "lang/german.lng";
            break;
        default:
            filename = "lang/english.lng";
            break;
    }

    try {
        language_ = new ConfigFile(fs_utl::File::getFreesyndDataFullPath(filename));
    } catch (...) {
        language_ = NULL;
        throw InitializationFailedException(std::format("Unable to load language file : {}", filename));
    }
}

std::string AppContext::getMessage(const std::string & id) {
    std::string msg;
    getMessage(id, msg);
    return msg;
}

void AppContext::getMessage(const std::string & id, std::string & msg) {
    if (!language_ || !language_->readInto(msg, id)) {
        msg = "?";
    }
}

/*!
 * Set the play intro parameter in the config file.
 * \param files
 */
void AppContext::updateIntroFlag() {
    LOG(Log::k_FLG_IO, "AppContext", "updateIntroFlag", ("Setting play_intro to false in %s", userConfPath_.string().c_str()))
    userConf_.add("play_intro", false);
    saveUserConf();
}

void AppContext::deactivateTestFlag() {
    LOG(Log::k_FLG_IO, "AppContext", "deactivateTestFlag", ("Setting test_data to false in %s", userConfPath_.string().c_str()))
    userConf_.add("test_data", false);
    saveUserConf();
}

/*!
 * Update the sound_volume parameter in the config file 
 * @param volume new volume. Must greater or equal zero
 */
void AppContext::updateSoundVolume(int volume) {
    if (volume < 0) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateSoundVolume", ("Updating sound volume to %d in %s", volume, userConfPath_.string().c_str()))
    userConf_.add("sound_volume", volume);
    saveUserConf();
}

}
