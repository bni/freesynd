/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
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

#ifndef FILE_H
#define FILE_H

#include <string>
#include <vector>
#include <stdio.h>
#include <filesystem>

#include "fs-utils/common.h"
#include "fs-utils/io/configfile.h"

namespace fs = std::filesystem;

namespace fs_utl {

    /*!
    * Identifies the original Syndicate data set present at runtime.
    * The version is detected by matching the data files against the CRC
    * lists bundled in "ref/", so the same binary works with any release.
    */
    enum class OriginalDataVersion {
        //! No data set matched (or detection has not run yet).
        k_Unknown = 0,
        //! Syndicate original release (floppy).
        k_Floppy,
        //! Syndicate Plus.
        k_Plus,
        //! Syndicate: American Revolt.
        k_Revolt,
    };

    /*!
    * File class gives a list of convenient methods to retrieve
    * files and directories important for the application.
    */
    class File {
    public:
        //! Return the path for the user config file
        static bool getUserConfFullPath(fs::path& confFullPath);
        //! Creates (if needed) and returns the per-user config folder (~/.freesynd).
        static bool getOrCreateUserConfFolder();
        //! Sets the path to the original data files.*/
        static void setOriginalDataFolder(const std::string& path);
        //! Sets the path to our data files.*/
        static void setFreesyndDataFolder(const std::string& path);
        //! Sets the path where to save all files.*/
        static void upsertSaveDataFolder(const std::string& path);
        static void getDefaultSaveFolder(std::string& confFolderPath);

        //*************************************
        // Original files apis
        //*************************************
        static uint8_t *loadOriginalFile(const std::string& filename, size_t &filesize);
        static FILE *openOriginalFile(const std::string& filename);

        //! Detects the original data set and tests it for existence and correctness.
        static bool testOriginalData();
        //! Returns the data set detected by the last testOriginalData() call.
        static OriginalDataVersion getOriginalDataVersion() { return data_version_; }
        //! Returns a human readable name for the given data set.
        static const char *originalDataVersionLabel(OriginalDataVersion version);

        //*************************************
        // Freesynd files apis
        //*************************************
        //! Returns the full path of the given resource using the current root path.
        static std::string getFreesyndDataFullPath(const std::string& filename);

        //! Sets the filename fullpath for the given slot (from 0 to 9)
        static void getFullPathForSaveSlot(int slot, std::string &path);
        //! Returns the list of game saved names
        static void getGameSavedNames(std::vector<std::string> &files);
        static uint8_t *loadOriginalFileToMem(const std::string& filename, size_t &filesize);
        //! Returns the full path of the given original game resource using the current root path.
        static std::string getOriginalDataFullPath(const std::string& filename, bool uppercase);

    private:
        static void addSaveFilenameAtIndex(const fs::path& filename, std::vector<std::string> &files);
        //! Adds a trailing slash to the string
        static void addMissingSlash(std::string& str);
        

    private:
        /*! The path to the original game data.*/
        static fs::path dataPath_;
        /*! The path to our data files.*/
        static fs::path ourDataPath_;
        //! The path to the folder containing the user conf file
        static fs::path userConfFolderPath_;
        /*! The path to the save directory.*/
        static fs::path savePath_;
        /*! The original data set detected by testOriginalData().*/
        static OriginalDataVersion data_version_;
    };
};

#endif
