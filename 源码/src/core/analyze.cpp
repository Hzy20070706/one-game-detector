#include "analyze.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <set>

namespace kzn {
namespace {

std::string f(const char* fmt, ...) {
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); return b;
}
std::string ms(double v) { return v >= 1000 ? f("%.1f 秒", v / 1000) : v >= 10 ? f("%.0f 毫秒", v) : f("%.1f 毫秒", v); }
std::string gb(double mb) { return mb >= 1024 ? f("%.1f GB", mb / 1024) : f("%.0f MB", mb); }
std::string low(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
bool has(const std::string& s, const char* k) { return s.find(k) != std::string::npos; }

template <class T, class F> float pct(const std::vector<T>& v, double p, F get) {
    std::vector<float> x; x.reserve(v.size());
    for (auto& e : v) { float g = get(e); if (g >= 0) x.push_back(g); }
    if (x.empty()) return -1;
    size_t k = std::min(x.size() - 1, (size_t)(p * x.size()));
    std::nth_element(x.begin(), x.begin() + k, x.end());
    return x[k];
}

struct DrvInfo { const char* sys; const char* what; const char* step; };
const DrvInfo kDrv[] = {
    {"nvlddmkm", "英伟达显卡驱动", "换一个显卡驱动版本：先装最新版；如果就是更新之后才卡的，退回上一个版本。安装时勾选“清洁安装”。"},
    {"amdkmdag", "AMD 显卡驱动", "换一个显卡驱动版本：先装最新版；如果就是更新之后才卡的，退回上一个版本。"},
    {"igdkmd", "英特尔核显驱动", "到电脑品牌官网更新英特尔显卡驱动。"},
    {"dxgkrnl", "Windows 显示系统（通常是显卡驱动在背后）", "先更新显卡驱动。"},
    {"ndis", "网卡驱动", "到主板或电脑品牌官网更新网卡驱动；用无线的话先换网线试一局。"},
    {"rt640", "Realtek 有线网卡驱动", "到主板官网更新 Realtek 网卡驱动。"},
    {"rtwlane", "Realtek 无线网卡驱动", "更新无线网卡驱动，或者先插网线试一局。"},
    {"netwtw", "英特尔无线网卡驱动", "更新英特尔无线网卡驱动，或者先插网线试一局。"},
    {"e2f", "英特尔有线网卡驱动", "更新英特尔有线网卡驱动。"},
    {"tcpip", "Windows 网络（通常是网卡驱动在背后）", "先更新网卡驱动。"},
    {"usbxhci", "USB 控制器", "把 USB 设备一个个拔掉试，键鼠换到机箱后面的口；再到主板官网更新芯片组驱动。"},
    {"usbhub", "USB 集线器", "键鼠直接插机箱后面的口，不要经过扩展坞或显示器。"},
    {"hdaud", "声卡驱动", "更新声卡驱动；不用显示器喇叭的话，可以在设备管理器里停用显卡自带的音频。"},
    {"portcls", "声卡驱动", "更新声卡驱动。"},
    {"rtkvhd", "Realtek 声卡驱动", "到主板官网更新 Realtek 声卡驱动。"},
    {"storport", "硬盘控制器", "更新主板的芯片组和硬盘控制器驱动，看一下硬盘健康状况。"},
    {"stornvme", "NVMe 固态硬盘", "更新固态硬盘的固件，看一下硬盘健康状况。"},
    {"iastor", "英特尔硬盘控制器", "更新英特尔快速存储驱动。"},
    {"acpi", "主板电源管理", "更新主板 BIOS；笔记本请插着电源玩。"},
    {"wdf01000", "某个外设的驱动", "把不用的 USB 设备先拔掉，一个个插回来试。"},
    {"bthport", "蓝牙", "键鼠改用自带的接收器或者接线，蓝牙耳机先断开试一局。"},
};
// 系统自己的程序：不能叫玩家去关
struct SysInfo { const char* exe; const char* step; };
const SysInfo kSys[] = {
    {"msmpeng.exe", "这是 Windows 自带的安全扫描，不要关掉它。在 Windows 安全中心里把扫描安排到不玩的时候。"},
    {"tiworker.exe", "这是 Windows 在装更新。先让它装完、重启一次再玩；也可以在系统更新里设好“使用时段”。"}, {"trustedinstaller.exe", "这是 Windows 在装更新。先让它装完、重启一次再玩。"},
    {"searchindexer.exe", "这是 Windows 在给文件建索引，刚装系统或拷了很多文件时会忙一阵，等它忙完就好。"}, {"dwm.exe", "这是 Windows 的桌面合成。把游戏改成全屏，关掉动态壁纸和别的屏幕上的视频。"},
    {"audiodg.exe", "这是 Windows 的声音处理。在声音设置里关掉音效增强，或更新声卡驱动。"}, {"svchost.exe", "这是 Windows 的系统服务，常见的是在下载更新。先看看系统更新里有没有正在进行的。"},
    {"wmiprvse.exe", "有别的软件在不停查询系统信息，常见的是灯效、监控类软件，逐个退出试试。"}, {"explorer.exe", "这是 Windows 的桌面和任务栏。重启一次电脑试试；还有就看看最近装了什么桌面美化软件。"},
    {"csrss.exe", "这是 Windows 的核心程序。先重启一次电脑。"}, {"services.exe", "这是 Windows 的核心程序。先重启一次电脑。"}, {"lsass.exe", "这是 Windows 的核心程序。先重启一次电脑。"}, {"searchhost.exe", "这是 Windows 的搜索，多半是碰到了 Win 键。"}, {"startmenuexperiencehost.exe", "这是开始菜单，多半是碰到了 Win 键。"}, {"shellexperiencehost.exe", "这是 Windows 的通知和快捷面板。玩之前打开“请勿打扰”。"}, {"lockapp.exe", "这是锁屏。"},
    {"windows 系统内核", "这是系统内核，通常是替驱动在干活。先更新显卡、网卡和芯片组驱动。"}, {"已退出的程序", "那个程序已经退出了，没留下名字。再录一局看会不会重现。"}, {"桌面", "那一刻没有窗口在前面。"},
};
const SysInfo* sys(const std::string& n) { auto l = low(n); for (auto& d : kSys) if (l == d.exe) return &d; return nullptr; }
const DrvInfo* drv(const std::string& n) { auto l = low(n); for (auto& d : kDrv) if (l.rfind(d.sys, 0) == 0) return &d; return nullptr; }

} // namespace

const char* modeName(uint8_t m) {
    switch ((PMode)m) {
    case PMode::LegacyFlip: case PMode::IndependentFlip: case PMode::HwComposed: return "直接上屏";
    case PMode::LegacyCopy: return "全屏复制上屏";
    case PMode::ComposedFlip: return "经过桌面合成";
    case PMode::ComposedCopyGpu: case PMode::ComposedCopyCpu: return "窗口复制再合成";
    default: return "没认出来";
    }
}

Report analyze(const Recording& r) {
    Report R;
    const auto& inv = r.inv;
    R.minutes = r.durMs / 60000.0;

    // ---------------------------------------------------------- 帧：把补帧插出来的去掉
    std::vector<const Frame*> fr; fr.reserve(r.frames.size());
    size_t gen = 0;
    std::vector<Frame> folded; folded.reserve(r.frames.size());
    { // 有的补帧技术不报名字，但节奏认得出来：一长一短，短的几乎是 0。把短的并回前一帧
        const auto& F = r.frames; for (size_t i = 0; i < F.size(); i += 96) { size_t e = std::min(F.size(), i + 96); double av = 0; size_t nz = 0, real = 0; for (size_t j = i; j < e; ++j) if (!F[j].gen) { av += F[j].ft; ++real; } av /= std::max<size_t>(real, 1); auto tiny = [&](const Frame& x) { return x.ft < av * 0.3 && x.ft < 4; }; for (size_t j = i; j < e; ++j) nz += !F[j].gen && tiny(F[j]); bool fg = real > 40 && nz >= real * 0.4 && nz <= real * 0.86;
            for (size_t j = i; j < e; ++j) { if (F[j].gen) { ++gen; continue; } if (fg && tiny(F[j]) && !folded.empty()) { ++gen; auto& p = folded.back(); p.ft += F[j].ft; p.cpuBusy = std::max(p.cpuBusy, F[j].cpuBusy); p.gpuBusy = std::max(p.gpuBusy, F[j].gpuBusy); continue; } folded.push_back(F[j]); } } }
    for (auto& x : folded) fr.push_back(&x);
    R.frameGen = gen > r.frames.size() / 10 && gen > 100;
    R.frames = (int)fr.size();
    double sumFt = 0; for (auto* x : fr) sumFt += x->ft;
    const bool enough = fr.size() >= 300 && sumFt > 10000;

    // 采样定位
    auto sampleAt = [&](double t) -> const Sample* {
        auto it = std::lower_bound(r.samples.begin(), r.samples.end(), t, [](const Sample& s, double v) { return s.t < v; });
        if (it == r.samples.end()) return r.samples.empty() ? nullptr : &r.samples.back();
        if (it != r.samples.begin() && t - (it - 1)->t < it->t - t) --it;
        return &*it;
    };
    auto evFrom = [&](double t) { return std::lower_bound(r.events.begin(), r.events.end(), t, [](const Event& e, double v) { return e.t < v; }); };

    // ---------------------------------------------------------- 找卡顿
    std::vector<float> win; size_t head = 0; double lastTs = -1;
    std::vector<Stutter> st; std::vector<const Frame*> sf;
    {
        std::vector<float> ring(121, 0); size_t n = 0;
        std::vector<float> tmp;
        float med = 0; size_t sinceMed = 1000;
        for (size_t i = 0; i < fr.size(); ++i) {
            float ft = fr[i]->ft;
            if (n >= 30) {
                if (sinceMed >= 12) { tmp.assign(ring.begin(), ring.begin() + std::min(n, ring.size())); std::nth_element(tmp.begin(), tmp.begin() + tmp.size() / 2, tmp.end()); med = tmp[tmp.size() / 2]; sinceMed = 0; }
                if (ft >= 2 * med && ft - med >= 8) { Stutter s; s.t = fr[i]->t; s.ft = ft; s.base = med; st.push_back(s); sf.push_back(fr[i]); }
            }
            ring[n++ % ring.size()] = ft; ++sinceMed;
        }
    }
    (void)win; (void)head; (void)lastTs;

    // ---------------------------------------------------------- 逐次找原因
    const double freeLow = std::max(1500.0, inv.ramMB * 0.05);
    float usualClk = pct(r.samples, 0.6, [](const Sample& s) { return s.gpuUtil > 85 ? s.gpuClk : -1.f; });
    const double usualGame = pct(r.buckets, 0.5, [](const Bucket& b) { return b.gameMs; }) / kBucketMs;
    for (size_t k = 0; k < st.size(); ++k) {
        auto& s = st[k]; const Frame& x = *sf[k];
        double a = s.t - 1, b = s.t + s.ft + 0.5, ex = s.ft - s.base;
        const Sample* sm = sampleAt(s.t + s.ft / 2);
        struct C { std::string id, why; double share; int cap; };
        std::vector<C> c;
        double fault = 0; std::map<int, double> dpc; std::map<int, float> dpcMax; std::set<int> dpcHit; double disk = 0; float diskMB = 0; bool focus = false; std::string devName;
        for (auto it = evFrom(a - 3000); it != r.events.end() && it->t < b; ++it) {
            double o = std::min(b, it->t + it->dur) - std::max(a, it->t);
            if (it->kind == Ev::Focus) { if (it->val == 0 && it->t > a - 1500) focus = true; continue; }
            if (it->kind == Ev::Device && it->t > a - 1500) { devName = r.name(it->name); continue; }
            if (o <= 0) continue;
            if (it->kind == Ev::Dpc || it->kind == Ev::Isr) { dpc[it->name] += o; dpcMax[it->name] = std::max(dpcMax[it->name], (float)it->dur); if (it->val > 0) dpcHit.insert(it->name); }
            else if (it->kind == Ev::HardFault && it->pid) { fault = std::max(fault, std::min(o, ex * 1.2)) + 0; }
            else if (it->kind == Ev::DiskIo && it->pid) { disk = std::max(disk, o); diskMB += it->val / 1048576; }
        }
        double game = 0, bg = 0, pre = 0, tot = 0, idle = 0; std::map<int, double> hog;
        if (!r.buckets.empty()) {
            int64_t i0 = (int64_t)std::floor(a / kBucketMs), i1 = (int64_t)std::floor(b / kBucketMs);
            auto it = std::lower_bound(r.buckets.begin(), r.buckets.end(), i0, [](const Bucket& q, int64_t v) { return q.idx < v; });
            for (; it != r.buckets.end() && it->idx <= i1; ++it) {
                double w = (std::min(b, (it->idx + 1) * kBucketMs) - std::max(a, it->idx * kBucketMs)) / kBucketMs;
                game += it->gameMs * w; bg += it->bgMs * w; pre += it->preemptMs * w; idle += it->idleMs * w; hog[it->topName] += it->topMs * w; tot += kBucketMs * w;
            }
        }
        // 游戏的其他线程照常在忙，说明它没有整个停下来等硬盘：读盘多半只是同时发生
        const bool alive = tot > 0 && usualGame > 0 && game / tot > usualGame * 0.8; const double io = alive ? 0.4 : 1;
        // 切出去 / 被别的窗口抢了前台
        if (focus || (sm && !sm->fg)) { s.counted = false; s.cause = "focus"; s.conf = 3; s.why = "当时游戏不在最前面"; continue; }
        for (auto& [n, v] : dpc) if (dpcMax[n] >= 0.5 && (v >= ex * 0.15 || dpcMax[n] >= 2)) { bool hit = dpcHit.count(n); c.push_back({"driver:" + r.name(n), f(hit ? "%s 打断游戏 %s" : "%s 占住一个核心 %s，打断的不一定是游戏", r.name(n).c_str(), ms(v).c_str()), v / ex * (hit ? 1 : 0.4), hit ? 3 : 1}); }
        if (x.pso >= 5 && x.pso >= ex * 0.15) c.push_back({"shader", f("这一帧里现场编译画面效果用了 %s", ms(x.pso).c_str()), x.pso / ex, 3});
        if (fault >= ex * 0.2 && fault >= 3) {
            bool lowRam = sm && sm->ramFreeMB >= 0 && sm->ramFreeMB < freeLow;
            c.push_back({lowRam ? "ram" : "load", f("游戏停下来等硬盘把数据搬进内存 %s%s", ms(fault).c_str(), lowRam ? f("，当时只剩 %s 空闲内存", gb(sm->ramFreeMB).c_str()).c_str() : ""), fault / ex * io, alive ? 1 : 3});
        }
        if (disk >= ex * 0.3 && disk >= 5) c.push_back({"disk", f("一次硬盘读写用了 %s", ms(disk).c_str()), disk / ex * 0.9 * io, alive ? 1 : inv.gameDriveSsd == 0 ? 3 : 2});
        if (sm) {
            bool hot = sm->gpuThrottle & (0x8 | 0x20 | 0x40 | 0x80);
            if (hot && x.gpuBusy > s.ft * 0.5) c.push_back({"gputhrottle", f("显卡正在降频（%.0f 度）", sm->gpuTemp), 0.6, 3});
            else if (usualClk > 0 && sm->gpuUtil > 88 && sm->gpuClk > 0 && sm->gpuClk < usualClk * 0.75 && x.gpuBusy > s.ft * 0.5) c.push_back({"gputhrottle", f("显卡频率从平时 %.0f 掉到 %.0f MHz", usualClk, sm->gpuClk), 0.5, 2});
            if (sm->vramTotalMB > 0 && sm->vramUsedMB > sm->vramTotalMB * 0.95 && x.cpuBusy < s.ft * 0.9) c.push_back({"vram", f("显存用了 %.0f%%", 100 * sm->vramUsedMB / sm->vramTotalMB), 0.45, 2});
            if (sm->cpuLimit > 0 && sm->cpuLimit < 90 && x.cpuBusy > s.ft * 0.5) c.push_back({"cputhrottle", f("处理器被限制在 %.0f%% 速度", sm->cpuLimit), 0.5, 2});
        }
        if (tot > 0) {
            int top = -1; double tv = 0; for (auto& [n, v] : hog) if (v > tv) { tv = v; top = n; }
            int th = std::max(1, inv.threads ? inv.threads : 8);
            double busyCores = bg / tot, all = (bg + game) / tot;
            if (pre >= ex * 0.25 && pre >= 3 && top >= 0) c.push_back({"bg:" + r.name(top), f("%s 抢走处理器，游戏排队等了 %s", r.name(top).c_str(), ms(pre).c_str()), std::min(1.0, pre / ex), 3});
            else if (busyCores >= std::max(2.0, th * 0.35) && all > th * 0.85 && tv >= bg * 0.4 && top >= 0) c.push_back({"bg:" + r.name(top), f("%s 占了大约 %.0f 个核心，处理器基本用满", r.name(top).c_str(), tv / tot), 0.55, 2});
        }
        if (!devName.empty()) c.push_back({"device", f("“%s”在这一刻刚断开或重新连上", devName.c_str()), 0.5, 2});

        if (!c.empty()) {
            auto best = std::max_element(c.begin(), c.end(), [](auto& p, auto& q) { return std::min(p.share, 1.0) < std::min(q.share, 1.0); });
            s.cause = best->id; s.why = best->why;
            s.conf = std::min(best->cap, best->share >= 0.6 ? 3 : best->share >= 0.3 ? 2 : 1);
        } else if (x.cpuBusy > s.ft * 0.6) { s.cause = "gamecpu"; s.conf = r.haveKernel ? 2 : 1; s.why = f("这一帧游戏自己算了 %s", ms(x.cpuBusy).c_str()); }
        else if (x.gpuBusy > s.ft * 0.6) { s.cause = "gamegpu"; s.conf = 2; s.why = f("这一帧显卡画了 %s", ms(x.gpuBusy).c_str()); }
        else { s.cause = "unknown"; s.conf = 0; s.why = "处理器和显卡都在等，没抓到是谁让它等"; }
    }
    // 连成一片的长停顿是读图、换场景，不算卡
    for (size_t i = 0; i < st.size();) {
        if (st[i].ft < 50) { ++i; continue; }
        size_t j = i; double end = st[i].t + st[i].ft, sum = st[i].ft;
        while (j + 1 < st.size() && st[j + 1].t - end < 250) { ++j; end = st[j].t + st[j].ft; sum += st[j].ft; }
        if (sum >= 1500) for (size_t k = i; k <= j; ++k) if (st[k].cause.rfind("driver:", 0) && st[k].cause.rfind("bg:", 0) && st[k].cause != "gputhrottle") { st[k].counted = false; st[k].cause = "loading"; st[k].conf = 2; st[k].why = "连续长停顿，像是在读图或换场景"; }
        i = j + 1;
    }
    std::vector<std::pair<double, double>> skip;
    for (auto& s : st) if (!s.counted) skip.push_back({s.t, s.t + s.ft});
    for (auto& s : st) { if (s.counted) { ++R.stutters; if (s.ft >= 100) ++R.bigStutters; R.maxFt = std::max(R.maxFt, s.ft); } else ++R.skipped; }
    R.list = st;

    // ---------------------------------------------------------- 总体数字
    std::vector<float> ft; ft.reserve(fr.size()); double play = 0; double cpuB = 0, gpuB = 0;
    { size_t si = 0;
      for (auto* x : fr) {
        while (si < skip.size() && skip[si].second < x->t) ++si;
        if (si < skip.size() && x->t >= skip[si].first - 0.01) continue;
        ft.push_back(x->ft); play += x->ft;
        if (x->gpuBusy >= x->ft * 0.85) gpuB += x->ft; else if (x->cpuBusy >= x->ft * 0.75) cpuB += x->ft;
      } }
    if (!ft.empty()) {
        R.fps = (float)(1000.0 * ft.size() / play);
        auto v = ft; std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); R.medFt = v[v.size() / 2];
        // 最慢 1% 的帧的平均
        std::sort(v.begin(), v.end(), std::greater<float>()); size_t n = std::max<size_t>(1, v.size() / 100); double s = 0; for (size_t i = 0; i < n; ++i) s += v[i]; R.low1 = (float)(1000.0 * n / s);
        R.gpuBoundPct = (float)(100 * gpuB / play); R.cpuBoundPct = (float)(100 * cpuB / play);
        R.perMin = (float)(R.stutters / std::max(play / 60000.0, 0.1));
    }
    const double mins = std::max(play / 60000.0, 0.2);
    R.dispLat = pct(fr, 0.5, [](const Frame* x) { return x->dispLat; });
    { std::vector<float> c; for (auto* x : fr) if (x->click > 0 && x->click < 1000) c.push_back(x->click); R.clickN = (int)c.size(); if (c.size() >= 5) { std::nth_element(c.begin(), c.begin() + c.size() / 2, c.end()); R.clickLat = c[c.size() / 2]; } }
    int modes[8] = {}; for (auto* x : fr) ++modes[x->mode & 7];
    int mm = (int)(std::max_element(modes, modes + 8) - modes); R.mode = modeName((uint8_t)mm);
    const Monitor* mon = nullptr; for (auto& m : inv.monitors) if (m.gameOn) mon = &m; if (!mon) for (auto& m : inv.monitors) if (m.primary) mon = &m; if (!mon && !inv.monitors.empty()) mon = &inv.monitors[0];

