// 拿“已知毛病”的模拟局对答案：主要原因必须认对，没毛病的不能乱报。
#include "../src/core/simulate.h"
#include "../src/core/store.h"
#include "../src/core/meters.h"
#include <cstdio>
#include <cmath>
using namespace kzn; int bad = 0, n = 0;
void ck(bool ok, const std::string& s) { ++n; if (!ok) { ++bad; printf("不对：%s\n", s.c_str()); } }
bool has(const Report& R, const std::string& p, int lv = 1) { for (auto& c : R.causes) if (c.id.rfind(p, 0) == 0 && c.level >= lv) return true; return false; }
int main(int argc, char** argv) {
    std::map<std::string, std::string> want = {{"driver", "driver:ndis.sys"}, {"background", "bg:chrome.exe"}, {"shader", "shader"}, {"ram", "ram"}, {"hdd", "disk"}, {"vram", "vram"}, {"gpuhot", "gputhrottle"}, {"cpulimit", "cputhrottle"}, {"refresh", "refresh"}, {"igpu", "igpu"}, {"vsync", "vsync"}, {"gpubound", "gpubound"}, {"cpubound", "cpubound"}, {"mousegap", "mousegap"}, {"mousebusy", "driver:nvlddmkm.sys"}, {"mouse125", "mousehz"}, {"chatter", "keychatter"}, {"clickchatter", "mouseclick"}, {"netgap", "netgap"}, {"netwifi", "netgap"}, {"winkey", "winkey"}, {"filter", "filterkeys"}};
    bool quick = argc > 1 && std::string(argv[1]) == "quick", verbose = argc > 1 && !quick; unsigned S = quick ? 1 : 5; double M = quick ? 1.5 : 5; int top = 0;
    for (auto& [s, w] : want) for (unsigned seed = 1; seed <= S; ++seed) { auto r = simulate(s, M, seed); auto R = analyze(r); bool ok = !R.causes.empty() && R.causes[0].id == w; top += ok; if (!quick) ck(ok, s + " 第 " + std::to_string(seed) + " 组：该是 " + w + "，说成 " + (R.causes.empty() ? "没问题" : R.causes[0].id)); if (verbose && seed == 1) { printf("== %s: %s | %s\n", s.c_str(), R.headline.c_str(), R.sub.c_str()); for (auto& c : R.causes) printf("   L%d 把握%d %s：%s\n", c.level, c.conf, c.id.c_str(), c.evidence.empty() ? "" : c.evidence[0].c_str()); } }
    for (unsigned seed = 1; seed <= S * 4; ++seed) { auto R = analyze(simulate("smooth", M, seed)); ck(R.grade == 0 && R.stutters == 0, "顺的一局被说有问题：" + (R.causes.empty() ? std::to_string(R.stutters) : R.causes[0].id)); }
    { auto R = analyze(simulate("loading", 6, 3)); ck(R.stutters == 0 && R.skipped > 10, "读图被当成卡顿 " + std::to_string(R.stutters)); R = analyze(simulate("alttab", 5, 3)); ck(R.stutters <= 1 && R.skipped > 5, "切出去被当成卡顿 " + std::to_string(R.stutters)); }
    { auto R = analyze(simulate("mousebusy", 5, 2)); ck(!has(R, "mousegap"), "电脑忙造成的断，怪到鼠标头上了"); R = analyze(simulate("driver", 5, 2)); ck(!has(R, "mousegap") && !has(R, "keychatter") && !has(R, "netgap"), "驱动卡顿时乱报键鼠网络"); }
    { auto a = analyze(simulate("netgap", 5, 1)), b = analyze(simulate("netwifi", 5, 1)); int x = 0, y = 0; for (auto& c : a.causes) if (c.id == "netgap") x = c.conf; for (auto& c : b.causes) if (c.id == "netgap") y = c.conf; ck(x == 2 && y == 3, "断流的把握大小不对"); }
    // 证据只是同时发生、没挡住游戏的，不能说得很肯定
    for (const char* k : {"dpcother", "iobusy"}) { auto R = analyze(simulate(k, 3, 2)); bool sure = false; for (auto& c : R.causes) sure |= (c.id.rfind("driver:", 0) == 0 || c.id == "ram" || c.id == "load") && c.conf >= 2; ck(R.stutters > 5 && !sure, std::string(k) + "：证据不够却说得很肯定"); }
    { auto R = analyze(simulate("demo", 4, 2)); bool cause = false, good = false; for (auto& c : R.causes) cause |= c.id == "ram"; for (auto& g : R.good) good |= g.rfind("内存够用", 0) == 0; ck(cause && !good, "内存前后矛盾"); }
    // 补帧：一长一短交替，不能被当成满屏卡顿
    { auto r = simulate("smooth", 3, 4); std::vector<Frame> o; for (auto& x : r.frames) { auto a = x; a.ft = 12; auto b = x; b.ft = 0.15f; b.t += 12; b.cpuBusy = 0.1f; o.push_back(a); o.push_back(b); } r.frames = o; auto R = analyze(r); ck(R.stutters == 0 && R.frameGen && R.fps > 75 && R.fps < 90, "补帧认错：卡 " + std::to_string(R.stutters) + " 帧数 " + std::to_string(R.fps)); }
    // 系统记录比普通通道晚一秒成批送到，断信号照样要认出来
    { MouseMeter m; std::vector<double> late; double t = 0; int real = 0; for (int i = 0; i < 40000; ++i) { t += 1; if (i % 4000 == 2000) { t += 60; ++real; } late.push_back(t); if (i % 8 == 0) m.onMove(t, 30, 4); if (i % 900 == 899) { size_t keep = std::min<size_t>(late.size(), 200); for (size_t k = 0; k + keep < late.size(); ++k) m.onRead(late[k]); late.erase(late.begin(), late.end() - keep); } } for (double x : late) m.onRead(x); m.finish(); InputStats o; m.fill(o); ck(o.haveEtw && std::abs((int)o.gaps.size() - real) <= 1, "晚到的鼠标记录：" + std::to_string(o.gaps.size()) + "/" + std::to_string(real)); }
    // 系统程序不能叫人去关
    { auto r = simulate("background", 4, 1); for (auto& n : r.names) if (n == "chrome.exe") n = "MsMpEng.exe"; auto R = analyze(r); bool close = false; for (auto& c : R.causes) for (auto& f : c.fixes) close |= f.rfind("close:", 0) == 0; ck(!R.causes.empty() && !close, "叫人关系统程序"); }
    // 存了再读要一样；坏文件不能崩
    { auto r = simulate("demo", 0.6, 1); auto p = pack(r); Recording q; ck(unpack(p, q) && q.frames.size() == r.frames.size() && q.names == r.names && analyze(q).headline == analyze(r).headline, "存了再读不一样"); int crash = 0; for (int i = 0; i < 200; ++i) { auto z = p; z[(size_t)i * 7919 % z.size()] ^= 0x5A; if (i % 3 == 0) z.resize(z.size() * (i % 97) / 97); Recording u; if (unpack(z, u)) ++crash; } ck(crash < 200, "坏文件"); }
    { auto red = makeRedactor("zhangsan", "DESKTOP-ABC"); ck(red("C:\\Users\\ZhangSan\\a.exe on desktop-abc 00:1A:2B:3C:4D:5E").find("hang") == std::string::npos && red("DESKTOP-ABC") == "[电脑]" && red("x 00:1A:2B:3C:4D:5E").find("1A") == std::string::npos, "个人信息没去干净：" + red("C:\\Users\\ZhangSan\\a.exe on desktop-abc")); }
    // 键盘：正常快速连点不算连击；按住不放的系统重复不算
    { KeyMeter k; double t = 0; for (int i = 0; i < 400; ++i) { k.onKey(t, 'A', true); for (int j = 0; j < 5; ++j) k.onKey(t + j * 5, 'A', true); k.onKey(t + 45, 'A', false); t += 45 + 38 + i % 20; } InputStats o; k.fill(o, [](int) { return std::string("A"); }); ck(o.keys.empty() && o.keyPresses == 400, "手快被当成连击"); }
    // 鼠标：慢慢停下再动，不算断
    { MouseMeter m; double t = 0; for (int c = 0; c < 200; ++c) { for (int i = 0; i < 400; ++i) { double s = 6 * std::sin(i / 400.0 * 3.14159); if (s > 0.4) { m.onRead(t); if (i % 8 == 0) m.onMove(t, (int)(s * 8), 0); } t += 1; } } m.finish(); InputStats o; m.fill(o); ck(o.gaps.empty(), "手停下被当成鼠标断信号 " + std::to_string(o.gaps.size())); ck(o.hz == 1000, "回报率认错"); }
    // 画面没录到时，只剩顺带的小问题也不能说“没问题”
    { auto r = simulate("smooth", 3, 1); r.frames.clear(); r.havePresent = false; r.inv.mouseAccel = 1; auto R = analyze(r); ck(R.headline.find("没录到画面") == 0 || R.headline.find("太少") != std::string::npos, "没画面却说：" + R.headline); }
    // 空的、极短的录制
    { Recording r; auto R = analyze(r); ck(R.grade == 0 && !R.ok, "空录制"); r = simulate("driver", 0.05, 1); analyze(r); auto z = exportZip(r, analyze(r), makeRedactor("", ""), ""); ck(z.size() > 500, "导出"); }
    printf("%d 项里 %d 项不对；22 种毛病各 5 组，首因认对 %d/%u\n", n, bad, top, S * 22); return bad != 0;
}
