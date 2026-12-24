#include "store.h"
#include "../../third_party/json.hpp"
#include "../../third_party/miniz/miniz.h"
#include <cstring>
#include <regex>

using json = nlohmann::json;
namespace kzn {
#define J(T, ...) NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(T, __VA_ARGS__)
J(Monitor, name, w, h, hz, maxHz, primary, gpu, gameOn, dev)
J(Gpu, name, driver, driverDate, vramMB, integrated)
J(Startup, name, where, cmd, enabled, id)
J(LogHit, kind, count, last)
J(InputDev, name, kind, link)
J(RamStick, sizeMB, mhz, ratedMhz, slot)
J(Inventory, os, build, cpu, cores, threads, hybrid, ramMB, sticks, ramSlots, gpus, monitors, plan, planGuid, minCpu, maxCpu, usbSuspend, overlay, laptop, onBattery, saver, gameMode, gameDvr, winGameOpt, gamePref, gameGpu, gamePath, mouseAccel, mouseSpeed, stickyOn, stickyKey, filterOn, filterKey, toggleOn, toggleKey, imeChinese, layouts, pagefile, gameDrive, gameDriveSsd, gameDriveFreeGB, sysDriveFreeGB, startup, overlays, logs, nic, wifi, linkMbps, devices, notes)
J(MouseGap, t, dur, speedBefore, speedAfter)
J(KeyIssue, key, presses, chatter, minGapMs)
J(InputStats, haveEtw, reports, movingSec, hz, unstablePct, worstMs, gaps, clicks, dblClickChatter, minClickGapMs, chatterButton, keyPresses, keys, winKey, shiftBurst, capsLock, winKeyAt)
J(NetGap, t, dur, baseMs, otherPkts, stillSending)
J(NetStats, have, rxPkts, txPkts, rxPerSec, baseMs, jitterMs, gaps, proto, hogs)
J(DriverStat, name, n, maxMs, totalMs, over1ms)
#undef J

static json meta(const Recording& r) { json j; j["v"] = r.version; j["sim"] = r.simulated; j["simName"] = r.simName; j["when"] = r.when; j["game"] = r.game; j["title"] = r.gameTitle; j["end"] = r.endReason; j["dur"] = r.durMs; j["names"] = r.names; j["drivers"] = r.drivers; j["input"] = r.input; j["net"] = r.net; j["inv"] = r.inv; j["diag"] = r.diag; j["kernel"] = r.haveKernel; j["present"] = r.havePresent; return j; }

template <class T> static void putv(std::vector<uint8_t>& o, const std::vector<T>& v) { uint64_t h[2] = {v.size(), sizeof(T)}; auto* p = (const uint8_t*)h; o.insert(o.end(), p, p + 16); p = (const uint8_t*)v.data(); o.insert(o.end(), p, p + v.size() * sizeof(T)); }
template <class T> static bool getv(const std::vector<uint8_t>& b, size_t& p, std::vector<T>& v) { uint64_t h[2]; if (p + 16 > b.size()) return false; memcpy(h, &b[p], 16); p += 16; if (h[1] != sizeof(T) || h[0] > (b.size() - p) / sizeof(T)) return false; v.resize(h[0]); if (h[0]) memcpy(v.data(), &b[p], h[0] * sizeof(T)); p += h[0] * sizeof(T); return true; }

std::vector<uint8_t> pack(const Recording& r) {
    std::vector<uint8_t> o; auto s = meta(r).dump(-1, ' ', false, json::error_handler_t::replace); std::vector<char> c(s.begin(), s.end()); putv(o, c); putv(o, r.frames); putv(o, r.events); putv(o, r.buckets); putv(o, r.samples);
    mz_ulong n = mz_compressBound((mz_ulong)o.size()); std::vector<uint8_t> z(n + 16); memcpy(z.data(), "KZN1", 4); uint64_t sz = o.size(); memcpy(&z[8], &sz, 8); mz_compress2(&z[16], &n, o.data(), (mz_ulong)o.size(), 3); z.resize(n + 16); return z;
}
bool unpack(const std::vector<uint8_t>& b, Recording& r) {
    if (b.size() < 20 || memcmp(b.data(), "KZN1", 4)) return false; uint64_t sz; memcpy(&sz, &b[8], 8); if (sz > (2ull << 30)) return false; std::vector<uint8_t> o(sz); mz_ulong n = (mz_ulong)sz; if (mz_uncompress(o.data(), &n, &b[16], (mz_ulong)b.size() - 16) != MZ_OK || n != sz) return false;
    size_t p = 0; std::vector<char> c; if (!getv(o, p, c) || !getv(o, p, r.frames) || !getv(o, p, r.events) || !getv(o, p, r.buckets) || !getv(o, p, r.samples)) return false;
    auto j = json::parse(c.begin(), c.end(), nullptr, false); if (j.is_discarded()) return false;
    try { r.version = j.value("v", 1); r.simulated = j.value("sim", false); r.simName = j.value("simName", ""); r.when = j.value("when", ""); r.game = j.value("game", ""); r.gameTitle = j.value("title", ""); r.endReason = j.value("end", ""); r.durMs = j.value("dur", 0.0); r.names = j["names"].get<std::vector<std::string>>(); r.drivers = j["drivers"].get<std::vector<DriverStat>>(); r.input = j["input"].get<InputStats>(); r.net = j["net"].get<NetStats>(); r.inv = j["inv"].get<Inventory>(); r.diag = j["diag"].get<std::map<std::string, std::string>>(); r.haveKernel = j.value("kernel", false); r.havePresent = j.value("present", false); } catch (...) { return false; }
    return true;
}

Redact makeRedactor(const std::string& user, const std::string& host) {
    return [user, host](const std::string& in) { std::string s = in;
        auto rep = [&](const std::string& a, const char* b) { if (a.size() < 2) return; std::string l = s, k = a; auto lw = [](std::string& x) { for (auto& c : x) if ((unsigned char)c < 128) c = (char)tolower(c); }; lw(l); lw(k); for (size_t i = l.find(k); i != std::string::npos; i = l.find(k, i + strlen(b))) { s.replace(i, k.size(), b); l.replace(i, k.size(), b); } };
        rep(user, "[用户]"); rep(host, "[电脑]");
        static const std::regex ip(R"(\b\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}\b)"), mac(R"(\b([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b)"), path(R"([A-Za-z]:\\[^"\n\r]*\\)");
        s = std::regex_replace(s, mac, "[网卡地址]"); s = std::regex_replace(s, path, "[路径]\\"); return s; };
    // 注意：显卡驱动版本号（如 32.0.15.6094）长得像 IP，所以 IP 只在专门的字段里去掉；本程序本来就不记录 IP
}

