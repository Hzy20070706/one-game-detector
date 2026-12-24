#include "meters.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace kzn {

// ---------------------------------------------------------------- 鼠标
void MouseMeter::onRead(double t) { if (!etw_) { etw_ = true; rec_.clear(); last_ = -1; std::fill(hist_.begin(), hist_.end(), 0); n_ = inBurst_ = slow_ = 0; pend_.clear(); gaps_.clear(); moving_ = 0; worst_ = 0; } report(t); }

void MouseMeter::onMove(double t, int dx, int dy) {
    if (dx == 0 && dy == 0) return;
    mv_.push_back({t, (float)std::hypot(dx, dy)});
    while (!mv_.empty() && mv_.front().t < t - 8000) mv_.pop_front();
    lastMove_ = t;
    if (!etw_) report(t);
    judge(false);
}

float MouseMeter::speedAt(double t) const {
    double d = 0;
    for (auto it = mv_.rbegin(); it != mv_.rend(); ++it) { if (it->t > t) continue; if (it->t < t - 40) break; d += it->d; }
    return (float)(d / 40.0);
}

void MouseMeter::updateNominal() {
    uint64_t tot = 0; for (int i = 0; i < 1200; ++i) tot += hist_[i];
    if (tot < 50) return;
    uint64_t c = 0;
    for (int i = 0; i < 1200; ++i) { c += hist_[i]; if (c * 2 >= tot) { nominal_ = (i + 0.5) * 0.025; return; } }
}

void MouseMeter::report(double t) {
    ++n_;
    if (last_ >= 0) {
        double d = t - last_;
        if (d < 0) return;
        if (d < 100) {
            // 前 40 毫秒里来得够密，才算“正在划”
            int before = 0;
            for (auto it = rec_.rbegin(); it != rec_.rend() && *it > last_ - 40; ++it) ++before;
            double nom = nominal_ > 0 ? nominal_ : 1.0;
            int need = nominal_ > 0 ? std::max(3, (int)(40.0 / nom * 0.5)) : 3;
            if (before >= std::min(need, 20)) {
                int bin = std::min((int)(d / 0.025), 3999);
                ++hist_[bin];
                ++inBurst_;
                moving_ += d;
                if (nominal_ > 0 && d > std::max(nominal_ * 1.9, nominal_ + 0.35)) ++slow_;
            }
        }
        if (nominal_ > 0 && d > std::max(nominal_ * 6, 12.0) && d < 400) {
            int before = 0;
            for (auto it = rec_.rbegin(); it != rec_.rend() && *it > last_ - 50; ++it) ++before;
            if (before >= std::max(3, (int)(50 / nominal_ * 0.5))) pend_.push_back({last_, t, before});
        }
    }
    last_ = t;
    rec_.push_back(t);
    while (!rec_.empty() && rec_.front() < t - 600) rec_.pop_front();
    if ((n_ & 255) == 0) updateNominal();
    judge(false);
}

void MouseMeter::judge(bool all) {
    while (!pend_.empty()) {
        auto p = pend_.front();
        if (!all && last_ < p.t1 + 120) return;
        pend_.pop_front();
        // 断开之后马上又密集地来，说明手没停
        int after = 0; for (double r : rec_) if (r >= p.t1 && r < p.t1 + 50) ++after;
        if (after < std::max(3, (int)(50 / std::max(nominal_, 0.1) * 0.5))) continue;
        // 断开前后都在快速移动才算：手不可能在这么短的时间里停下又恢复到原速
        double a = 0, b = 0;
        for (auto& m : mv_) {
            if (m.t > p.t0 - 30 && m.t <= p.t0 + 8.5) a += m.d;
            else if (m.t >= p.t1 && m.t < p.t1 + 30) b += m.d;
        }
        a /= 30; b /= 30;
        if (mv_.empty()) continue;
        if (a < 1.2 || b < 1.2) continue;
        float dur = (float)(p.t1 - p.t0);
        worst_ = std::max(worst_, dur);
        if (gaps_.size() < 5000) gaps_.push_back({p.t0, dur, (float)a, (float)b});
    }
}

void MouseMeter::onButton(double t, int b, bool down) {
    if (b < 0 || b > 4) return;
    auto& k = btn_[b];
    if (down) {
        ++k.n;
        double g = t - k.up;
        if (g >= 0 && g < 40) { ++k.bad; k.minGap = std::min(k.minGap, (float)g); }
        k.down = t;
    } else k.up = t;
}

void MouseMeter::finish() { updateNominal(); judge(true); }

void MouseMeter::fill(InputStats& o) const {
    o.haveEtw = etw_; o.reports = n_; o.movingSec = moving_ / 1000.0;
    o.hz = nominal_ > 0 ? (float)(1000.0 / nominal_) : 0;
    // 贴到标准档位
    for (float s : {125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f}) if (o.hz > s * 0.85f && o.hz < s * 1.2f) o.hz = s;
    o.unstablePct = inBurst_ ? 100.f * slow_ / inBurst_ : 0;
    o.worstMs = worst_; o.gaps = gaps_;
    static const char* nm[5] = {"左键", "右键", "中键", "侧键一", "侧键二"};
    uint32_t best = 0; o.clicks = 0; o.dblClickChatter = 0;
    for (int i = 0; i < 5; ++i) {
        o.clicks += btn_[i].n; o.dblClickChatter += btn_[i].bad;
        if (btn_[i].bad > best) { best = btn_[i].bad; o.chatterButton = nm[i]; o.minClickGapMs = btn_[i].minGap; }
    }
}