    // ---------------------------------------------------------- 归总成原因
    std::map<std::string, Cause> cm;
    auto add = [&](const std::string& id) -> Cause& { auto& c = cm[id]; c.id = id; return c; };
    std::map<std::string, std::vector<const Stutter*>> by;
    for (auto& s : st) if (s.counted) by[s.cause].push_back(&s);
    double exAll = 0; for (auto& s : st) if (s.counted) exAll += s.ft - s.base;
    for (auto& [id, v] : by) {
        double ex = 0; float mx = 0; int hi = 0; for (auto* s : v) { ex += s->ft - s->base; mx = std::max(mx, s->ft); hi += s->conf >= 3; }
        double share = exAll > 0 ? ex / exAll : 0, rate = v.size() / mins;
        if (v.size() < 2 && mx < 100) continue;
        auto& c = add(id); c.hits = (int)v.size(); for (auto* s : v) if (c.at.size() < 400) c.at.push_back(s->t);
        c.level = (share >= 0.35 && (rate >= 1 || mx >= 150)) ? 3 : (share >= 0.15 || rate >= 1) ? 2 : 1;
        c.score = ex / mins * 1.0;
        c.conf = hi * 2 >= (int)v.size() ? 3 : (v.front()->conf <= 1 && hi == 0) ? 1 : 2;
        auto* w = *std::max_element(v.begin(), v.end(), [](auto* p, auto* q) { return p->ft < q->ft; });
        c.evidence.push_back(f("%d 次卡顿对上它，占总卡顿时间的 %.0f%%，最长一次 %s。", c.hits, share * 100, ms(mx).c_str()));
        c.evidence.push_back(f("最严重那次在第 %d 分 %02d 秒：%s。", (int)(w->t / 60000), (int)(w->t / 1000) % 60, w->why.c_str()));
        if (id.rfind("driver:", 0) == 0) {
            std::string n = id.substr(7); auto* d = drv(n);
            c.side = "驱动"; c.title = d ? f("%s占着处理器不放", d->what) : f("驱动 %s 占着处理器不放", n.c_str());
            c.what = "驱动处理硬件信号时，游戏必须停下来等。正常不到 0.1 毫秒，它拖得太久，画面和键鼠都会顿一下。";
            c.steps = {d ? d->step : f("在网上搜驱动文件名 %s，找到是哪个硬件或软件的，更新或卸载它。", n.c_str()), "更新后再录一局，看这一条还在不在。"};
        } else if (id.rfind("bg:", 0) == 0) {
            std::string n = id.substr(3);
            c.side = "后台程序"; c.title = f("后台的 %s 在抢处理器", n.c_str());
            c.what = "它在你打游戏时干活，游戏排不上队，画面就会顿。";
            c.fixes = {"close:" + n}; c.steps = {f("玩之前先退出 %s；它自带的“开机启动”也关掉。", n.c_str())};
            for (auto& s : inv.startup) if (s.enabled && has(low(s.cmd), low(n).c_str())) c.fixes.push_back("startup:" + s.id);
            if (auto* y = sys(n)) { c.fixes.clear(); c.steps = {y->step}; if (inv.gameMode == 0) c.fixes.push_back("gamemode"); }
        } else if (id == "shader") {
            c.side = "游戏"; c.title = "游戏在现场编译画面效果"; c.what = "第一次见到某个特效或场景时，游戏临时准备它，会顿一下。同一个地方第二次来通常就好了。";
            c.steps = {"如果游戏开头有“编译着色器”的进度条，等它走完再开局。", "新装显卡驱动或游戏更新后，头几局会多一些，多玩几局会减少。", "游戏设置里换一个图形接口（比如从 DX12 换到 DX11）有时能减轻。"};
        } else if (id == "ram") {
            c.side = "内存"; c.title = "内存不够用"; c.what = "内存满了，系统只好把数据挪到硬盘再挪回来，每挪一次就卡一下。";
            c.steps = {"玩之前关掉浏览器这类占内存的程序。", inv.ramMB > 0 && inv.ramMB < 17000 ? f("现在总共 %s，加到 32 GB 能从根上解决。", gb(inv.ramMB).c_str()) : "看看是哪个程序占得多。"};
            if (inv.pagefile == 0) c.steps.push_back("虚拟内存被关了，请在系统设置里改回“系统管理的大小”。");
        } else if (id == "load") {
            c.side = "游戏"; c.title = "游戏边玩边从硬盘读数据"; c.what = "走到新地方时数据还没准备好，游戏停下来等。内存是够的。";
            c.steps = {inv.gameDriveSsd == 0 ? "游戏装在机械硬盘上，挪到固态硬盘会好很多。" : "把贴图质量或视野距离调低一档。", "玩的时候别同时下载或解压东西。"};
        } else if (id == "disk") {
            c.side = "硬盘"; c.title = inv.gameDriveSsd == 0 ? "机械硬盘跟不上" : "硬盘反应慢"; c.what = "游戏要数据时硬盘迟迟不给。";
            c.steps = {inv.gameDriveSsd == 0 ? "把游戏移到固态硬盘。" : "看一下固态硬盘剩余空间，至少留一成；再检查硬盘健康状况。", "玩的时候别同时下载、解压或杀毒。"};
        } else if (id == "gputhrottle") {
            c.side = "显卡"; c.title = "显卡过热或供电不足，在降频"; c.what = "显卡为了保护自己把速度降下来，帧数跟着掉。";
            c.steps = {"清一下机箱和显卡的灰，看风扇转不转。", "笔记本垫高，插原装电源，用性能模式。", "在游戏里限制最高帧数，显卡会凉一些。"};
        } else if (id == "vram") {
            c.side = "显存"; c.title = "显存满了"; c.what = "画面素材放不下，只能在内存和显存之间来回搬。"; c.steps = {"把贴图质量调低一档，这一项最占显存。", "关掉浏览器的硬件加速或直接关浏览器。"};
        } else if (id == "cputhrottle") {
            c.side = "处理器"; c.title = "处理器被限速"; c.what = "系统、散热或供电把处理器压低了速度。"; c.steps = {"笔记本插电源，用性能模式。", "清灰、检查散热。"};
            if (inv.maxCpu >= 0 && inv.maxCpu < 100) c.steps.insert(c.steps.begin(), f("当前电源计划把处理器上限设成了 %d%%。", inv.maxCpu));
            c.fixes = {"power"};
        } else if (id == "device") {
            c.side = "外设"; c.title = "有外设在反复断开重连"; c.what = "设备重新连接时系统会顿一下。"; c.steps = {"把这个设备换个 USB 口，直接插机箱后面；换根线试试。"}; c.fixes = {"usbsuspend"};
        } else if (id == "gamecpu") {
            c.side = "游戏"; c.title = "游戏自己这一下算不过来"; c.what = "没有发现别的程序或驱动捣乱，是游戏在那一刻要算的东西特别多，比如人多、爆炸、换场景。";
            c.steps = {"把阴影、视野距离、人群密度、物理效果调低一档，这些最吃处理器。", "如果只在固定的地方卡，那是游戏本身的问题，改电脑设置没用。"}; if (c.level > 2) c.level = 2;
        } else if (id == "gamegpu") {
            c.side = "显卡"; c.title = "有些画面显卡画不过来"; c.what = "个别场景比平时重得多。"; c.steps = {"把体积光、反射、阴影、光线追踪调低一档。", "打开 DLSS、FSR 或 XeSS。"}; if (c.level > 2) c.level = 2;
        } else {
            c.side = "没查清"; c.title = "有些卡顿没找到原因"; c.what = "那一刻处理器和显卡都在等，但没抓到是谁让它们等。不硬猜。"; c.conf = 0; c.level = std::min(c.level, 2);
            c.steps = {"再录一局，看是不是还在。", "可以先关掉垂直同步和帧数限制再录一局对比。", "把诊断包导出来，里面有更细的记录。"}; c.score *= 0.6;
        }
    }

