#pragma once
// Decodes a (sliced) ITCH file into a flat, time-ordered vector of events so
// that many simulated agents can be replayed over the same day cheaply.
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
#include "feed/itch_types.h"

namespace sim {

struct Event {
    uint64_t ts = 0;      // ns since midnight
    uint64_t ref = 0;     // order reference (old reference for 'U')
    uint64_t ref2 = 0;    // new reference for 'U'
    uint32_t shares = 0;  // for 'U': new shares
    uint32_t price = 0;   // 1/10000 dollars; for 'E' left 0
    char type = 0;        // A F D U E C X P Q H S
    char side = 0;        // A/F only
    char flag = 0;        // C: printable; Q: cross type; H: trading state; S: event code
};

inline std::vector<Event> load_events(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) throw std::runtime_error("cannot open " + path);
    std::vector<Event> out;
    uint8_t len2[2];
    std::vector<uint8_t> buf(65536);
    const uint8_t* m = buf.data();
    while (fread(len2, 1, 2, f) == 2) {
        const uint16_t len = read_u16(len2);
        if (fread(buf.data(), 1, len, f) != len) { fclose(f); throw std::runtime_error("truncated " + path); }
        if (len < 11) continue;
        Event e;
        e.type = char(m[0]);
        e.ts = read_u48(m + 5);
        auto need = [&](int n) { if (len < n) { fclose(f); throw std::runtime_error("short message in " + path); } };
        switch (e.type) {
            case 'A': case 'F':
                need(36); e.ref = read_u64(m + 11); e.side = char(m[19]);
                e.shares = read_u32(m + 20); e.price = read_u32(m + 32); break;
            case 'D': need(19); e.ref = read_u64(m + 11); break;
            case 'X': case 'E': need(23); e.ref = read_u64(m + 11); e.shares = read_u32(m + 19); break;
            case 'C': need(36); e.ref = read_u64(m + 11); e.shares = read_u32(m + 19);
                e.flag = char(m[31]); e.price = read_u32(m + 32); break;
            case 'U': need(35); e.ref = read_u64(m + 11); e.ref2 = read_u64(m + 19);
                e.shares = read_u32(m + 27); e.price = read_u32(m + 31); break;
            case 'P': need(36); e.shares = read_u32(m + 20); e.price = read_u32(m + 32); break;
            case 'Q': { need(40); uint64_t s = read_u64(m + 11);
                e.shares = s > 0xffffffffULL ? 0xffffffffU : uint32_t(s);
                e.price = read_u32(m + 27); e.flag = char(m[39]); break; }
            case 'H': need(20); e.flag = char(m[19]); break;
            case 'S': need(12); e.flag = char(m[11]); break;
            default: continue;
        }
        out.push_back(e);
    }
    fclose(f);
    return out;
}

}  // namespace sim