// ---------------------------------------------------------------- 键盘
void KeyMeter::onKey(double t, int vk, bool down) {
    auto& k = k_[vk];
    if (!down) { if (k.held) { k.held = false; k.up = t; } return; }
    if (k.held) return;                       // 按住不放时系统自己重复的，不算
    k.held = true; ++k.n; ++total_;
    double g = t - k.up;
    if (g >= 0 && g < kChatterMs) { ++k.bad; k.minGap = std::min(k.minGap, (float)g); }
    k.down = t;
    if (vk == 0x5B || vk == 0x5C) { ++win_; if (winAt_.size() < 500) winAt_.push_back(t); }
    if (vk == 0x14) ++caps_;
    if (vk == 0x10 || vk == 0xA0 || vk == 0xA1) {
        shift_.push_back(t);
        while (!shift_.empty() && shift_.front() < t - 2500) shift_.pop_front();
        if (shift_.size() >= 5) { ++shiftBurst_; shift_.clear(); }
    } else shift_.clear();
}

void KeyMeter::fill(InputStats& o, const std::function<std::string(int)>& nm) const {
    o.keyPresses = total_; o.winKey = win_; o.capsLock = caps_; o.shiftBurst = shiftBurst_; o.winKeyAt = winAt_;
    o.keys.clear();
    for (auto& [vk, k] : k_) if (k.bad >= 1) o.keys.push_back({nm(vk), k.n, k.bad, k.minGap});
    std::sort(o.keys.begin(), o.keys.end(), [](auto& a, auto& b) { return a.chatter > b.chatter; });
    if (o.keys.size() > 12) o.keys.resize(12);
}

// ---------------------------------------------------------------- 网络
void NetMeter::onPacket(double t, uint64_t id, bool udp, bool recv, uint32_t) {
    auto& f = f_[id];
    if (!f.rx && !f.tx) { f.udp = udp; f.first = t; }
    if (!recv) { ++f.tx; f.lastTx = t; return; }
    ++f.rx;
    for (auto it = f.gaps.rbegin(); it != f.gaps.rend() && !it->ok && t < it->confirmBy; ++it) if (++it->after >= 8) it->ok = true;
    if (f.last >= 0) {
        double d = t - f.last;
        if (d >= 0 && d < 1000) ++f.hist[std::min((int)(d * 2), 1999)];
        while (!f.recent.empty() && f.recent.front() < f.last - 2000) f.recent.pop_front();
        double rate = f.recent.size() / 2.0;  // 断开之前两秒的平均来包速度
        if (rate >= 10 && d > std::max(150.0, 6 * 1000.0 / rate) && d < 20000 && f.gaps.size() < 2000) {
            uint32_t oth = 0; for (double x : other_) if (x > f.last + d * 0.1 && x < t - d * 0.1) ++oth;
            f.gaps.push_back({f.last, (float)d, (float)(1000.0 / rate), oth, f.lastTx > f.last + d * 0.5, t + 2000, 0, false});
        }
    }
    f.last = t;
    f.recent.push_back(t);
}

void NetMeter::onOther(double t, const std::string& p, uint32_t bytes, bool recv) {
    hog_[p] += bytes / 1048576.0;
    if (recv) { other_.push_back(t); while (!other_.empty() && other_.front() < t - 20000) other_.pop_front(); }
}

void NetMeter::finish(double) {}

void NetMeter::fill(NetStats& o) const {
    const Flow* best = nullptr;
    for (auto& [k, f] : f_) if (!best || f.rx > best->rx * (f.udp == best->udp ? 1 : f.udp ? 0.3 : 3)) best = &f;
    for (auto& [k, f] : f_) { o.rxPkts += f.rx; o.txPkts += f.tx; }
    for (auto& [k, v] : hog_) if (v >= 1) o.hogs.push_back({k, v});
    std::sort(o.hogs.begin(), o.hogs.end(), [](auto& a, auto& b) { return a.second > b.second; });
    if (o.hogs.size() > 6) o.hogs.resize(6);
    if (!best || best->rx < 200) return;
    double span = (best->last - best->first) / 1000.0;
    if (span < 10) return;
    o.have = true; o.proto = best->udp ? "UDP" : "TCP";
    o.rxPerSec = (float)(best->rx / span);
    uint64_t tot = 0, c = 0; for (auto h : best->hist) tot += h;
    for (int i = 0; i < 2000; ++i) { c += best->hist[i]; if (c * 2 >= tot) { o.baseMs = (i + 0.5f) / 2; break; } }
    std::vector<std::pair<float, uint32_t>> dev;
    for (int i = 0; i < 2000; ++i) if (best->hist[i]) dev.push_back({std::fabs((i + 0.5f) / 2 - o.baseMs), best->hist[i]});
    std::sort(dev.begin(), dev.end()); c = 0;
    for (auto& [d, n] : dev) { c += n; if (c * 10 >= tot * 9) { o.jitterMs = d; break; } }
    for (auto& g : best->gaps) if (g.ok) o.gaps.push_back({g.t, g.dur, g.base, g.other, g.sending});
}

} // namespace kzn