    // ---------------------------------------------------------- 整局一直慢 / 延迟大
    auto one = [&](const std::string& id, const char* side, const std::string& title, int level, int conf, double score, const std::string& what, std::vector<std::string> ev, std::vector<std::string> steps, std::vector<std::string> fixes = {}) {
        Cause c; c.id = id; c.side = side; c.title = title; c.level = level; c.conf = conf; c.score = score; c.what = what; c.evidence = std::move(ev); c.steps = std::move(steps); c.fixes = std::move(fixes); cm[id] = c;
    };
    if (mon && mon->maxHz > mon->hz + 10 && mon->hz > 0)
        one("refresh", "显示", f("显示器只跑在 %d Hz，它能到 %d Hz", mon->hz, mon->maxHz), 3, 3, 400, f("画面每 %.1f 毫秒才换一次，本来可以 %.1f 毫秒。改过来最立竿见影。", 1000.0 / mon->hz, 1000.0 / mon->maxHz),
            {f("%s 当前 %d×%d，%d Hz。", mon->name.empty() ? "显示器" : mon->name.c_str(), mon->w, mon->h, mon->hz)}, {"游戏里也看一眼：画面设置里的刷新率和帧数上限要跟着改。"}, {"refresh"});
    bool dgpu = false; std::string dname; for (auto& g : inv.gpus) if (!g.integrated) { dgpu = true; dname = g.name; }
    if (dgpu && !inv.gameGpu.empty()) for (auto& g : inv.gpus) if (g.integrated && g.name == inv.gameGpu)
        one("igpu", "显卡", "游戏跑在核显上，独显在闲着", 3, 3, 900, "核显比独显慢好几倍。", {f("实际在画的是 %s，电脑里还有 %s。", inv.gameGpu.c_str(), dname.c_str())}, {"改完要重开游戏。台式机还要确认显示器的线插在显卡上，不是主板上。"}, {"gpupref"});
    if (mon && dgpu && !inv.laptop) for (auto& g : inv.gpus) if (g.integrated && !mon->gpu.empty() && mon->gpu == g.name && !cm.count("igpu"))
        one("cable", "显示", "显示器的线插在主板上了", 2, 3, 150, "独显画好的画面要绕一道核显才能出去，多一次搬运，延迟更高。", {f("显示器接在 %s 上。", g.name.c_str())}, {"关机，把显示器的线从主板接口拔下来，插到显卡的接口上。"});
    if (inv.onBattery || inv.saver)
        one("battery", "电源", inv.saver ? "正开着省电模式" : "在用电池玩", 3, 3, 350, "用电池或省电模式时，处理器和显卡都会被压低速度。", {}, {"插上原装电源再玩。"}, {"power"});
    else if (inv.maxCpu >= 0 && inv.maxCpu < 100 && !cm.count("cputhrottle"))
        one("maxcpu", "电源", f("电源计划把处理器限制在 %d%%", inv.maxCpu), 2, 3, 120, "这个设置会关掉睿频，单核性能明显下降。", {f("当前电源计划：%s。", inv.plan.c_str())}, {}, {"power"});
    else if (inv.overlay == "最佳能效" || low(inv.planGuid).rfind("a1841308", 0) == 0)
        one("maxcpu", "电源", "电源模式是省电的", 2, 3, 100, "省电模式下处理器提速慢，团战这种突然加重的时刻容易掉帧。", {f("当前：%s %s。", inv.plan.c_str(), inv.overlay.c_str())}, {}, {"power"});