std::string inventoryText(const Inventory& v) {
    std::string o; char b[512]; auto L = [&](const char* f, auto... a) { snprintf(b, sizeof b, f, a...); o += b; o += "\n"; };
    auto yn = [](int x) { return x < 0 ? "没读到" : x ? "开" : "关"; };
    L("系统：%s（%d）", v.os.c_str(), v.build); L("处理器：%s，%d 核 %d 线程%s", v.cpu.c_str(), v.cores, v.threads, v.hybrid ? "，大小核" : ""); L("内存：%.0f GB", v.ramMB / 1024); for (auto& s : v.sticks) L("  一条 %.0f GB，当前 %d，标称 %d", s.sizeMB / 1024, s.mhz, s.ratedMhz);
    for (auto& g : v.gpus) L("显卡：%s%s，显存 %.0f MB，驱动 %s（%s）", g.name.c_str(), g.integrated ? "（核显）" : "", g.vramMB, g.driver.c_str(), g.driverDate.c_str()); if (!v.gameGpu.empty()) L("游戏用的显卡：%s", v.gameGpu.c_str());
    for (auto& m : v.monitors) L("显示器：%s %d×%d %d Hz（最高 %d）接在 %s%s", m.name.c_str(), m.w, m.h, m.hz, m.maxHz, m.gpu.c_str(), m.gameOn ? "，游戏在这块屏上" : "");
    L("电源：%s %s，处理器上限 %d%%，USB 省电 %s%s%s", v.plan.c_str(), v.overlay.c_str(), v.maxCpu, yn(v.usbSuspend), v.laptop ? "，笔记本" : "", v.onBattery ? "，正在用电池" : ""); L("游戏模式 %s，后台录屏 %s，窗口游戏优化 %s，指定显卡 %d", yn(v.gameMode), yn(v.gameDvr), yn(v.winGameOpt), v.gamePref);
    L("指针加速 %s，指针速度 %d", yn(v.mouseAccel), v.mouseSpeed); L("粘滞键 %s（快捷键 %s），筛选键 %s（快捷键 %s）", yn(v.stickyOn), yn(v.stickyKey), yn(v.filterOn), yn(v.filterKey)); L("键盘布局 %d 个%s", v.layouts, v.imeChinese ? "，含中文输入法" : ""); L("虚拟内存：%s", v.pagefile == 0 ? "关" : v.pagefile == 1 ? "系统管理" : "手动"); L("游戏在 %s 盘，%s，剩 %.0f GB", v.gameDrive.c_str(), v.gameDriveSsd == 1 ? "固态" : v.gameDriveSsd == 0 ? "机械" : "类型没读到", v.gameDriveFreeGB);
    for (auto& d : v.devices) L("%s：%s（%s）", d.kind == "mouse" ? "鼠标" : "键盘", d.name.c_str(), d.link == "bluetooth" ? "蓝牙" : d.link == "receiver" ? "无线接收器" : d.link == "ps2" ? "内置" : "USB"); L("网卡：%s%s，%.0f Mbps", v.nic.c_str(), v.wifi ? "（Wi-Fi）" : "", v.linkMbps);
    for (auto& s : v.startup) L("启动项：%s（%s）%s", s.name.c_str(), s.where.c_str(), s.enabled ? "开" : "已关"); for (auto& s : v.overlays) L("正在运行：%s", s.c_str()); for (auto& l : v.logs) L("系统日志：%s %d 次，最后 %s", l.kind.c_str(), l.count, l.last.c_str()); for (auto& n : v.notes) L("没读到：%s", n.c_str()); return o;
}

