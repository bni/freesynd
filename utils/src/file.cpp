/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2011  Joey Parrish  <joey.parrish@gmail.com>
 *   Copyright (C) 2010, 2025-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-utils/io/file.h"

#include <stdio.h>
#include <stdlib.h>
#include <cctype>
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

#include "CRC.h"

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#endif

#ifdef __APPLE__
// Carbon includes an AIFF header which conflicts with fliplayer.h
// So we will redefine ChunkHeader temporarily to work around that.
#define ChunkHeader CarbonChunkHeader
#include <Carbon/Carbon.h>
#undef ChunkHeader
#endif

#include "fs-utils/io/dernc.h"
#include "fs-utils/log/log.h"
#include "fs-utils/io/portablefile.h"
#include "fs-utils/io/formatversion.h"

namespace fs_utl {

    fs::path File::dataPath_ = "./data/";
    fs::path File::ourDataPath_ = "./data/";
    fs::path File::savePath_ = ".";
    fs::path File::userConfFolderPath_ = "";
    /*! The original data set detected by the last testOriginalData() call.*/
    OriginalDataVersion File::data_version_ = OriginalDataVersion::k_Unknown;

#ifdef _WIN32
static std::string exeFolder() {
    char buf[1024];
    GetModuleFileName(NULL, buf, 1024);
    std::string tmp(buf);
    size_t pos = tmp.find_last_of('\\');
    if (pos != std::string::npos) tmp.erase(pos + 1);
    else tmp = ".";
    return tmp;
}
#endif

#ifdef __APPLE__
/*!
 * Return the path to the resources storesd in the bundle.
 * @param resourcePath The path to set
 * @return True if everything is ok.
 */
static bool getResourcePath(fs::path& resourcePath) {
    // let's check to see if we're inside an application bundle first.
    CFBundleRef main = CFBundleGetMainBundle();
    CFStringRef appid = NULL;
    if (main) appid = CFBundleGetIdentifier(main);
    if (!appid) return false;

    // we're in an app bundle.
    CFURLRef url = CFBundleCopyResourcesDirectoryURL(main);
    if (!url) {
        // this shouldn't happen.
        FSERR(Log::k_FLG_GFX, "File", "getResourcePath", ("Unable to locate resources.\n"))
        return false;
    }
    FSRef fs;
    if (!CFURLGetFSRef(url, &fs)) {
        // this shouldn't happen.
        FSERR(Log::k_FLG_GFX, "File", "getResourcePath", ("Unable to translate URL.\n"))
        return false;
    }

    char *buf = (char *)malloc(1024);
    FSRefMakePath(&fs, (UInt8 *)buf, 1024);
    CFRelease(url);

    resourcePath.assign(buf);
    free(buf);
    return true;
}
#endif


    // ------------------------------------------------------------------
    // Original Syndicate data discovery
    // ------------------------------------------------------------------

    //! Case-insensitive check for a file name inside a directory.
    static bool directoryContainsFile(const fs::path& dir, const char *lowerName) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) {
            return false;
        }
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            std::string name = entry.path().filename().string();
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c){ return std::tolower(c); });
            if (name == lowerName) {
                return true;
            }
        }
        return false;
    }

    //! Heuristic: a directory holds the original data if a known data file is present.
    static bool containsOriginalData(const fs::path& dir) {
        return directoryContainsFile(dir, "game01.dat");
    }