    if (enough) {
        double tgt = mon && mon->hz ? mon->hz : 60;
        if (R.fps < tgt * 0.85 && R.gpuBoundPct >= 50)
            one("gpubound", "显卡", "显卡一直满载，帧数上不去", R.fps < 60 ? 3 : 2, 3, (tgt - R.fps) * 1.2, "大部分时间都在等显卡画完。显卡满载时，画面还会排队，点了鼠标要过一会儿才看到反应。",
                {f("平均 %.0f 帧，%.0f%% 的时间卡在显卡上。", R.fps, R.gpuBoundPct)}, {"先降阴影、反射、体积光、抗锯齿，这几项最省。", "打开 DLSS、FSR 或 XeSS，选“质量”或“平衡”。", "游戏里有 NVIDIA Reflex 或 AMD Anti-Lag 就打开，专治排队。"});
        else if (R.fps < tgt * 0.85 && R.cpuBoundPct >= 50)
            one("cpubound", "处理器", "处理器跟不上，帧数上不去", R.fps < 60 ? 3 : 2, 2, (tgt - R.fps) * 1.1, "显卡有余力，是游戏的计算部分慢。这时降分辨率没有用。",
                {f("平均 %.0f 帧，%.0f%% 的时间卡在处理器上，显卡在等。", R.fps, R.cpuBoundPct)}, {"降阴影、视野距离、人群密度、物理效果。", "关掉后台程序。", inv.sticks.size() == 1 ? "内存只插了一条，加一条同样的组成双通道，处理器吃紧的游戏提升最大。" : "确认主板 BIOS 里开了内存的 XMP 或 EXPO。"});
        else if (R.gpuBoundPct >= 70)
            one("gpuqueue", "显卡", "显卡满载，画面在排队", 2, 2, 45, "帧数够高，但显卡一直满着，画好的帧要排队，手感会比帧数看上去慢。", {f("%.0f%% 的时间显卡是满的。", R.gpuBoundPct)}, {"游戏里打开 NVIDIA Reflex 或 AMD Anti-Lag。", f("没有的话，把帧数上限设成比平均低一点，比如 %d。", (int)(R.fps * 0.93 / 5) * 5)});
        // 垂直同步
        int vs = 0, sy = 0; for (auto* x : fr) { if (x->sync >= 0) { ++sy; vs += x->sync >= 1; } }
        if (sy > 200 && vs > sy * 0.7 && mon && mon->hz && R.dispLat > 1000.0 / mon->hz * 2.2)
            one("vsync", "显示", "垂直同步让画面多等了好几拍", 2, 2, R.dispLat * 1.5, "画好的帧要等显示器的节拍，排队的帧越多越慢。", {f("从准备一帧到送上屏幕，平均 %.0f 毫秒，相当于 %.1f 次刷新。", R.dispLat, R.dispLat / (1000.0 / mon->hz))},
                {"在游戏里关掉垂直同步。介意画面撕裂的话，打开 G-SYNC 或 FreeSync，再把帧数限制在刷新率减 3。"});
        if ((mm == (int)PMode::ComposedCopyGpu || mm == (int)PMode::ComposedCopyCpu || mm == (int)PMode::ComposedFlip) && modes[mm] > (int)fr.size() / 2) {
            bool copy = mm != (int)PMode::ComposedFlip; float w = mon && mon->hz ? 1000.f / mon->hz : 16.7f;
            std::vector<std::string> fx; if (copy && inv.build >= 22000 && inv.winGameOpt == 0) fx = {"wingameopt"};
            one("composed", "显示", "窗口模式多绕了一道桌面合成", copy ? 2 : 1, 3, w * (copy ? 6 : 3), f("画面没有直接上屏，要先和桌面拼在一起，通常多等一次刷新，约 %.0f 毫秒。", w), {f("%.0f%% 的帧是“%s”。", 100.0 * modes[mm] / fr.size(), modeName((uint8_t)mm))},
                {"游戏里把显示模式改成“全屏”，不要用“窗口”。", "同时关掉盖在游戏上面的悬浮窗、录屏提示。"}, fx);
        }
    }
    // 显卡整局过热
    { int hot = 0, n = 0; float mt = 0; for (auto& s : r.samples) if (s.gpuTemp > 0) { ++n; mt = std::max(mt, s.gpuTemp); hot += (s.gpuThrottle & (0x20 | 0x40 | 0x8 | 0x80)) != 0; }
      if (n > 20 && hot > n * 0.15 && !cm.count("gputhrottle")) one("gputhrottle", "显卡", "显卡过热或供电不足，在降频", 2, 3, 130, "显卡为了保护自己把速度降下来。", {f("%.0f%% 的时间在降频，最高 %.0f 度。", 100.0 * hot / n, mt)}, {"清灰、看风扇，笔记本垫高。", "在游戏里限制最高帧数。"}); }
    if (cm.count("gputhrottle")) { float mt = 0; for (auto& s : r.samples) mt = std::max(mt, s.gpuTemp); if (mt > 0) cm["gputhrottle"].evidence.push_back(f("这一局显卡最高 %.0f 度。", mt)); }
    // 处理器限速
    { int lim = 0, n = 0; float mn = 100; for (auto& s : r.samples) if (s.cpuLimit > 0) { ++n; if (s.cpuLimit < 90) { ++lim; mn = std::min(mn, s.cpuLimit); } }
      if (n > 20 && lim > n * 0.15 && !cm.count("cputhrottle") && !cm.count("maxcpu") && !cm.count("battery")) one("cputhrottle", "处理器", "处理器被限速", 2, 2, 110, "系统、散热或供电把处理器压低了速度。", {f("%.0f%% 的时间被限速，最低到 %.0f%%。", 100.0 * lim / n, mn)}, {"清灰、检查散热；笔记本插原装电源并用性能模式。"}, {"power"}); }
    // 内存
    { float mn = 1e9; for (auto& s : r.samples) if (s.ramFreeMB >= 0) mn = std::min(mn, s.ramFreeMB);
      if (mn < freeLow && cm.count("ram")) {} else if (mn < freeLow) { std::vector<std::string> st2 = {"玩之前关掉浏览器这类占内存的程序。"}; if (inv.ramMB > 0 && inv.ramMB < 17000) st2.push_back("加内存能从根上解决。"); one("ram", "内存", "内存快见底了", 1, 2, 25, "这一局还没直接造成卡顿，但再紧一点就会。", {f("最少时只剩 %s。", gb(mn).c_str())}, st2); }
      else if (mn < 1e8) R.good.push_back(f("内存够用，最少时还剩 %s", gb(mn).c_str())); }
    if (inv.sticks.size() == 1 && !inv.laptop && inv.ramSlots >= 2) one("ramsingle", "内存", "内存只插了一条", 1, 2, R.cpuBoundPct > 40 ? 60 : 20, "单条内存的带宽只有两条的一半，吃处理器的游戏最低帧会差一截。", {f("%s 一条，主板有 %d 个插槽。", gb(inv.sticks[0].sizeMB).c_str(), inv.ramSlots)}, {"加一条同容量、同频率的，插到主板说明书标的双通道位置。"});
    if (!inv.sticks.empty()) { auto& s = inv.sticks[0]; if (s.ratedMhz > 0 && s.mhz > 0 && s.mhz < s.ratedMhz * 0.9) one("xmp", "内存", f("内存没跑到标称速度：%d，应该是 %d", s.mhz, s.ratedMhz), 1, 2, R.cpuBoundPct > 40 ? 65 : 22, "内存默认按保守速度跑，要在主板里开一下。", {}, {"开机按 Del 进主板 BIOS，打开 XMP（英特尔）或 EXPO（AMD）。改完如果不稳定，改回来就行。"}); }
    // 显存
    { float mx = 0, tot = 0; for (auto& s : r.samples) if (s.vramTotalMB > 0) { mx = std::max(mx, s.vramUsedMB); tot = s.vramTotalMB; }
      if (tot > 0) { if (mx < tot * 0.9) R.good.push_back(f("显存够用，最多用了 %s，总共 %s", gb(mx).c_str(), gb(tot).c_str())); else if (!cm.count("vram")) one("vram", "显存", "显存快满了", 1, 2, 28, "再高一点就会开始来回搬数据。", {f("最多用了 %s，总共 %s。", gb(mx).c_str(), gb(tot).c_str())}, {"把贴图质量调低一档。"}); } }
    // 系统设置
    if (inv.gameDvr == 1) one("dvr", "系统", "Windows 在后台一直录屏", 1, 2, 30, "“后台录制”会一直占用显卡的编码器和硬盘。不用回放的话可以关。", {}, {}, {"dvr"});
    if (inv.gameMode == 0) one("gamemode", "系统", "游戏模式是关着的", 1, 2, 12, "打开后，系统更新和通知会给游戏让路。", {}, {}, {"gamemode"});
    // 系统日志
    for (auto& h : inv.logs) {
        if (h.kind == "tdr" && h.count) one("tdr", "显卡", "显卡驱动最近崩溃重启过", h.count >= 3 ? 3 : 2, 3, 90 + h.count * 20, "每次崩溃画面会黑一下或卡死几秒。", {f("最近 14 天 %d 次，最后一次 %s。", h.count, h.last.c_str())}, {"清洁安装显卡驱动。", "如果显卡超过频，先恢复默认。", "还不行就检查显卡供电线有没有插紧。"});
        if (h.kind == "whea" && h.count) one("whea", "硬件", "系统记录到硬件报错", h.count >= 5 ? 2 : 1, 2, 40 + std::min(h.count, 20), "多半是超频或内存设置太激进，也可能是显卡没插紧。", {f("最近 14 天 %d 次，最后一次 %s。", h.count, h.last.c_str())}, {"处理器、内存、显卡都恢复默认频率，看还有没有新的报错。"});
        if (h.kind == "disk" && h.count) one("diskerr", "硬盘", "硬盘最近有读写错误", h.count >= 3 ? 3 : 2, 3, 120, "硬盘可能快坏了，请先备份重要文件。", {f("最近 14 天 %d 次，最后一次 %s。", h.count, h.last.c_str())}, {"先备份，再用硬盘厂家的工具查健康状况，换一根数据线试试。"});
        if (h.kind == "cpucap" && h.count && !cm.count("cputhrottle")) one("cpucap", "处理器", "主板固件多次压低处理器速度", 1, 2, 24, "通常是散热或供电到顶了。", {f("最近 14 天 %d 次。", h.count)}, {"清灰，检查散热器有没有装紧；笔记本用原装电源。"});
    }
    // 启动项
    { int en = 0; for (auto& s : inv.startup) en += s.enabled; if (en >= 8) { Cause c; c.id = "startup"; c.side = "启动项"; c.title = f("开机自动启动的程序有 %d 个", en); c.level = 1; c.conf = 2; c.score = 14; c.what = "多数在后台待着，不一定影响游戏，但会占内存，也可能突然开始更新。下面由你挑，关掉的随时能开回来。"; c.fixes = {"startuplist"}; cm[c.id] = c; } else if (!inv.startup.empty()) R.good.push_back(f("开机启动的程序不多，%d 个", en)); }