static std::string esc(const std::string& s) { std::string o; for (char c : s) switch (c) { case '&': o += "&amp;"; break; case '<': o += "&lt;"; break; case '>': o += "&gt;"; break; case '"': o += "&quot;"; break; default: o += c; } return o; }
std::string reportHtml(const Recording& r, const Report& R, const Redact& red) {
    auto E = [&](const std::string& s) { return esc(red(s)); }; static const char* lv[] = {"", "顺带", "明显", "主要"}; static const char* cf[] = {"说不准", "把握小", "把握中等", "把握大"};
    std::string o = "<!doctype html><html lang=\"zh\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>卡在哪 报告</title><style>body{font:16px/1.7 'Microsoft YaHei UI','PingFang SC',sans-serif;max-width:760px;margin:40px auto;padding:0 20px;color:#1d2126;background:#f6f5f1}h1{font-size:28px;margin:0 0 4px}.s{color:#6a6f76}.c{background:#fff;border-radius:14px;padding:18px 22px;margin:14px 0}.c h2{font-size:18px;margin:0 0 6px}.t{font-size:13px;color:#8a5a00}li{margin:4px 0}@media(prefers-color-scheme:dark){body{background:#15171a;color:#e8e6e1}.c{background:#1f2226}.s{color:#9aa0a6}.t{color:#e0b060}}</style>";
    o += "<p class=s>卡在哪 " + E(r.when) + " " + E(r.game) + (r.simulated ? " <b>模拟数据</b>" : "") + "</p><h1>" + E(R.headline) + "</h1><p class=s>" + E(R.sub) + "</p>";
    for (auto& c : R.causes) { o += "<div class=c><div class=t>" + std::string(lv[c.level]) + "，" + cf[c.conf] + "，" + E(c.side) + "</div><h2>" + E(c.title) + "</h2><p>" + E(c.what) + "</p>"; if (!c.evidence.empty()) { o += "<p class=s>依据</p><ul>"; for (auto& e : c.evidence) o += "<li>" + E(e) + "</li>"; o += "</ul>"; } if (!c.steps.empty()) { o += "<p class=s>怎么办</p><ul>"; for (auto& e : c.steps) o += "<li>" + E(e) + "</li>"; o += "</ul>"; } o += "</div>"; }
    if (!R.chain.empty()) { o += "<div class=c><h2>从动手到看见</h2><ul>"; char b[64]; for (auto& p : R.chain) { snprintf(b, 64, "%.1f 毫秒", p.ms); o += "<li>" + E(p.name) + "：" + b + (p.note.empty() ? "" : "（" + E(p.note) + "）") + "</li>"; } o += "</ul></div>"; }
    o += "<div class=c><h2>查过，没问题</h2><ul>"; for (auto& g : R.good) o += "<li>" + E(g) + "</li>"; o += "</ul></div><div class=c><h2>这次测不出来的</h2><ul>"; for (auto& g : R.unknown) o += "<li>" + E(g) + "</li>"; o += "</ul></div>"; return o;
}

