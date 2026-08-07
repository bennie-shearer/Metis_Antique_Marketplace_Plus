#include "pson.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <vector>

namespace metis::antique {

bool Pson::load(const std::string& path) {
    path_ = path;
    std::ifstream f(path);
    if (!f.is_open()) return false;
    std::string line, section;
    while (std::getline(f, line)) {
        // Strip comments: only treat # as comment when outside quoted strings
        {
            bool in_quote = false;
            std::string stripped;
            for (size_t i = 0; i < line.size(); ++i) {
                char c = line[i];
                if (c == '"') { in_quote = !in_quote; stripped += c; }
                else if (c == '#' && !in_quote) { break; }
                else { stripped += c; }
            }
            line = stripped;
        }
        // trim
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        if (line.empty()) continue;
        if (line.back() == '{') {
            section = line.substr(0, line.find_first_of(" \t{"));
        } else if (line == "}") {
            section.clear();
        } else {
            auto eq = line.find('=');
            if (eq == std::string::npos || section.empty()) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            k.erase(k.find_last_not_of(" \t") + 1);
            v.erase(0, v.find_first_not_of(" \t\""));
            v.erase(v.find_last_not_of(" \t\"") + 1);
            data_[section][k] = v;
        }
    }
    return true;
}

void Pson::set(const std::string& sec, const std::string& key,
               const std::string& value) {
    data_[sec][key] = value;
}

// save() rewrites the in-memory data_ back to path_.
// Preserves comments and unknown keys from the original file by doing
// a line-by-line rewrite: for each "key = value" line in the current
// section, replace the value with the in-memory value; lines that are
// not in data_ (comments, unknown keys) are kept verbatim.
bool Pson::save() {
    if (path_.empty()) return false;
    // Read original file for comment/formatting preservation
    std::ifstream in(path_);
    if (!in.is_open()) return false;
    std::vector<std::string> orig;
    std::string line;
    while (std::getline(in, line)) orig.push_back(line);
    in.close();

    // Build a copy of data_ to track which keys we've written
    auto remaining = data_;

    std::ofstream out(path_);
    if (!out.is_open()) return false;

    std::string cur_section;
    for (auto& l : orig) {
        // Detect section header
        std::string trimmed = l;
        trimmed.erase(0, trimmed.find_first_not_of(" \t"));
        if (!trimmed.empty() && trimmed.back() == '{') {
            cur_section = trimmed.substr(0, trimmed.size() - 1);
            cur_section.erase(cur_section.find_last_not_of(" \t") + 1);
            out << l << "\n";
            continue;
        }
        if (trimmed == "}") {
            // Write any new keys that weren't in the original file
            if (!cur_section.empty() && remaining.count(cur_section)) {
                for (auto& [k, v] : remaining[cur_section]) {
                    out << "    " << k << " = \"" << v << "\"\n";
                }
                remaining.erase(cur_section);
            }
            cur_section.clear();
            out << l << "\n";
            continue;
        }
        // Check if this is a key = value line in the current section
        auto eq = l.find('=');
        if (!cur_section.empty() && eq != std::string::npos) {
            std::string key_part = l.substr(0, eq);
            // Strip leading/trailing whitespace from key
            auto ks = key_part.find_first_not_of(" \t");
            auto ke = key_part.find_last_not_of(" \t");
            if (ks != std::string::npos) {
                std::string k = key_part.substr(ks, ke - ks + 1);
                // Only replace if this key is in our data
                if (remaining.count(cur_section) && remaining[cur_section].count(k)) {
                    // Preserve leading whitespace + key, replace value
                    std::string indent = l.substr(0, ks);
                    // Preserve inline comment if present after the original value
                    std::string rest = l.substr(eq + 1);
                    auto hash = rest.find('#');
                    std::string comment = (hash != std::string::npos)
                        ? "  " + rest.substr(hash) : "";
                    out << indent << k
                        << std::string(ke - ks > k.size() - 1
                            ? key_part.size() - ks - k.size() : 1, ' ')
                        << "= \"" << remaining[cur_section][k] << "\""
                        << comment << "\n";
                    remaining[cur_section].erase(k);
                    if (remaining[cur_section].empty()) remaining.erase(cur_section);
                    continue;
                }
            }
        }
        out << l << "\n";
    }
    return true;
}

std::string Pson::get(const std::string& sec, const std::string& key,
                      const std::string& def) const {
    auto si = data_.find(sec);
    if (si == data_.end()) return def;
    auto ki = si->second.find(key);
    return ki == si->second.end() ? def : ki->second;
}

int Pson::get_int(const std::string& sec, const std::string& key, int def) const {
    auto v = get(sec, key, "");
    if (v.empty()) return def;
    try { return std::stoi(v); } catch (...) { return def; }
}

bool Pson::get_bool(const std::string& sec, const std::string& key, bool def) const {
    auto v = get(sec, key, "");
    if (v == "true" || v == "1" || v == "yes") return true;
    if (v == "false" || v == "0" || v == "no") return false;
    return def;
}

double Pson::get_double(const std::string& sec, const std::string& key, double def) const {
    auto v = get(sec, key, "");
    if (v.empty()) return def;
    try { return std::stod(v); } catch (...) { return def; }
}

} // namespace metis::antique