    // ---------------------------------------------------------- 鼠标
    const auto& in = r.input;
    std::vector<const MouseGap*> own; int pcGap = 0; std::string pcWhy;
    for (auto& g : in.gaps) {
        double t1 = g.t + g.dur; float d = 0; int dn = -1;
        for (auto it = evFrom(g.t - 5); it != r.events.end() && it->t < t1; ++it) if (it->kind == Ev::Dpc || it->kind == Ev::Isr) if (it->dur > d) { d = (float)it->dur; dn = it->name; }
        double busy = 0, idle = 0; { int64_t i0 = (int64_t)(g.t / kBucketMs), i1 = (int64_t)(t1 / kBucketMs); auto it = std::lower_bound(r.buckets.begin(), r.buckets.end(), i0, [](const Bucket& q, int64_t v) { return q.idx < v; }); for (; it != r.buckets.end() && it->idx <= i1; ++it) { busy += it->gameMs + it->bgMs; idle += it->idleMs; } }
        bool full = busy + idle > 0 && idle < (busy + idle) * 0.04;
        if (d >= std::max(2.0f, g.dur * 0.3f)) { ++pcGap; pcWhy = r.name(dn) + " 占住处理器"; }
        else if (full) { ++pcGap; if (pcWhy.empty()) pcWhy = "处理器那一刻全满"; }
        else own.push_back(&g);
    }
    R.mgMouse = (int)own.size(); R.mgPc = pcGap;
    auto lostFocus = [&](const Event& e) { return e.kind == Ev::Focus && e.val == 0 && r.name(e.name) != "本软件" && e.t < r.durMs - 5000; };   // 最后切出来点结束的那次不算
    for (auto& e : r.events) if (lostFocus(e)) ++R.mgFocus;
    for (auto& s : st) if (s.counted && s.ft >= 40) ++R.mgFrame;
    std::string link; std::string mname; for (auto& d : inv.devices) if (d.kind == "mouse") { if (link.empty() || d.link != "usb") { link = d.link; mname = d.name; } }
    const bool wireless = link == "bluetooth" || link == "receiver";
    double mvMin = std::max(in.movingSec / 60.0, 0.25);
    if (own.size() >= 3) {
        float mx = 0; for (auto* g : own) mx = std::max(mx, g->dur);
        double rate = own.size() / mvMin; Cause c; c.id = "mousegap"; c.side = "鼠标"; c.level = rate >= 4 || mx > 100 ? 3 : rate >= 1 ? 2 : 1; c.conf = in.haveEtw ? 3 : 2; c.score = 60 + rate * 25;
        c.title = "鼠标划到一半，信号断了"; c.what = "你的手还在动，鼠标却有一小段时间没有把动作送到电脑。这不是游戏掉帧，是鼠标到电脑这一段的问题。";
        c.evidence = {f("划动途中断了 %d 次，最长 %s，断开前后都在快速移动。", (int)own.size(), ms(mx).c_str()), f("当时处理器和驱动都不忙，可以排除电脑来不及处理。")};
        if (link == "bluetooth") { c.evidence.push_back("这个鼠标是蓝牙连接。"); c.steps = {"蓝牙不适合打游戏：换成鼠标自带的 2.4G 接收器，或者插线。"}; }
        else c.steps = {wireless ? "先充电或换电池；接收器用延长线放到鼠标旁边，离机箱后面的 USB 3.0（蓝色）口和移动硬盘远一点。" : "如果是无线鼠标：先充电，接收器用延长线放到鼠标旁边，离 USB 3.0（蓝色）口远一点。如果是有线：换一个机箱后面的 USB 口，看看线有没有折过。", "不要插在扩展坞、显示器或键盘上。", "还断的话，借一只鼠标打一局对比，就知道是不是鼠标坏了。"};
        c.fixes = {}; if (inv.usbSuspend == 1) c.fixes = {"usbsuspend"};
        for (auto* g : own) if (c.at.size() < 400) c.at.push_back(g->t); c.hits = (int)own.size(); cm[c.id] = c;
    }
    if (pcGap >= 3) one("mousepc", "鼠标", "鼠标动作送到了，电脑没来得及处理", 2, 2, 50 + pcGap * 3, "这些时刻鼠标没问题，是电脑被别的事占住了。先解决占住处理器的那一条。", {f("有 %d 次，例如：%s。", pcGap, pcWhy.c_str())}, {"先处理上面和驱动、后台程序有关的原因，这一条会跟着好。"});
    if (in.hz > 0 && in.hz <= 130 && in.haveEtw) one("mousehz", "鼠标", f("鼠标每秒只汇报 %.0f 次", in.hz), 2, 2, 55, f("相当于平均多等 %.0f 毫秒。游戏鼠标一般是 1000 次。", 500.0 / in.hz), {}, {"打开鼠标厂家的软件，把“回报率”或“轮询率”调到 1000 Hz。", link == "bluetooth" ? "蓝牙连接最高只有这个水平，换成接收器或插线。" : "没有软件的话，看鼠标底部有没有切换按钮。"});
    if (in.haveEtw && in.unstablePct > 12 && in.hz >= 500 && !cm.count("mousegap")) one("mousejit", "鼠标", "鼠标汇报的节奏不稳", 1, 2, 26, "间隔忽长忽短，快速甩枪时手感会发飘。", {f("%.0f%% 的间隔明显偏长。", in.unstablePct)}, {"换一个直接连主板的 USB 口。", in.hz >= 4000 ? "回报率开到 4000 以上很吃处理器，先降到 1000 对比一局。" : "无线鼠标把接收器放近一点。"});
    if (inv.mouseAccel == 1) one("accel", "鼠标", "Windows 的“提高指针精确度”开着", 1, 2, 24, "这是鼠标加速：手移动得快慢不同，指针走的距离就不同，肌肉记忆练不准。用原始输入的游戏不受影响，其他游戏会。", {}, {}, {"accel"});
    if (in.dblClickChatter >= 3 && in.dblClickChatter * 200 >= in.clicks) one("mouseclick", "鼠标", f("鼠标%s会自己连击", in.chatterButton.c_str()), 2, in.dblClickChatter >= 8 ? 3 : 2, 58, "松开后几毫秒又按下，人手做不到，是微动开关老化。", {f("%u 次，最短只隔 %.0f 毫秒。", in.dblClickChatter, in.minClickGapMs)}, {"在保修期内直接换新。", "鼠标软件里有“按键去抖”就调高一点。", "先在“键鼠自测”里单独点几十下确认。"});
    // ---------------------------------------------------------- 键盘
    if (!in.keys.empty() && in.keys[0].chatter >= 3 && in.keys[0].chatter * 250 >= in.keys[0].presses) {
        Cause c; c.id = "keychatter"; c.side = "键盘"; c.level = in.keys[0].chatter >= 10 ? 3 : 2; c.conf = in.keys[0].chatter >= 8 ? 3 : 2; c.score = 65 + in.keys[0].chatter; c.title = "键盘有按键会自己多按一下";
        c.what = "按一下，电脑收到两下。间隔短到人手做不到，是按键开关老化或进灰。";
        for (auto& k : in.keys) if (k.chatter >= 2 && c.evidence.size() < 4) c.evidence.push_back(f("%s：按了 %u 次，多出来 %u 次，最短只隔 %.0f 毫秒。", k.key.c_str(), k.presses, k.chatter, k.minGapMs));
        c.steps = {"拔下键帽，用气吹清灰；轴能换的键盘换一颗轴。", "键盘软件里有“去抖”或“防连击”就调高 5 到 10 毫秒。", "如果是带“快速触发”的磁轴键盘，把触发行程调深一点。", "先在“键鼠自测”里单独按这个键确认。"}; cm[c.id] = c;
    }
    if (inv.filterOn == 1) one("filterkeys", "键盘", "Windows 的“筛选键”开着，会吃掉按键", 3, 3, 500, "这个辅助功能会忽略短促或重复的按键，打游戏时就是“按了没反应”。", {}, {}, {"filterkeys"});
    if (inv.stickyOn == 1) one("sticky", "键盘", "Windows 的“粘滞键”开着", 2, 3, 200, "按一下 Shift 或 Ctrl 会被当成一直按着，技能和移动会乱。", {}, {}, {"stickykeys"});
    else if (inv.stickyKey == 1) { bool hit = in.shiftBurst > 0; one("stickykey", "键盘", hit ? "连按 Shift 会弹出粘滞键，把你切出游戏" : "连按 5 次 Shift 会弹出粘滞键", hit ? 2 : 1, hit ? 2 : 3, hit ? 60 : 15, "弹窗会抢走键盘，那一刻按什么都没反应。", hit ? std::vector<std::string>{f("这一局有 %u 次在 2.5 秒内连按了 5 下 Shift。", in.shiftBurst)} : std::vector<std::string>{}, {}, {"stickykeys"}); }
    if (R.mgFocus > 0) {
        int byWin = 0; std::map<std::string, int> who; for (auto& e : r.events) if (lostFocus(e)) { ++who[r.name(e.name)]; for (double w : in.winKeyAt) if (e.t > w - 50 && e.t < w + 800) { ++byWin; break; } }
        std::string top; int tn = 0; for (auto& [n, c] : who) if (c > tn) { tn = c; top = n; }
        int other = R.mgFocus - byWin;
        if (byWin >= 1) one("winkey", "键盘", "误触 Win 键，切出了游戏", 2, 3, 40 + byWin * 15, "切出去的那几秒，键盘鼠标都不归游戏管。", {f("有 %d 次刚按完 Win 键就离开了游戏。", byWin)}, {"游戏键盘一般有“游戏模式”或“锁 Win”键，多为 Fn+Win，打开它。", "没有的话，在键盘软件里把 Win 键关掉。"});
        if (other >= 2 && !top.empty()) one("focus", "键盘", f("%s 抢走了键盘鼠标", top.c_str()), 2, 2, 30 + other * 10, "有别的窗口跳到了游戏前面，那一刻按键会打到别的程序里。如果是你自己切出去的，可以不管这一条。", {f("这一局离开游戏 %d 次，最多的是 %s。", R.mgFocus, top.c_str())}, {sys(top) ? std::string(sys(top)->step) : f("玩之前退出 %s，或者关掉它的弹窗通知。", top.c_str())}, sys(top) ? std::vector<std::string>{} : std::vector<std::string>{"close:" + top});
    }
    if (inv.imeChinese && inv.layouts <= 1) one("ime", "键盘", "只有中文输入法，按键可能被它接走", 1, 1, 18, "中文状态下按字母会先进输入法，角色就不动。Shift 键还会来回切换中英文。", {"电脑里没有装英文键盘。"}, {"在 Windows 设置，时间和语言，语言和区域里添加“英语（美国）”，进游戏前按 Win+空格 切过去。", "或者进游戏后先按一下 Shift，看到“英”再玩。"});