std::vector<uint8_t> exportZip(const Recording& r, const Report& R, const Redact& red, const std::string& self) {
    mz_zip_archive z{}; mz_zip_writer_init_heap(&z, 0, 1 << 20); auto add = [&](const char* n, const std::string& s) { mz_zip_writer_add_mem_ex(&z, n, s.data(), s.size(), nullptr, 0, 6, 0, 0); }; char b[400];
    add("0-先看这个.txt", "这是“卡在哪”的诊断包，只在你的电脑上生成，没有上传到任何地方。\r\n里面没有：打字内容、按键顺序、IP、Wi-Fi 名字、用户名、电脑名、文件路径。\r\n发给别人之前，你可以把每个文件都打开看一遍。\r\n");
    add("报告.html", reportHtml(r, R, red)); add("自检.txt", red(self)); add("电脑情况.txt", red(inventoryText(r.inv)));
    { std::string s = "采集自检\n"; for (auto& [k, v] : r.diag) s += k + "：" + red(v) + "\n"; snprintf(b, 400, "时长 %.1f 分，结束原因 %s\n帧 %zu，事件 %zu，处理器格 %zu，每秒读数 %zu\n", r.durMs / 60000, r.endReason.c_str(), r.frames.size(), r.events.size(), r.buckets.size(), r.samples.size()); s += b; snprintf(b, 400, "鼠标：精确节奏 %s，回报 %llu 次，划动 %.0f 秒，约 %.0f Hz，不稳 %.1f%%，断 %zu 次；点击 %u，连击 %u\n键盘：按 %u 次，Win %u，连按 Shift %u\n", r.input.haveEtw ? "有" : "无", (unsigned long long)r.input.reports, r.input.movingSec, r.input.hz, r.input.unstablePct, r.input.gaps.size(), r.input.clicks, r.input.dblClickChatter, r.input.keyPresses, r.input.winKey, r.input.shiftBurst); s += b; snprintf(b, 400, "网络：%s 收 %llu 发 %llu，平时间隔 %.1f 毫秒，抖动 %.1f，断 %zu 次\n", r.net.have ? r.net.proto.c_str() : "没看到", (unsigned long long)r.net.rxPkts, (unsigned long long)r.net.txPkts, r.net.baseMs, r.net.jitterMs, r.net.gaps.size()); s += b; for (auto& d : r.drivers) { snprintf(b, 400, "驱动 %-24s 次数 %llu 最长 %.3f 毫秒 合计 %.0f 毫秒 超过 1 毫秒 %u 次\n", d.name.c_str(), (unsigned long long)d.n, d.maxMs, d.totalMs, d.over1ms); s += b; } add("采集.txt", s); }
    { std::string s = "开始毫秒,帧时间,处理器忙,交画面等,到显卡动手,显卡忙,到上屏,停留,点击到上屏,编译,同步,方式,补帧\n"; s.reserve(r.frames.size() * 60); for (auto& f : r.frames) { snprintf(b, 400, "%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,%.2f,%d,%d,%d\n", f.t, f.ft, f.cpuBusy, f.cpuWait, f.gpuLat, f.gpuBusy, f.dispLat, f.dispTime, f.click, f.pso, f.sync, f.mode, f.gen); s += b; } add("每一帧.csv", s); }
    { std::string s = "毫秒,停了,平时,计入,原因,把握,依据\n"; for (auto& x : R.list) { snprintf(b, 400, "%.1f,%.1f,%.1f,%d,", x.t, x.ft, x.base, x.counted); s += b + red(x.cause) + "," + std::to_string(x.conf) + "," + red(x.why) + "\n"; } add("每次卡顿.csv", s); }
    { static const char* k[] = {"驱动DPC", "驱动ISR", "缺页", "硬盘", "前台", "外设", "程序", "鼠标断", "网络断", "WiFi切换", "标记"}; std::string s = "毫秒,持续,种类,名字,量1,量2\n"; for (auto& e : r.events) { snprintf(b, 400, "%.2f,%.3f,%s,", e.t, e.dur, k[(int)e.kind]); s += b + red(r.name(e.name)); snprintf(b, 400, ",%.0f,%.0f\n", e.val, e.val2); s += b; } add("系统事件.csv", s); }
    { std::string s = "毫秒,处理器,最忙核,性能%,上限%,内存剩MB,换页,显卡%,温度,频率,功率,降频位,显存用,显存总,游戏显存,硬盘毫秒,收KB,发KB,重发%,WiFi,路由器毫秒,前台,最占处理器的程序\n"; for (auto& x : r.samples) { snprintf(b, 400, "%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%u,%.0f,%.0f,%.0f,%.1f,%.0f,%.0f,%.1f,%.0f,%.0f,%d,", x.t, x.cpu, x.cpuMaxCore, x.cpuPerf, x.cpuLimit, x.ramFreeMB, x.pageIn, x.gpuUtil, x.gpuTemp, x.gpuClk, x.gpuPowerW, x.gpuThrottle, x.vramUsedMB, x.vramTotalMB, x.vramGameMB, x.diskMs, x.rxKB, x.txKB, x.tcpRetransPct, x.wifiSignal, x.gatewayMs, x.fg); s += b; for (auto& t : x.top) if (t.name >= 0) { snprintf(b, 400, "%s %.0f%% ", red(r.name(t.name)).c_str(), t.cpu); s += b; } s += "\n"; } add("每秒读数.csv", s); }
    void* p = nullptr; size_t n = 0; mz_zip_writer_finalize_heap_archive(&z, &p, &n); std::vector<uint8_t> o((uint8_t*)p, (uint8_t*)p + n); mz_free(p); mz_zip_writer_end(&z); return o;
}
} // namespace kzn
