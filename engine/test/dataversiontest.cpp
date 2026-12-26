/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  Benoit Blancard <benblan@users.sourceforge.net>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include "fs-utils/io/file.h"

namespace fs = std::filesystem;

namespace {

//! CRC-32 (IEEE) of the string "hello" as produced by CRC::CRC_32().
constexpr const char *kHelloCrc = "3610a686";

//! Creates a clean staging directory for a detection test.
fs::path prepareRoot(const std::string &name) {
    fs::path root = fs::temp_directory_path() / ("freesynd_dataversion_" + name);
    fs::remove_all(root);
    fs::create_directories(root / "our" / "ref");
    fs::create_directories(root / "data");
    return root;
}

void writeFile(const fs::path &path, const std::string &content) {
    std::ofstream out(path);
    out << content;
}

}  // namespace

TEST_CASE("Original data detection picks the floppy list", "[dataversion]") {
    fs::path root = prepareRoot("floppy");
    writeFile(root / "data" / "hello.dat", "hello");
    writeFile(root / "our" / "ref" / "data_floppy.crc",
              std::string("hello.dat ") + kHelloCrc + "\n");
    // These lists do not match the data directory.
    writeFile(root / "our" / "ref" / "data_plus.crc", "hello.dat 00000000\n");
    writeFile(root / "our" / "ref" / "data_revolt.crc", "missing.dat 00000000\n");

    fs_utl::File::setFreesyndDataFolder((root / "our").string());
    fs_utl::File::setOriginalDataFolder((root / "data").string());

    CHECK(fs_utl::File::testOriginalData());
    CHECK(fs_utl::File::getOriginalDataVersion() == fs_utl::OriginalDataVersion::k_Floppy);
    CHECK(std::string(fs_utl::File::originalDataVersionLabel(
              fs_utl::File::getOriginalDataVersion())) == "Syndicate");

    fs::remove_all(root);
}

TEST_CASE("Original data detection fails on corrupt data", "[dataversion]") {
    fs::path root = prepareRoot("corrupt");
    writeFile(root / "data" / "hello.dat", "not hello");
    writeFile(root / "our" / "ref" / "data_floppy.crc",
              std::string("hello.dat ") + kHelloCrc + "\n");

    fs_utl::File::setFreesyndDataFolder((root / "our").string());
    fs_utl::File::setOriginalDataFolder((root / "data").string());

    CHECK_FALSE(fs_utl::File::testOriginalData());
    CHECK(fs_utl::File::getOriginalDataVersion() == fs_utl::OriginalDataVersion::k_Unknown);

    fs::remove_all(root);
}
