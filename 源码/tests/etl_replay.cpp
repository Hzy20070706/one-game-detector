// 读真实的 .etl 事件文件，按时间排好喂给和实时录制同一条处理路径，输出每一帧。
#include "../third_party/PresentData/PresentMonTraceConsumer.hpp"
#include "../third_party/PresentData/PresentMonTraceSession.hpp"
#include "../src/win/present.h"
#include "../src/win/kernel.h"
#include <cstdio>
#include <algorithm>
struct Rec { EVENT_RECORD r; std::vector<uint8_t> data; };
template <class T> T rd(const uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }
// MS-XCA 的 Plain LZ77：微软公开文档里的解压算法
static std::vector<uint8_t> unxpress(const uint8_t* in, size_t n, size_t want) {
    std::vector<uint8_t> o; o.reserve(want); uint32_t flags = 0; int cnt = 0; size_t p = 0, half = 0;
    while (o.size() < want) {
        if (!cnt) { if (p + 4 > n) break; flags = rd<uint32_t>(in + p); p += 4; cnt = 32; }
        --cnt;
        if (!(flags & (1u << cnt))) { if (p >= n) break; o.push_back(in[p++]); continue; }
        if (p + 2 > n) break; uint32_t m = rd<uint16_t>(in + p); p += 2; uint32_t len = m & 7, off = (m >> 3) + 1;
        if (len == 7) {
            if (!half) { half = p; len = in[p++] & 15; } else { len = in[half] >> 4; half = 0; }
            if (len == 15) { len = in[p++]; if (len == 255) { len = rd<uint16_t>(in + p); p += 2; if (!len) { len = rd<uint32_t>(in + p); p += 4; } len -= 22; } len += 15; }
            len += 7;
        }
        len += 3; if (off > o.size()) break; for (uint32_t i = 0; i < len; ++i) o.push_back(o[o.size() - off]);
    }
    return o;
}
int main(int argc, char** argv) {
    FILE* f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); std::vector<uint8_t> b(n); fread(b.data(), 1, n, f); fclose(f);
    // 每个缓冲区大小写在它自己的头里
    std::vector<Rec> ev; std::map<int, int> types; int bad = 0, bufs = 0; int64_t freq = 0;
    for (size_t o = 0; o + 72 < b.size();) {
        uint32_t bs = rd<uint32_t>(&b[o]); if (bs < 72 || o + bs > b.size()) break;
        uint32_t used = rd<uint32_t>(&b[o + 0x30]); uint8_t cpu = b[o + 0x28]; std::vector<uint8_t> plain(&b[o], &b[o] + std::min(bs, 72u));
        if (used > bs || (rd<uint16_t>(&b[o + 0x34]) & 0x40)) { auto d = unxpress(&b[o + 72], bs - 72, used - 72); plain.insert(plain.end(), d.begin(), d.end()); } else plain.assign(&b[o], &b[o] + used);
        if (plain.size() < used) ++bad; ++bufs; used = (uint32_t)plain.size();
        for (size_t p = 72; p + 8 <= used;) {
            const uint8_t* h = &plain[p]; uint8_t type = h[2], mark = h[3]; if (!(mark & 0x80)) break;
            size_t size = 0, hdr = 0; EVENT_RECORD r{}; r.BufferContext.ProcessorNumber = cpu;
            if (type == 1 || type == 2 || type == 3 || type == 4) { // 系统事件
                size = rd<uint16_t>(h + 4); hdr = type <= 2 ? 32 : 24; r.EventHeader.ThreadId = rd<uint32_t>(h + 8); r.EventHeader.ProcessId = rd<uint32_t>(h + 12); r.EventHeader.TimeStamp.QuadPart = rd<int64_t>(h + 16);
                r.EventHeader.EventDescriptor.Opcode = h[6]; r.EventHeader.EventDescriptor.Version = h[0]; r.EventHeader.EventDescriptor.Channel = h[7];
            } else if (type == 0x10 || type == 0x11) { size = rd<uint16_t>(h + 4); hdr = 16; r.EventHeader.TimeStamp.QuadPart = rd<int64_t>(h + 8); r.EventHeader.EventDescriptor.Opcode = h[6]; r.EventHeader.EventDescriptor.Channel = h[7]; }
            else if (type == 0x12 || type == 0x13) {
                size = rd<uint16_t>(h); hdr = 80; memcpy(&r.EventHeader, h, 80); r.EventHeader.Flags |= type == 0x13 ? EVENT_HEADER_FLAG_64_BIT_HEADER : EVENT_HEADER_FLAG_32_BIT_HEADER;
                if (r.EventHeader.Flags & 1) { size_t e = hdr; for (;;) { uint16_t link = rd<uint16_t>(h + e + 4), ds = rd<uint16_t>(h + e + 6); e += 8 + ((ds + 7) & ~7u); if (!(link & 1) || e >= size) break; } hdr = e; }
            } else if (type == 0x0A || type == 0x14) { size = rd<uint16_t>(h); hdr = 48; r.EventHeader.ThreadId = rd<uint32_t>(h + 8); r.EventHeader.ProcessId = rd<uint32_t>(h + 12); r.EventHeader.TimeStamp.QuadPart = rd<int64_t>(h + 16); memcpy(&r.EventHeader.ProviderId, h + 24, 16); r.EventHeader.EventDescriptor.Opcode = h[4]; r.EventHeader.EventDescriptor.Level = h[5]; r.EventHeader.EventDescriptor.Version = h[6]; r.EventHeader.Flags = EVENT_HEADER_FLAG_CLASSIC_HEADER | EVENT_HEADER_FLAG_64_BIT_HEADER; }
            else break;
            ++types[type]; if (size < hdr) break;
            if (type <= 4 && h[7] == 0 && h[6] == 0) freq = rd<int64_t>(h + hdr + 256); // 文件头里的 PerfFreq
            ev.push_back({r, {h + hdr, h + size}}); p += (size + 7) & ~7ull;
        }
        o += bs;
    }
    std::stable_sort(ev.begin(), ev.end(), [](auto& a, auto& c) { return a.r.EventHeader.TimeStamp.QuadPart < c.r.EventHeader.TimeStamp.QuadPart; });
    fprintf(stderr, "buffers %d bad %d events %zu freq %lld ", bufs, bad, ev.size(), (long long)freq); for (auto [t, c] : types) fprintf(stderr, "[%x:%d] ", t, c); fprintf(stderr, "\n");
    if (freq < 1000000 || freq > 100000000) freq = 10000000;
    kzn::PresentTracker tr; auto* pm = tr.consumer(); auto* ss = tr.session();
    pm->mIsRealtimeSession = false; pm->mFilteredEvents = false; pm->mDisableOfflineBackpressure = true; pm->mDeferralTimeLimit = freq * 2;
    ss->mIsRealtimeSession = false; ss->mTimestampFrequency.QuadPart = freq;
    int64_t t0 = 0; double k = 1000.0 / freq; int mouse = 0; tr.onMouseRead = [&](int64_t) { ++mouse; };
    auto cb = KznPresentCallback(pm, false); auto meta = GUID{0xbbccf6c1, 0x6cd1, 0x48c4, {0x80, 0xff, 0x83, 0x94, 0x82, 0xe3, 0x76, 0x71}};
    std::vector<kzn::Frame> fr; uint32_t pid = argc > 2 ? atoi(argv[2]) : 0; size_t i = 0;
    int nm = 0; for (auto& e : ev) if (IsEqualGUID(e.r.EventHeader.ProviderId, meta)) { ++nm; e.r.UserData = e.data.data(); e.r.UserDataLength = (USHORT)e.data.size(); e.r.UserContext = ss; cb(&e.r); }
    fprintf(stderr, "metadata %d\n", nm);
    for (auto& e : ev) { if (IsEqualGUID(e.r.EventHeader.ProviderId, meta)) continue; e.r.UserData = e.data.data(); e.r.UserDataLength = (USHORT)e.data.size(); e.r.UserContext = ss; cb(&e.r); if (++i % 2000 == 0) tr.drain(pid, t0, k, fr); }
    tr.drain(pid, t0, k, fr);
    { // 同一份文件里的系统底层事件，走实时录制用的同一个处理函数
        kzn::KernelTrace kt; kzn::Recording R; std::map<uint32_t, std::string> pn; kt.setClock(ev.empty() ? 0 : ev[0].r.EventHeader.TimeStamp.QuadPart, k); int net = 0; kt.onNet = [&](double, uint64_t, bool, bool, uint32_t, uint32_t) { ++net; };
        std::map<std::pair<int,int>, int> cnt; const GUID g3{0x3d6fa8d3,0xfe05,0x11d0,{0x9d,0xda,0,0xc0,0x4f,0xd7,0xba,0x7c}};
        kt.setTarget(argc > 3 ? atoi(argv[3]) : 0);
        for (auto& e : ev) { auto& h = e.r.EventHeader; if (!IsEqualGUID(h.ProviderId, GUID{})) continue; int grp = h.EventDescriptor.Channel; ++cnt[{grp, h.EventDescriptor.Opcode}];
            GUID g = g3; switch (grp) { case 1: g.Data1 = 0x3d6fa8d4; break; case 2: break; case 5: g.Data1 = 0x3d6fa8d1; break; case 0xF: g = {0xce1dbfb4,0x137e,0x4da6,{0x87,0xb0,0x3f,0x59,0xaa,0x10,0x2c,0xbc}}; break; case 0x14: g = {0x2cb15d1d,0x5fc1,0x11d2,{0xab,0xe1,0,0xa0,0xc9,0x11,0xf5,0x18}}; break; case 6: g = {0x9a280ac0,0xc8e0,0x11d1,{0x84,0xe2,0,0xc0,0x4f,0xb9,0x98,0xa2}}; break; case 8: g = {0xbf3a50c5,0xa9c9,0x4988,{0xa0,0x05,0x2d,0xf0,0xb7,0xc8,0x0f,0x80}}; break; default: continue; }
            EVENT_RECORD r = e.r; r.EventHeader.ProviderId = g; r.UserData = e.data.data(); r.UserDataLength = (USHORT)e.data.size(); kt.onEvent(r); }
        kt.drain(R, true); std::vector<kzn::DriverStat> ds; kt.drivers(ds);
        fprintf(stderr, "kernel:"); for (auto& [a, c] : cnt) if (c > 50) fprintf(stderr, " g%x/%d=%d", a.first, a.second, c); fprintf(stderr, "\n");
        for (auto& [a, b] : kt.diag()) fprintf(stderr, "  %s=%s", a.c_str(), b.c_str()); fprintf(stderr, "\n  events %zu buckets %zu net %d\n", R.events.size(), R.buckets.size(), net);
        for (size_t i = 0; i < ds.size() && i < 8; ++i) fprintf(stderr, "  %-22s n=%llu max=%.3fms total=%.1fms\n", ds[i].name.c_str(), (unsigned long long)ds[i].n, ds[i].maxMs, ds[i].totalMs);
        double idle = 0, bg = 0, gm = 0, pre = 0; for (auto& b : R.buckets) { idle += b.idleMs; bg += b.bgMs; gm += b.gameMs; pre += b.preemptMs; } fprintf(stderr, "  idle %.0f bg %.0f game %.0f preempt %.1f span %.0fms\n", idle, bg, gm, pre, R.buckets.size() * 20.0);
    }
    std::sort(fr.begin(), fr.end(), [](auto& a, auto& c) { return a.t < c.t; });
    fprintf(stderr, "frames %zu mouse %d\n", fr.size(), mouse);
    for (auto& x : fr) printf("%.0f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d\n", x.t / k, x.ft, x.cpuBusy, x.cpuWait, x.gpuLat, x.gpuBusy, x.dispLat, x.dispTime, x.mode, x.sync);
}