#ifdef _WIN32
    //! Read a string value from the registry, expanding environment variables.
    static std::string readRegString(HKEY key, const char *valueName) {
        DWORD type = 0;
        DWORD size = 0;
        if (RegQueryValueExA(key, valueName, nullptr, &type, nullptr, &size) != ERROR_SUCCESS || size == 0) {
            return {};
        }
        if (type != REG_SZ && type != REG_EXPAND_SZ) {
            return {};
        }
        std::string buffer(size, '\0');
        if (RegQueryValueExA(key, valueName, nullptr, &type,
                             reinterpret_cast<LPBYTE>(&buffer[0]), &size) != ERROR_SUCCESS) {
            return {};
        }
        while (!buffer.empty() && buffer.back() == '\0') {
            buffer.pop_back();
        }
        if (type == REG_EXPAND_SZ) {
            char expanded[1024];
            DWORD n = ExpandEnvironmentStringsA(buffer.c_str(), expanded, sizeof(expanded));
            if (n > 0 && n <= sizeof(expanded)) {
                buffer.assign(expanded, n - 1);
            }
        }
        return buffer;
    }

    //! Collect the install directories of every GOG game named "Syndicate".
    static void gogSyndicateInstallDirs(std::vector<fs::path>& out) {
        struct Root {
            HKEY hive;
            const char *subKey;
        };
        const Root roots[] = {
            { HKEY_CURRENT_USER,  "Software\\GOG.com\\Games" },
            { HKEY_LOCAL_MACHINE, "Software\\GOG.com\\Games" },
            { HKEY_LOCAL_MACHINE, "Software\\WOW6432Node\\GOG.com\\Games" },
        };
        for (const Root& root : roots) {
            HKEY gamesKey = nullptr;
            if (RegOpenKeyExA(root.hive, root.subKey, 0, KEY_READ, &gamesKey) != ERROR_SUCCESS) {
                continue;
            }
            char subName[256];
            DWORD index = 0;
            DWORD subLen = sizeof(subName);
            while (RegEnumKeyExA(gamesKey, index++, subName, &subLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                HKEY gameKey = nullptr;
                if (RegOpenKeyExA(gamesKey, subName, 0, KEY_READ, &gameKey) == ERROR_SUCCESS) {
                    std::string gameName = readRegString(gameKey, "gameName");
                    std::string installPath = readRegString(gameKey, "path");
                    std::transform(gameName.begin(), gameName.end(), gameName.begin(),
                                   [](unsigned char c){ return std::tolower(c); });
                    if (!installPath.empty() && gameName.find("syndicate") != std::string::npos) {
                        out.emplace_back(installPath);
                    }
                    RegCloseKey(gameKey);
                }
                subLen = sizeof(subName);
            }
            RegCloseKey(gamesKey);
        }
    }
#endif  // _WIN32

    //! Append platform specific candidate directories for the original data.
    static void platformOriginalDataCandidates(std::vector<fs::path>& out) {
#if defined(__APPLE__)
        const char *home = getenv("HOME");
        if (home) {
            out.emplace_back(fs::path(home) / "Library/Application Support/Syndicate/DATA");
        }
#elif defined(_WIN32)
        std::vector<fs::path> installDirs;
        gogSyndicateInstallDirs(installDirs);
        // Conventional GOG locations, in case the registry has no entry.
        installDirs.emplace_back(fs::path("C:\\GOG Games\\Syndicate"));
        const char *pf86 = getenv("ProgramFiles(x86)");
        if (pf86) {
            installDirs.emplace_back(fs::path(pf86) / "GOG Galaxy/Games/Syndicate");
        }
        const char *pf = getenv("ProgramFiles");
        if (pf) {
            installDirs.emplace_back(fs::path(pf) / "GOG Galaxy/Games/Syndicate");
        }
        for (const fs::path& dir : installDirs) {
            out.emplace_back(dir / "SYNDICAT" / "DATA");
            out.emplace_back(dir / "SYNDICAT");
            out.emplace_back(dir / "DATA");
            out.emplace_back(dir);
        }
#endif
    }

    //! Resolve the FreeSynd asset root from the platform default.
    static void resolveDefaultFreesyndDataFolder(fs::path& ourDataPath) {
#ifdef _WIN32
        // On Windows the default data is next to the executable.
        ourDataPath = exeFolder();
        ourDataPath /= "data";
#elif defined(__APPLE__)
        if (!getResourcePath(ourDataPath)) {
            FSERR(Log::k_FLG_GFX, "File", "resolveDefaultFreesyndDataFolder", ("Unable to locate app bundle resources.\n"));
        }
#else
        // Under unix it's in the data directory.
        ourDataPath = FS_DATA_DIR;
#endif
    }

    bool File::getOrCreateUserConfFolder() {
        // We need to use default path and create folder if it does not exist
        // On all platforms, we use the user's home folder.
    #ifdef _WIN32
        // on Windows, home is defined using USERPROFILE env variable
        const char *home = getenv("USERPROFILE");
    #else
        // Under unix (and Mac) it's in the user home directory
        const char *home = getenv("HOME");
    #endif

        if (!home || home[0] == '\0') {
            FSERR(Log::k_FLG_IO, "File", "getOrCreateUserConfFolder", ("Cannot determine the user home directory."));
            return false;
        }

        userConfFolderPath_ = home;
        userConfFolderPath_ /= ".freesynd";

        if (!fs::exists(userConfFolderPath_)) {
            LOG(Log::k_FLG_IO, "File", "getOrCreateUserConfFolder", ("Creating user config folder %s", userConfFolderPath_.string().c_str()));
            if (!fs::create_directories(userConfFolderPath_)) {
                FSERR(Log::k_FLG_GFX, "File", "getOrCreateUserConfFolder", ("Could not create user conf folder."));
                return false;
            }
        }

        return true;
    }

    void File::getDefaultSaveFolder(std::string& confFolderPath) {
        fs::path savepath = userConfFolderPath_ / "save";
        confFolderPath.append(savepath.string());
    }

    bool File::getUserConfFullPath(fs::path& confFullPath) {
        confFullPath = userConfFolderPath_ / "user.conf";

        // Test if file exists
        return fs::exists(confFullPath);
    }

    /*!
    * The methods returns a string composed of the root path and given file name.
    * No control is made on the result format or file existence.
    * \param filename The relative path to one of the original data files.
    * \param uppercase If true, the resulting string will uppercased.
    */
    std::string File::getOriginalDataFullPath(const std::string& filename, bool uppercase) {
        std::string second_part = filename;

        if (uppercase) {
            std::transform(second_part.begin(), second_part.end(), second_part.begin(),
                        [](unsigned char c){
                            return (std::toupper(c)); }
                    );
        } else {
            std::transform(second_part.begin(), second_part.end(), second_part.begin(),
                        [](unsigned char c){
                            return (std::tolower(c)); }
                    );
        }


        return (dataPath_ / second_part).string();
    }

    /*!
    * The methods returns a string composed of the root path and given file name.
    * No control is made on the result format or file existence.
    * \param filename The relative path to one of our data files.
    */
    std::string File::getFreesyndDataFullPath(const std::string& filename) {
        return (ourDataPath_ / filename).string();
    }

    void File::getFullPathForSaveSlot(int slot, std::string &path) {
        std::ostringstream filename;
        if (slot < 10) {
            filename << "0";
        }
        filename << slot << ".fsg";

        path.assign((savePath_ / filename.str()).string());
    }

    /*!
    * \return NULL if file cannot be read.
    */
    uint8_t *File::loadOriginalFileToMem(const std::string& filename, size_t &filesize) {
        // try lowercase, then uppercase.
        FILE *fp = fopen(getOriginalDataFullPath(filename, false).c_str(), "rb");
        if (!fp) fp = fopen(getOriginalDataFullPath(filename, true).c_str(), "rb");

        if (fp) {
            fseek(fp, 0, SEEK_END);
            long size = ftell(fp);
            if (size >= 0) {
                filesize = static_cast<size_t>(size);
                uint8_t *mem = new uint8_t[filesize + 1];
                mem[filesize] = '\0';
                fseek(fp, 0, SEEK_SET);
                size_t  n = fread(mem, 1, filesize, fp);
                if (n == 0) {
                    Error::setError(Log::k_FLG_IO, "File", "loadFileToMem", "File '{}' in path {} is empty", filename, dataPath_.string());
                    delete[] mem;
                    mem = NULL;
                }
                fclose(fp);
                return mem;
            }
        }

        // If we're here, there's a problem
        Error::setError(Log::k_FLG_IO, "File", "loadFileToMem", "Couldn't open file '{}' in path {}", filename, dataPath_.string());

        if (fp) {
            fclose(fp);
        }

        filesize = 0;
        return NULL;
    }

    FILE *File::openOriginalFile(const std::string& filename) {
        // try lowercase, then uppercase.
        FILE *fp = fopen(getOriginalDataFullPath(filename, false).c_str(), "r");
        if (!fp) fp = fopen(getOriginalDataFullPath(filename, true).c_str(), "r");
        return fp;
    }

    /*!
    * Adds a trailing slash if needed to the given string
    */
    void File::addMissingSlash(std::string& str) {
        if (str[str.length() - 1] != '/') str.push_back('/');
    }

    void File::setOriginalDataFolder(const std::string& path) {
        if (!path.empty()) {
            fs::path candidate(path);
            if (candidate.is_absolute()) {
                dataPath_ = candidate;
            } else {
                FSERR(Log::k_FLG_IO, "File", "setOriginalDataFolder",
                    ("original_data_dir must be an absolute path, ignoring: %s", path.c_str()));
                dataPath_ = ourDataPath_ / "data";
            }
        } else {
            // First try the bundled/installed layout, then platform fallbacks.
            dataPath_ = ourDataPath_ / "data";
            if (!containsOriginalData(dataPath_)) {
                std::vector<fs::path> candidates;
                platformOriginalDataCandidates(candidates);
                for (const fs::path& candidate : candidates) {
                    if (containsOriginalData(candidate)) {
                        dataPath_ = candidate;
                        break;
                    }
                }
            }
        }
        LOG(Log::k_FLG_IO, "File", "setOriginalDataFolder", ("set original data path to %s", dataPath_.string().c_str()));
    }


    /*!
    * @brief Sets the asset root to the given path, or the platform default if empty.
    * @param path an absolute path, or empty to use the platform default
    */
    void File::setFreesyndDataFolder(const std::string& path) {
        if (!path.empty()) {
            fs::path candidate(path);
            if (candidate.is_absolute()) {
                ourDataPath_ = candidate;
            } else {
                FSERR(Log::k_FLG_IO, "File", "setFreesyndDataFolder",
                    ("--data-dir must be an absolute path, ignoring: %s", path.c_str()));
                resolveDefaultFreesyndDataFolder(ourDataPath_);
            }
        } else {
            resolveDefaultFreesyndDataFolder(ourDataPath_);
        }
        LOG(Log::k_FLG_IO, "File", "setFreesyndDataFolder", ("set our data path to %s", ourDataPath_.string().c_str()));
    }

    void File::upsertSaveDataFolder(const std::string& path) {
        savePath_ = path;

        if (!fs::exists(savePath_)) {
            if (!fs::create_directories(savePath_)) {
                FSERR(Log::k_FLG_GFX, "File", "upsertSaveDataFolder", ("Could not create save folder.\n"));
            }
        }

        LOG(Log::k_FLG_IO, "File", "setSaveDataFolder", ("set save path to %s", path.c_str()));
    }

    uint8_t *File::loadOriginalFile(const std::string& filename, size_t &filesize) {
        uint8_t *data = loadOriginalFileToMem(filename, filesize);
        if (data) {
            if (rnc::isRncCompressed(data)) {    //File is RNC compressed
                rnc::RncRetCode result = rnc::unpackedLength(data, filesize );

                if (result != 0) {
                    Error::setError(Log::k_FLG_IO, "File", "loadFile", "Error reading length for file {} : {}", filename, rnc::errorString(result));
                    filesize = 0;
                } else if (filesize == 0) {
                    Error::setError(Log::k_FLG_IO, "File", "loadFile", "Read length is zero for file '{}'", filename);
                }

                uint8_t *buffer = new uint8_t[filesize + 1];
                buffer[filesize] = '\0';
                size_t realSize = 0;

                result = rnc::unpack(data, buffer, realSize);
                delete[] data;

                if (result < 0) {
                    Error::setError(Log::k_FLG_IO, "File", "loadFile", "Error loading file '{}': {}", filename, rnc::errorString(result));
                    filesize = 0;
                    delete[] buffer;
                }

                if (realSize != filesize) {
                    Error::setError(Log::k_FLG_IO, "File", "loadFile", "Uncompressed size mismatch for file '{}'", filename);
                    filesize = 0;
                    delete[] buffer;
                }

                return buffer;
            }
        }
        return data;
    }

    /** \brief
     *
     * \param filename const std::string&
     * \param files std::vector<std::string>&
     * \return void
     *
     */
    void File::addSaveFilenameAtIndex(const fs::path& filename, std::vector<std::string> &files) {

        if (filename.extension().compare(".fsg") == 0) {
            std::istringstream iss( filename.stem().string() );
            size_t index;
            iss >> index;
            if (index < 10) {
                fs_utl::PortableFile infile;
                infile.open_to_read(filename.string().c_str());

                if (infile) {
                    // FIXME: detect original game saves
                    // Read version first
                    unsigned char vMaj = infile.read8();
                    unsigned char vMin = infile.read8();
                    fs_utl::FormatVersion v(vMaj, vMin);
                    // Read slot name
                    if (v == 0x0100) {
                        files[index] = infile.read_string(25, true);
                    } else {
                        files[index] = infile.read_string(31, true);
                    }
                }
            }
        }
    }

    /*!
    * Returns the list of names to display in load/save menu.
    * \param files
    */
    void File::getGameSavedNames(std::vector<std::string> &files) {
        for (const auto & entry : fs::directory_iterator(savePath_)) {
            addSaveFilenameAtIndex(entry.path(), files);
        }
    }

    // ------------------------------------------------------------------
    // Runtime detection and verification of the original data set
    // ------------------------------------------------------------------

    //! A single "filename crc32" entry from a .crc list.
    struct CrcEntry {
        std::string name;
        uint32_t crc32;
    };

    //! Maps a bundled CRC list to the data set it describes.
    struct CrcListInfo {
        const char *file;                   //!< file name under ref/
        OriginalDataVersion version;
        const char *label;
    };

    //! Every original data set FreeSynd knows how to verify.
    static const CrcListInfo kOriginalDataCrcLists[] = {
        { "data_floppy.crc", OriginalDataVersion::k_Floppy, "Syndicate" },
        { "data_plus.crc",   OriginalDataVersion::k_Plus,   "Syndicate Plus" },
        { "data_revolt.crc", OriginalDataVersion::k_Revolt, "Syndicate: American Revolt" },
    };

    //! Result of checking a data directory against one CRC list.
    struct CrcVerifyResult {
        size_t total = 0;
        size_t missing = 0;
        size_t mismatched = 0;
        //! Names of the failing files (capped) to build a diagnostic.
        std::vector<std::string> failures;

        bool passed() const { return total > 0 && missing == 0 && mismatched == 0; }
    };

    //! Parses a ".crc" list (one "<file> <crc32 hex>" entry per line).
    static bool readCrcList(const std::string &path, std::vector<CrcEntry> &entries) {
        std::ifstream in(path.c_str());
        if (in.fail()) {
            return false;
        }

        entries.clear();
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty() || line[0] == '#' || line[0] == ';') {
                continue;
            }

            std::string::size_type pos = line.find(' ');
            if (pos == std::string::npos) {
                continue;
            }

            CrcEntry entry;
            entry.name = line.substr(0, pos);
            try {
                entry.crc32 = static_cast<uint32_t>(std::stoul(line.substr(pos + 1), nullptr, 16));
            } catch (...) {
                continue;
            }
            entries.push_back(entry);
        }
        return true;
    }

    /*!
    * Checks every entry of a parsed CRC list against the original data.
    * \param entries The parsed CRC list.
    * \return Counts of missing/mismatching files plus a few failed names.
    */
    static CrcVerifyResult verifyCrcList(const std::vector<CrcEntry> &entries) {
        CrcVerifyResult result;
        result.total = entries.size();

        for (const CrcEntry &entry : entries) {
            size_t size = 0;
            uint8_t *data = File::loadOriginalFileToMem(entry.name, size);

            if (!data) {
                ++result.missing;
                if (result.failures.size() < 20) {
                    result.failures.push_back(entry.name + " (not found)");
                }
                continue;
            }

            if (entry.crc32 != CRC::Calculate(data, size, CRC::CRC_32())) {
                ++result.mismatched;
                if (result.failures.size() < 20) {
                    result.failures.push_back(entry.name + " (bad CRC)");
                }
            }
            delete[] data;
        }
        return result;
    }

    const char *File::originalDataVersionLabel(OriginalDataVersion version) {
        switch (version) {
            case OriginalDataVersion::k_Floppy: return "Syndicate";
            case OriginalDataVersion::k_Plus:   return "Syndicate Plus";
            case OriginalDataVersion::k_Revolt: return "Syndicate: American Revolt";
            case OriginalDataVersion::k_Unknown:
            default: return "Unknown";
        }
    }

    /*!
    * Detects which original data set is present by comparing the data files
    * against every bundled CRC list, then verifies the matching list.
    * A list is accepted only if all its files exist and their CRC32 match.
    * When several lists match (one can be a subset of another), the most
    * complete one wins.
    */
    bool File::testOriginalData() {
        FSINFO(Log::k_FLG_IO, "File", "testOriginalData", ("Detecting original Syndicate data..."))

        data_version_ = OriginalDataVersion::k_Unknown;

        struct Candidate {
            OriginalDataVersion version;
            std::string label;
            size_t count;
            CrcVerifyResult result;
        };
        std::vector<Candidate> candidates;

        for (const CrcListInfo &info : kOriginalDataCrcLists) {
            std::vector<CrcEntry> entries;
            std::string crcflname = File::getFreesyndDataFullPath(std::string("ref/") + info.file);
            if (!readCrcList(crcflname, entries) || entries.empty()) {
                continue;
            }

            Candidate candidate;
            candidate.version = info.version;
            candidate.label = info.label;
            candidate.count = entries.size();
            candidate.result = verifyCrcList(entries);
            candidates.push_back(candidate);
        }

        // Custom original data may ship its own checksum list.
        {
            std::vector<CrcEntry> entries;
            if (readCrcList(File::getFreesyndDataFullPath("ref/original_data.crc"), entries) && !entries.empty()) {
                Candidate candidate;
                candidate.version = OriginalDataVersion::k_Unknown;
                candidate.label = "Custom data (original_data.crc)";
                candidate.count = entries.size();
                candidate.result = verifyCrcList(entries);
                candidates.push_back(candidate);
            }
        }

        if (candidates.empty()) {
            FSERR(Log::k_FLG_IO, "File", "testOriginalData",
                ("Checksums file for original data is not found. Look at INSTALL/README file for possible solutions."))
            return false;
        }

        const Candidate *best = nullptr;
        for (const Candidate &candidate : candidates) {
            if (candidate.result.passed() && (best == nullptr || candidate.count > best->count)) {
                best = &candidate;
            }
        }

        if (best != nullptr) {
            data_version_ = best->version;
            FSINFO(Log::k_FLG_IO, "File", "testOriginalData",
                ("Original data detected: %s. CRC32 for data is correct.", best->label.c_str()))
            return true;
        }

        FSERR(Log::k_FLG_IO, "File", "testOriginalData",
            ("No supported original Syndicate data set matched.\nLook at INSTALL/README file for possible solutions."))
        for (const Candidate &candidate : candidates) {
            FSERR(Log::k_FLG_IO, "File", "testOriginalData",
                ("  %s: %zu missing, %zu with bad CRC (of %zu entries)",
                 candidate.label.c_str(), candidate.result.missing,
                 candidate.result.mismatched, candidate.count))
            for (const std::string &failure : candidate.result.failures) {
                FSERR(Log::k_FLG_IO, "File", "testOriginalData", ("    %s", failure.c_str()))
            }
        }
        return false;
    }

};