// itch_slice: one pass over a raw ITCH 5.0 day, writing one small, still-valid
// ITCH file per ticker.
//
//   gunzip -c DAY.gz | itch_slice - <out_prefix> AAPL AMZN ...
//   itch_slice DAY.NASDAQ_ITCH50     <out_prefix> AAPL AMZN ...
//
// Each output holds, byte for byte and in original order, every message whose
// stock_locate is the ticker's (all types, including R, H, Q, P) plus the
// market-wide 'S' system events. So the existing parser reads a slice exactly
// as it reads the full file. The input is opened read-only. A JSON summary with
// whole-file frame counts goes to stdout.
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static uint16_t be16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: %s <itch_file|-> <out_prefix> <TICKER>...\n", argv[0]);
        return 1;
    }
    FILE* in = strcmp(argv[1], "-") == 0 ? stdin : fopen(argv[1], "rb");
    if (!in) { perror(argv[1]); return 1; }
    setvbuf(in, nullptr, _IOFBF, 1 << 22);

    struct Out { std::string sym; FILE* f; uint64_t n = 0; int locate = -1; };
    std::vector<Out> outs;
    for (int i = 3; i < argc; ++i) {
        std::string path = std::string(argv[2]) + "_" + argv[i] + ".itch";
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) { perror(path.c_str()); return 1; }
        setvbuf(f, nullptr, _IOFBF, 1 << 20);
        outs.push_back({argv[i], f});
    }
    std::vector<int> route(65536, -1);  // stock_locate -> index in outs
    std::map<char, uint64_t> types;
    uint64_t frames = 0, bytes = 0, malformed = 0;
    bool truncated = false;
    uint8_t buf[2 + 65536];

    while (true) {
        size_t got = fread(buf, 1, 2, in);
        if (got == 0) break;
        if (got != 2) { truncated = true; break; }
        uint16_t len = be16(buf);
        if (len == 0) { ++malformed; bytes += 2; continue; }
        if (fread(buf + 2, 1, len, in) != len) { truncated = true; break; }
        ++frames;
        bytes += 2u + len;
        const uint8_t* m = buf + 2;
        char type = char(m[0]);
        ++types[type];
        if (len < 11) { ++malformed; continue; }
        uint16_t loc = be16(m + 1);
        if (type == 'R' && len >= 19) {
            std::string s(reinterpret_cast<const char*>(m + 11), 8);
            s.erase(s.find_last_not_of(' ') + 1);
            for (size_t i = 0; i < outs.size(); ++i)
                if (outs[i].sym == s) { route[loc] = int(i); outs[i].locate = loc; }
        }
        if (type == 'S') {
            for (auto& o : outs) { fwrite(buf, 1, 2u + len, o.f); ++o.n; }
        } else if (route[loc] >= 0) {
            Out& o = outs[size_t(route[loc])];
            fwrite(buf, 1, 2u + len, o.f);
            ++o.n;
        }
    }
    bool ok = !truncated && !ferror(in);
    printf("{\"frames\": %llu, \"bytes\": %llu, \"malformed\": %llu, \"truncated\": %s, \"types\": {",
           (unsigned long long)frames, (unsigned long long)bytes,
           (unsigned long long)malformed, truncated ? "true" : "false");
    const char* sep = "";
    for (auto& [t, n] : types) { printf("%s\"%c\": %llu", sep, t, (unsigned long long)n); sep = ", "; }
    printf("}, \"tickers\": {");
    sep = "";
    for (auto& o : outs) {
        if (fclose(o.f) != 0 || o.locate < 0) ok = false;
        printf("%s\"%s\": {\"locate\": %d, \"messages\": %llu}", sep, o.sym.c_str(), o.locate, (unsigned long long)o.n);
        sep = ", ";
    }
    printf("}}\n");
    return ok ? 0 : 2;
}