    // ---------------------------------------------------------- 网络（只看本机收到的，不往外发）
    const auto& nt = r.net;
    { int weak = 0, wn = 0, roam = 0; float ws = 101; for (auto& s : r.samples) if (s.wifiSignal >= 0) { ++wn; if (s.wifiSignal < 50) ++weak; ws = std::min(ws, s.wifiSignal); }
      for (auto& e : r.events) roam += e.kind == Ev::WifiRoam;
      uint32_t err = 0, drop = 0; if (r.samples.size() > 1) { err = r.samples.back().nicErr - r.samples.front().nicErr; drop = r.samples.back().nicDrop - r.samples.front().nicDrop; }
      std::vector<const NetGap*> ng; for (auto& g : nt.gaps) { bool frz = false; for (auto& s : st) if (s.ft > 100 && s.t < g.t + g.dur && s.t + s.ft > g.t) frz = true; if (!frz) ng.push_back(&g); }
      int all = 0; float mx = 0; for (auto* g : ng) { all += g->otherPkts == 0; mx = std::max(mx, g->dur); }
      bool gw = false, gwBad = false; { int b = 0, n = 0; for (auto& s : r.samples) if (s.gatewayMs > -1.5f ? s.gatewayMs >= 0 : true) { if (s.gatewayMs == -1) continue; ++n; b += s.gatewayMs == -2 || s.gatewayMs > 30; } gw = n > 20; gwBad = gw && b > n * 0.03; }
      if (ng.size() >= 2 || (ng.size() == 1 && mx > 1000)) {
        Cause c; c.id = "netgap"; c.side = "网络"; c.level = mx > 800 || ng.size() / mins > 1 ? 3 : 2; c.score = 70 + ng.size() / mins * 30 + mx / 20; c.hits = (int)ng.size(); for (auto* g : ng) if (c.at.size() < 400) c.at.push_back(g->t);
        c.title = "服务器的消息中途断过"; c.what = "这几下你会看到人物瞬移、打中了没伤害、技能放不出。画面帧数是正常的，所以不是显卡的事。";
        c.evidence = {f("平时每 %.0f 毫秒左右来一次消息，有 %d 次突然断开，最长 %s。", nt.baseMs, (int)ng.size(), ms(mx).c_str())};
        if (inv.wifi && (weak > wn * 0.1 || roam)) { c.conf = 3; c.evidence.push_back(roam ? f("期间 Wi-Fi 切换过 %d 次热点。", roam) : f("Wi-Fi 信号最低只有 %.0f%%。", ws)); c.steps = {"插网线，这一条最管用。", "插不了线就连 5 GHz 或 6 GHz 的那个 Wi-Fi，离路由器近一点。"}; }
        else if (err + drop > 20) { c.conf = 2; c.evidence.push_back(f("网卡丢弃或出错 %u 个包。", err + drop)); c.steps = {"换一根网线，换路由器上的另一个口。", "更新网卡驱动。"}; }
        else if (gwBad) { c.conf = 2; c.evidence.push_back("同一时间电脑到家里路由器也不稳。"); c.steps = {"问题在家里：重启路由器，插网线试。"}; }
        else { c.conf = 2; c.evidence.push_back(gw ? "电脑到家里路由器是稳的，问题在路由器外面：宽带或游戏服务器。这两个我分不清。" : "电脑这边的网卡没有报错。是家里宽带还是游戏服务器，只看本机分不清。"); c.steps = {"换手机热点打一局：不断了就是家里宽带的问题，还断就是游戏服务器或线路的问题。", inv.wifi ? "用 Wi-Fi 的话，先插网线试一局。" : "玩的时候让家里人别同时下载、看直播。"}; }
        cm[c.id] = c;
      } else if (nt.have) R.good.push_back(f("游戏的网络消息没有断过，平均每秒收到 %.0f 次", nt.rxPerSec));
      if (inv.wifi && wn > 20 && weak > wn * 0.2 && !cm.count("netgap")) one("wifi", "网络", "Wi-Fi 信号偏弱", 2, 2, 40, "这一局没断，但弱信号很容易突然延迟变高。", {f("%.0f%% 的时间信号低于一半，最低 %.0f%%。", 100.0 * weak / wn, ws)}, {"插网线，或者连 5 GHz 的 Wi-Fi 并靠近路由器。"});
      float rt = pct(r.samples, 0.9, [](const Sample& s) { return s.tcpRetransPct; });
      if (rt > 3) one("retrans", "网络", "网络在丢包", 2, 2, 45, "有不少数据要重发才送到。", {f("最差的那一成时间里，%.0f%% 的数据要重发。", rt)}, {inv.wifi ? "先插网线试一局。" : "换网线，重启路由器。"});
      for (auto& h : nt.hogs) if (h.second > mins * 60 * 0.6) { std::string id = "nethog:" + h.first; one(id, "网络", f("%s 在占用网速", h.first.c_str()), 2, 2, 42, "下载或上传会把线路挤满，游戏的消息要排队。", {f("这一局它用了 %s 流量。", gb(h.second).c_str())}, {sys(h.first) ? std::string(sys(h.first)->step) : f("玩之前暂停或退出 %s。", h.first.c_str())}, sys(h.first) ? std::vector<std::string>{} : std::vector<std::string>{"close:" + h.first}); break; }
    }

