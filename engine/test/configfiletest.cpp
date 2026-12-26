/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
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
#include <sstream>
#include <stdexcept>
#include <string>

#include "fs-utils/io/configfile.h"

namespace fs = std::filesystem;

namespace {

//! Loads a configuration from an in-memory string.
ConfigFile parse(const std::string &content) {
    ConfigFile config;
    std::istringstream in(content);
    in >> config;
    return config;
}

}  // namespace


TEST_CASE("ConfigFile reads key/value pairs", "[configfile]") {
    ConfigFile config = parse(
        "# a comment\n"
        "  fullscreen = true  \n"
        "scale_factor=3\n"
        "\n"
        "name = New Hessen\n"
        "ratio = 0.5\n"
        "empty =\n"
        "not a pair\n");

    SECTION("typed values with defaults") {
        REQUIRE(config.read<bool>("fullscreen", false) == true);
        REQUIRE(config.read<int>("scale_factor", 0) == 3);
        REQUIRE(config.read<double>("ratio", 0.0) == 0.5);
        REQUIRE(config.read<std::string>("name", "") == "New Hessen");
        REQUIRE(config.read<std::string>("empty", "x").empty());
    }

    SECTION("missing keys fall back to the default") {
        REQUIRE(config.read<int>("absent", 42) == 42);
    }

    SECTION("missing key without a default throws") {
        REQUIRE_THROWS_AS(config.read<int>("absent"), std::out_of_range);
    }

    SECTION("readInto reports whether the key was found") {
        int value = 0;
        REQUIRE(config.readInto(value, "scale_factor"));
        REQUIRE(value == 3);

        int other = 7;
        REQUIRE_FALSE(config.readInto(other, "absent"));
        REQUIRE(other == 7);

        int withDefault = 0;
        REQUIRE_FALSE(config.readInto(withDefault, "absent", 9));
        REQUIRE(withDefault == 9);
    }

    SECTION("bool spellings") {
        ConfigFile flags = parse("a=no\nb=0\nc=none\nd=yes\ne=1\nf=\n");
        REQUIRE_FALSE(flags.read<bool>("a", true));
        REQUIRE_FALSE(flags.read<bool>("b", true));
        REQUIRE_FALSE(flags.read<bool>("c", true));
        REQUIRE(flags.read<bool>("d", false));
        REQUIRE(flags.read<bool>("e", false));
        REQUIRE_FALSE(flags.read<bool>("f", true));
    }
}


TEST_CASE("ConfigFile preserves the file when a key is written", "[configfile]") {
    ConfigFile config = parse(
        "# top comment\n"
        "fullscreen = true\n"
        "scale_factor = 1\n");

    config.add("scale_factor", 3);
    config.add("new_key", false);

    std::ostringstream out;
    out << config;
    const std::string saved = out.str();

    REQUIRE(saved.find("# top comment") != std::string::npos);

    ConfigFile reloaded = parse(saved);
    REQUIRE(reloaded.read<int>("scale_factor", 0) == 3);
    REQUIRE(reloaded.read<bool>("new_key", true) == false);
    REQUIRE(reloaded.read<bool>("fullscreen", false) == true);
}


TEST_CASE("ConfigFile loads an existing file", "[configfile]") {
    const fs::path path = fs::temp_directory_path() / "revolt_configfile_test.conf";
    {
        std::ofstream out(path);
        out << "sound_volume = 100\n";
    }

    ConfigFile config(path.string());
    REQUIRE(config.read<int>("sound_volume", 0) == 100);

    fs::remove(path);
    REQUIRE_THROWS_AS(ConfigFile((fs::temp_directory_path() / "does_not_exist.conf").string()),
                      std::runtime_error);
}
