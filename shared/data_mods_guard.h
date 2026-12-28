#pragma once
// data_mods_guard.h - [mods] merge_guard: another mod's data that stopped the game at its last start is left out of the next one.
//
// Why (crash reports 548, 551, 552, one player, 2026-12-26/28): D2RMM's tables had the same row twice; D2RLoader stops the game on that
// ("Cannot load Missiles: row 737 repeats ID 736") seconds after its start. Settings merged the same tables in again at every START, so some
// fifteen starts, a new D2R VR and a clean D2RLoader all ended alike - nothing told the player that it was his own mods.
//
// So: D2RLoader's log of the last start says how it ended. A step that reads a mod's data (sound tables, string tables, data tables) begun and
// not ended, with an error of that data named after it, is a stop by the data. A step not ended WITHOUT such an error is another crash (four of the
// players' logs of December 2026): nobody's mod is blamed. What was merged then is left out until its data changes (D2RMM built again), and is
// then tried again; data in D2R VR's mod that no record names (left by a mod that is gone) is moved to data_mods_left. Each log is judged once.
// What is remembered: mods\D2R-VR\data_mods_blocked.txt - of mods that are still in the game's mods folder only.
//
// Strings and the state file here; Sync (data_mods.h) moves the files. Tested by tools/data_mods_test.cpp.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace datamods {

constexpr const wchar_t* kBlocked = L"data_mods_blocked.txt";
constexpr const char* kBlockedHead = "d2r_vr data mods blocked 1";

struct StartStop {
    bool stopped = false;   // the last start ended while reading a mod's data, with an error of that data
    std::string step;       // "gameplay data tables"
    std::string reason;     // D2RLoader's own words
};

namespace guard {

// The line at `at` (from there to its end), without what is only the log's frame
inline std::string Rest(const std::string& t, size_t at) {
    size_t e = t.find_first_of("\r\n", at);
    if (e == std::string::npos) e = t.size();
    while (e > at && (t[e - 1] == ' ' || t[e - 1] == '|' || t[e - 1] == '.')) --e;
    return t.substr(at, e - at);
}

// The mod that start ran: the "name" line under "Active mod:" ("" = not said)
inline std::string ActiveMod(const std::string& log) {
    const size_t a = log.find("Active mod:");
    if (a == std::string::npos) return "";
    size_t b = log.find('\n', a);
    if (b == std::string::npos) return "";
    const std::string line = Rest(log, b + 1);
    if (line.find(" name ") == std::string::npos) return "";
    const size_t s = line.find_last_of(' ');
    return s == std::string::npos ? "" : line.substr(s + 1);
}

}   // namespace guard

inline StartStop ReadStart(const std::string& log, const std::string& ourMod) {
    StartStop r;
    if (guard::ActiveMod(log) != ourMod) return r;   // another mod's start (or a log that does not say): not ours to judge
    static constexpr const char* kSteps[3][2] = {{"Loading sound data tables", "Sound data tables loaded"},
                                                {"Loading string tables", "String tables loaded"},
                                                {"Loading gameplay data tables", "Gameplay data tables loaded"}};
    for (const auto& s : kSteps) {
        const size_t at = log.find(s[0]);
        if (at == std::string::npos || log.find(s[1], at) != std::string::npos) continue;
        // the error of the data, the plainest first
        for (const char* mark : {"Cannot load ", ": expected a JSON", "Message : BC_", "initialization failed"}) {
            const size_t e = log.find(mark, at);
            if (e == std::string::npos) continue;
            size_t from = e;
            if (mark[0] == ':' || mark[0] == 'i') {   // the words before it belong to it: from the line's "[ERROR]" on
                const size_t line = log.rfind('\n', e), tag = log.rfind("[ERROR]", e);
                if (tag != std::string::npos && (line == std::string::npos || tag > line)) from = log.find_first_not_of(' ', tag + 7);
            } else if (mark[0] == 'M') {
                from = e + 10;
            }
            r.stopped = true;
            r.step = s[0] + 8;
            r.reason = guard::Rest(log, from);
            return r;
        }
    }
    return r;
}

struct Block {
    std::string sig;      // the mod's data as it was then (its content)
    std::string reason;
};

struct Blocks {
    std::map<std::string, Block> mods;   // by the mod's name, lower case, UTF-8
    uint64_t judged = 0;                 // the write time of the log judged last
};

inline Blocks ParseBlocks(const std::string& text) {
    Blocks b;
    size_t at = 0;
    bool head = false;
    while (at < text.size()) {
        size_t e = text.find('\n', at);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(at, e - at);
        at = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!head) {
            if (line != kBlockedHead) return b;
            head = true;
            continue;
        }
        std::vector<std::string> f;
        for (size_t p = 0;;) {
            const size_t t = line.find('\t', p);
            f.push_back(line.substr(p, t == std::string::npos ? std::string::npos : t - p));
            if (t == std::string::npos) break;
            p = t + 1;
        }
        if (f.size() == 2 && f[0] == "judged") b.judged = strtoull(f[1].c_str(), nullptr, 10);
        else if (f.size() == 4 && f[0] == "blocked" && !f[1].empty()) b.mods[f[1]] = Block{f[2], f[3]};
    }
    return b;
}
inline std::string BlocksText(const Blocks& b) {
    std::string t = std::string(kBlockedHead) + "\r\njudged\t" + std::to_string(b.judged) + "\r\n";
    for (const auto& [name, k] : b.mods) {
        std::string why = k.reason;
        for (char& c : why) if (c == '\t' || c == '\r' || c == '\n') c = ' ';
        t += "blocked\t" + name + "\t" + k.sig + "\t" + why + "\r\n";
    }
    return t;
}

// FNV-1a, 64 bits, run on over several pieces
inline uint64_t Fnv(uint64_t h, const std::string& s) {
    for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    return (h ^ 0xFF) * 1099511628211ull;   // (an end mark: "ab" + "c" is not "a" + "bc")
}

}   // namespace datamods