    // ---------------------------------------------------------- 从点击到看见，一段一段
    if (in.hz > 0 && in.haveEtw) R.chain.push_back({"鼠标汇报", 500.f / in.hz, f("每秒 %.0f 次，平均等半个间隔", in.hz)});
    if (enough) {
        float fm = pct(fr, 0.5, [](const Frame* x) { return x->ft; }), q = pct(fr, 0.5, [](const Frame* x) { return x->gpuLat; }), gb2 = pct(fr, 0.5, [](const Frame* x) { return x->gpuBusy; });
        R.chain.push_back({"等下一帧", fm / 2, "动作要等游戏开始算新的一帧，平均等半帧"});
        R.chain.push_back({"游戏计算和排队", std::max(0.f, q), "到显卡开始动手为止"});
        R.chain.push_back({"显卡绘制", std::max(0.f, gb2), ""});
        if (R.dispLat > 0) R.chain.push_back({"等着上屏", std::max(0.f, R.dispLat - q - gb2), R.mode});
        if (mon && mon->hz) R.chain.push_back({"显示器扫描", 500.f / mon->hz, f("%d Hz，按扫到屏幕中间估算；面板自身的响应测不到", mon->hz), false});
    }

    // ---------------------------------------------------------- 排序、下结论
    for (auto& [k, c] : cm) R.causes.push_back(c);
    std::sort(R.causes.begin(), R.causes.end(), [](auto& a, auto& b) { return a.level != b.level ? a.level > b.level : a.score > b.score; });
    if (enough) {
        if (R.stutters == 0) R.good.push_back("画面没有卡顿");
        if (!r.drivers.empty() && r.haveKernel) { float mx = 0; for (auto& d : r.drivers) mx = std::max(mx, d.maxMs); bool any = false; for (auto& c : R.causes) any |= c.id.rfind("driver:", 0) == 0; if (!any) R.good.push_back(f("驱动没有拖后腿，最长一次占用 %s", ms(mx).c_str())); }
        if (mon && !cm.count("refresh")) R.good.push_back(f("显示器已经跑在最高的 %d Hz", mon->hz));
    }
    if (in.haveEtw && in.movingSec > 20 && own.empty()) R.good.push_back(f("鼠标没有断过，每秒汇报约 %.0f 次", in.hz));
    if (in.keyPresses > 100 && !cm.count("keychatter")) R.good.push_back("键盘没有多按的毛病");

