#include "fs-utils/io/configfile.h"

#include <fstream>
#include <istream>
#include <ostream>
#include <utility>

ConfigFile::ConfigFile() = default;

ConfigFile::ConfigFile(const std::string &filename) {
    std::ifstream in(filename);
    if (!in) {
        throw std::runtime_error("ConfigFile: cannot open " + filename);
    }
    parse(in);
}

bool ConfigFile::keyExists(const std::string &key) const {
    return values_.find(key) != values_.end();
}

void ConfigFile::remove(const std::string &key) {
    auto it = values_.find(key);
    if (it == values_.end()) {
        return;
    }
    auto lineIt = lineIndex_.find(key);
    if (lineIt != lineIndex_.end() && lineIt->second < lines_.size()) {
        lines_[lineIt->second].clear();
        lineIndex_.erase(lineIt);
    }
    values_.erase(it);
}

std::string ConfigFile::trim(const std::string &text) {
    std::string::size_type begin = 0;
    std::string::size_type end = text.size();
    auto isSpace = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
    };
    while (begin < end && isSpace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin && isSpace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

void ConfigFile::parse(std::istream &in) {
    lines_.clear();
    values_.clear();
    lineIndex_.clear();

    std::string line;
    while (std::getline(in, line)) {
        const std::size_t index = lines_.size();
        lines_.push_back(line);

        // Drop the line terminator that getline keeps on CRLF input.
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        // A comment runs from '#' to the end of the line.
        const std::size_t comment = line.find('#');
        if (comment != std::string::npos) {
            line.erase(comment);
        }
        // Split on the first '='; a line without one is not a key/value pair.
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, equals));
        if (key.empty()) {
            continue;
        }
        values_[key] = trim(line.substr(equals + 1));
        lineIndex_[key] = index;
    }
}

void ConfigFile::setValue(const std::string &key, const std::string &value) {
    if (key.empty()) {
        return;
    }
    const std::string trimmed = trim(value);
    values_[key] = trimmed;

    auto it = lineIndex_.find(key);
    if (it != lineIndex_.end() && it->second < lines_.size()) {
        lines_[it->second] = key + " = " + trimmed;
        return;
    }
    lineIndex_[key] = lines_.size();
    lines_.push_back(key + " = " + trimmed);
}

std::ostream &operator<<(std::ostream &os, const ConfigFile &config) {
    for (const std::string &line : config.lines_) {
        os << line << '\n';
    }
    return os;
}

std::istream &operator>>(std::istream &is, ConfigFile &config) {
    config.parse(is);
    return is;
}
