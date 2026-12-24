#include "simulate.h"
#include "meters.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace kzn {
std::vector<std::string> simScenes() { return {"smooth", "driver", "background", "shader", "ram", "hdd", "vram", "gpuhot", "cpulimit", "refresh", "igpu", "vsync", "gpubound", "cpubound", "mousegap", "mousebusy", "mouse125", "chatter", "clickchatter", "netgap", "netwifi", "winkey", "filter", "loading", "alttab", "demo"}; }

Recording simulate(const std::string& sc, double mins, unsigned seed) {
    std::mt19937 g(seed); auto U = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(g); }; auto N = [&](double m, double s) { return std::normal_distribution<double>(m, s)(g); };
    auto is = [&](const char* s) { return sc == s; }; const bool demo = is("demo");
    Recording r; r.simulated = true; r.simName = sc; r.when = "2026-12-24 20:00"; r.game = "game.exe"; r.gameTitle = "示例游戏"; r.endReason = "模拟"; r.haveKernel = r.havePresent = true; r.durMs = mins * 60000;
    auto& v = r.inv; v.os = "Windows 11 25H2"; v.build = 26200; v.cpu = "示例处理器 8 核"; v.cores = 8; v.threads = 16; v.ramMB = is("ram") || demo ? 16000 : 32500; v.sticks = {{v.ramMB / 2, 6000, 6000, "A2"}, {v.ramMB / 2, 6000, 6000, "B2"}}; v.ramSlots = 4; v.gpus = {{"示例独立显卡", "32.0.15.8000", "2026-11-20", 8192, false}}; v.gameGpu = "示例独立显卡";
    v.monitors = {{"示例显示器", 2560, 1440, is("refresh") || demo ? 60 : 165, 165, true, "示例独立显卡", true}}; v.plan = "平衡"; v.maxCpu = 100; v.usbSuspend = 1; v.overlay = "平衡"; v.gameMode = 1; v.gameDvr = 0; v.winGameOpt = 1; v.mouseAccel = demo; v.mouseSpeed = 10; v.stickyOn = 0; v.stickyKey = demo; v.filterOn = is("filter"); v.filterKey = 0; v.toggleOn = v.toggleKey = 0; v.layouts = 2; v.imeChinese = true; v.pagefile = 1; v.gameDrive = "D:"; v.gameDriveSsd = is("hdd") ? 0 : 1; v.gameDriveFreeGB = 220; v.nic = "示例网卡"; v.wifi = is("netwifi") || demo; v.linkMbps = 1000; v.devices = {{"示例无线鼠标", "mouse", "receiver"}, {"示例键盘", "keyboard", "usb"}};
    if (is("igpu")) { v.gpus.push_back({"示例核显", "31.0", "", 128, true}); v.gameGpu = "示例核显"; v.laptop = true; }
    if (demo) v.startup = {{"示例下载器", "当前用户", "download.exe", true, "HKCU|Run|A"}, {"示例更新程序", "所有用户", "update.exe", true, "HKLM|Run|B"}};
    double base = is("gpubound") ? 14.5 : is("cpubound") ? 15 : is("igpu") ? 30 : 6.4, end = r.durMs;
    // 毛病出现的时刻
    std::vector<double> hit; double every = is("smooth") || is("refresh") || is("vsync") || is("gpubound") || is("cpubound") || is("igpu") || is("filter") || is("mouse125") ? 1e18 : is("loading") ? 90000 : 9000; for (double t = 6000 + U(0, 4000); t < end - 3000; t += every * U(0.6, 1.4)) hit.push_back(t);
    size_t hi = 0; double t = 0; double prevShow = 0; std::vector<std::pair<double, double>> busyMouse, frozen, still;
    while (t < end) {
        Frame f; f.t = t; double ft = std::max(base * 0.7, N(base, base * 0.06)), cpu = ft * (is("cpubound") ? 0.95 : 0.55), gpu = ft * (is("gpubound") || is("igpu") ? 0.97 : is("cpubound") ? 0.5 : 0.72); f.mode = (uint8_t)PMode::IndependentFlip; f.sync = is("vsync") ? 1 : 0;
        if (hi < hit.size() && t >= hit[hi]) {
            std::string k = sc; if (demo) k = std::vector<std::string>{"background", "background", "driver", "ram", "shader", "background", "gamecpu"}[hi % 7]; double ex = U(18, 90); double a = t + 1;
            if (k == "driver" || k == "dpcother") { Event e; e.t = a; e.dur = ex * U(0.75, 0.95); e.kind = Ev::Dpc; e.val = is("dpcother") ? 0 : 1; e.name = r.nameId("ndis.sys"); r.events.push_back(e); ft += ex; }
            else if (k == "background") { ft += ex; cpu += ex; busyMouse.push_back({a, ex}); }
            else if (k == "shader") { ft += ex; cpu += ex; f.pso = (float)(ex * 0.8); }
            else if (k == "ram" || k == "load" || k == "iobusy") { if (k != "iobusy") still.push_back({a, ex}); Event e; e.t = a; e.dur = ex * 0.85; e.kind = Ev::HardFault; e.pid = 100; e.val = 65536; r.events.push_back(e); ft += ex; if (k == "iobusy") cpu += ex; }
            else if (k == "hdd") { still.push_back({a, ex}); Event e; e.t = a; e.dur = ex * 0.9; e.kind = Ev::DiskIo; e.pid = 100; e.val = 1 << 20; r.events.push_back(e); ft += ex; }
            else if (k == "vram" || k == "gpuhot") { ft += ex; gpu += ex * 0.95; }
            else if (k == "cpulimit" || k == "gamecpu") { ft += ex; cpu += ex; }
            else if (k == "loading") { for (int i = 0; i < 12; ++i) { Frame q = f; q.t = t; q.ft = (float)U(120, 400); q.cpuBusy = q.ft * 0.9f; r.frames.push_back(q); t += q.ft; } f.t = t; }
            else if (k == "alttab") { Event e; e.t = t - 100; e.kind = Ev::Focus; e.val = 0; e.name = r.nameId("explorer.exe"); r.events.push_back(e); ft += 300; e.t = t + 4000; e.val = 1; r.events.push_back(e); }
            else if (k == "mousebusy") { Event e; e.t = a; e.dur = ex; e.kind = Ev::Dpc; e.val = 1; e.name = r.nameId("nvlddmkm.sys"); r.events.push_back(e); ft += ex; frozen.push_back({a, ex}); }
            ++hi;
        }
        f.ft = (float)ft; f.cpuBusy = (float)std::min(cpu, ft); f.cpuWait = f.ft - f.cpuBusy; f.gpuBusy = (float)gpu; f.gpuLat = f.cpuBusy * 0.6f; double rf = 1000.0 / v.monitors[0].hz; f.dispLat = (float)(f.gpuLat + gpu + (is("vsync") ? rf * 3 : rf * 0.5)); double show = t + f.dispLat; f.dispTime = (float)std::max(0.0, show - prevShow); prevShow = show; if (U(0, 1) < 0.004) f.click = f.dispLat + (float)U(1, base);
        r.frames.push_back(f); t += ft;
    }
    if (is("vsync")) base = 1000.0 / 165;
    // 处理器去向
    for (int64_t i = 0; i * kBucketMs < end; ++i) { Bucket b; b.idx = i; double tot = kBucketMs * v.threads; b.gameMs = (float)(tot * U(0.25, 0.35)); b.bgMs = (float)(tot * U(0.01, 0.03)); b.topMs = b.bgMs * 0.5f; b.topName = r.nameId("svchost.exe"); for (auto& [a, d] : busyMouse) if (i * kBucketMs < a + d && (i + 1) * kBucketMs > a) { b.bgMs = (float)(tot * 0.7); b.topMs = (float)(tot * 0.65); b.topName = r.nameId("chrome.exe"); b.preemptMs = kBucketMs * 0.8f; } for (auto& [a, d] : still) if (i * kBucketMs < a + d && (i + 1) * kBucketMs > a) b.gameMs *= 0.25f; b.idleMs = (float)std::max(0.0, tot - b.gameMs - b.bgMs); r.buckets.push_back(b); }
    for (double s = 0; s < end; s += 1000) { Sample x; x.t = s; x.cpu = (float)U(35, 45); x.cpuMaxCore = 90; x.cpuPerf = is("cpulimit") ? 55 : 130; x.cpuLimit = is("cpulimit") ? 60 : 100; x.ramFreeMB = (float)(is("ram") || demo ? U(500, 900) : U(14000, 15000)); x.gpuUtil = is("gpubound") || is("gpuhot") ? 98 : 72; x.gpuTemp = is("gpuhot") ? 92 : (float)U(66, 71); x.gpuClk = is("gpuhot") ? 1400 : 2600; x.gpuThrottle = is("gpuhot") ? 0x20 : 0; x.vramTotalMB = 8192; x.vramUsedMB = is("vram") ? 8000 : 5600; x.rxKB = 60; x.txKB = 20; x.tcpRetransPct = 0.2f; if (v.wifi) x.wifiSignal = (float)(is("netwifi") ? U(28, 60) : U(70, 90)); x.top[0] = {r.nameId("svchost.exe"), 2, 0}; r.samples.push_back(x); }
    // 键鼠：真的走一遍计量器
    { MouseMeter m; double hz = is("mouse125") ? 125 : 1000, iv = 1000 / hz; double tt = 500, acc = 0; bool gapOn = is("mousegap") || demo; double nextGap = 4000; while (tt < std::min(end, 180000.0)) { double run = U(300, 1500), sp = U(3, 14), e2 = tt + run, ph = U(0, 6); while (tt < e2) { double p = (tt - (e2 - run)) / run; double spd = sp * std::sin(p * 3.14159) + 0.05; if (gapOn && tt > nextGap && spd > 3) { tt += U(25, 90); nextGap = tt + U(4000, 12000); } bool fr = false; for (auto& [a, d] : frozen) if (tt > a && tt < a + d) { tt = a + d; fr = true; } (void)fr; m.onRead(tt); acc += spd * iv; if (acc >= spd * 8 || iv >= 8) { m.onMove(tt + 0.05, (int)std::lround(acc * std::cos(ph)), (int)std::lround(acc * std::sin(ph))); acc = 0; } tt += iv * (1 + N(0, 0.02)); } tt += U(150, 900); if (U(0, 1) < 0.6) { m.onButton(tt, 0, true); m.onButton(tt + 60, 0, false); if ((is("clickchatter")) && U(0, 1) < 0.12) { m.onButton(tt + 66, 0, true); m.onButton(tt + 100, 0, false); } } } m.finish(); m.fill(r.input); }
    { KeyMeter k; double tt = 1000; int n = 0; while (tt < end) { int vk = "WASDRF"[n++ % 6]; k.onKey(tt, vk, true); double h = U(40, 300); k.onKey(tt + h, vk, false); if ((is("chatter") || demo) && vk == 'A' && U(0, 1) < 0.12) { k.onKey(tt + h + U(3, 14), vk, true); k.onKey(tt + h + 40, vk, false); } if (is("winkey") && n % 60 == 0) { k.onKey(tt + h + 10, 0x5B, true); k.onKey(tt + h + 60, 0x5B, false); Event e; e.t = tt + h + 90; e.kind = Ev::Focus; e.val = 0; e.name = r.nameId("SearchHost.exe"); r.events.push_back(e); e.t += 2500; e.val = 1; r.events.push_back(e); } tt += h + U(60, 500); } k.fill(r.input, [](int vk) { return std::string(1, (char)vk); }); }
    { NetMeter n; double tt = 0, ng = 20000; bool bad = is("netgap") || is("netwifi"); while (tt < end) { if (bad && tt > ng) { double d = U(300, 1200), a = tt; while (tt < a + d) { if (is("netgap") || U(0, 1) < 0.0) n.onOther(tt, "chrome.exe", 1400, true); n.onPacket(tt, 7, true, false, 60); tt += 33; } ng = tt + U(15000, 40000); } n.onPacket(tt, 7, true, true, 400); n.onPacket(tt + 1, 7, true, false, 60); tt += std::max(1.0, N(15.6, 1.5)); } n.finish(end); n.fill(r.net); }
    r.drivers = {{"nvlddmkm.sys", 90000, 0.31f, 1400, 0}, {"ndis.sys", 30000, is("driver") || demo ? 80.f : 0.12f, 300, is("driver") ? 20u : 0u}};
    std::sort(r.events.begin(), r.events.end(), [](auto& a, auto& b) { return a.t < b.t; });
    r.diag["来源"] = "模拟"; return r;
}
}