    if (!r.havePresent) R.unknown.push_back("没有录到画面数据，卡顿这部分没法判断");
    else if (!enough) R.unknown.push_back(f("画面只录到 %.0f 秒，太短，卡顿的结论不可靠", sumFt / 1000));
    if (!r.haveKernel) R.unknown.push_back("没能打开系统底层记录，驱动、后台抢占这类原因这次看不到");
    if (!in.haveEtw && in.reports) R.unknown.push_back("鼠标的精确节奏没读到，断信号的判断只能算参考");
    if (r.inv.gpus.size() && pct(r.samples, 0.5, [](const Sample& s) { return s.gpuTemp; }) <= 0) R.unknown.push_back("显卡温度没读到");
    if (!in.reports && !in.keyPresses && R.minutes > 0.3) R.unknown.push_back("没有收到鼠标和键盘的数据，这部分没法判断");
    if (!nt.have) R.unknown.push_back("没有看到游戏的联网数据，单机游戏这样是正常的");
    else R.unknown.push_back("你到游戏服务器的延迟（Ping）不在这里：软件不联网，请看游戏里自带的数字");
    R.unknown.push_back("鼠标按键和显示器面板自身的延迟，要用专门的仪器才能测");
    if (r.simulated) R.unknown.push_back("这一份是模拟数据，用来演示，不是你的电脑");

    int l3 = 0, l2 = 0; for (auto& c : R.causes) { l3 += c.level == 3; l2 += c.level == 2; }
    R.ok = enough || !R.causes.empty();
    R.grade = l3 ? 3 : l2 ? 2 : R.causes.empty() ? 0 : 1;
    // 画面没录到或太短时，绝不能说“没问题”
    if (!enough && R.grade == 1) { R.headline = r.havePresent ? "画面录得太短，还判断不了卡不卡" : "没录到画面，这次判断不了卡不卡"; R.sub = r.havePresent ? "让它开着，正常打几分钟再结束。下面是顺带看到的几处设置。" : "去“设置”里点“开始自检”，看看是哪一路没读到。下面是顺带看到的几处设置。"; return R; }
    if (!enough && R.causes.empty()) { R.headline = "这次录到的内容太少，下不了结论"; R.sub = "让它开着，正常打几分钟再结束。"; R.grade = 0; return R; }
    if (R.grade == 0) { R.headline = "这一局很顺，没查出问题"; R.sub = enough ? f("平均 %.0f 帧，没有明显卡顿。", R.fps) : ""; return R; }
    if (R.grade == 1) R.headline = "整体没问题，有几处可以更好"; else R.headline = R.causes[0].title;
    if (enough) {
        if (R.stutters) R.sub = f("平均 %.0f 帧，每分钟卡 %.1f 次，最长一次停了 %s。", R.fps, R.perMin, ms(R.maxFt).c_str());
        else R.sub = f("平均 %.0f 帧，画面没有卡顿。", R.fps);
    }
    return R;
}

} // namespace kzn
