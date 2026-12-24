#pragma once
// 键盘、鼠标、网络的在线计量器：只看“什么时候来的”，不留内容。
#include "model.h"
#include <deque>
#include <functional>

namespace kzn {

class MouseMeter {
public:
    // 时间来自系统内核记录：一次读取一条，不带位移
    void onRead(double t);
    // 普通通道：带位移。Win11 会把后台程序收到的这一路限速合并，所以有 onRead 时只拿它算速度
    void onMove(double t, int dx, int dy);
    void onButton(double t, int button, bool down);
    void finish();
    void fill(InputStats& out) const;
    double lastMove() const { return lastMove_; }
    float speedAt(double t) const;       // 计数/毫秒
private:
    void report(double t);
    void judge(bool all);
    struct Mv { double t; float d; };
    struct Pending { double t0, t1; int before; };
    bool etw_ = false;
    std::deque<Mv> mv_;                  // 最近 2 秒的位移
    std::deque<double> rec_;             // 最近的回报时刻
    std::deque<Pending> pend_;
    std::vector<uint32_t> hist_ = std::vector<uint32_t>(4000, 0); // 25 微秒一格，到 100 毫秒
    uint64_t n_ = 0, inBurst_ = 0, slow_ = 0;
    double last_ = -1, lastMove_ = -1, moving_ = 0, nominal_ = 0;
    float worst_ = 0;
    std::vector<MouseGap> gaps_;
    struct Btn { double down = -1e9, up = -1e9; uint32_t n = 0, bad = 0; float minGap = 1e9f; } btn_[5];
    void updateNominal();
};

class KeyMeter {
public:
    // vk 只在内存里用来分辨“是不是同一个键”
    void onKey(double t, int vk, bool down);
    void fill(InputStats& out, const std::function<std::string(int)>& keyName) const;
    static constexpr double kChatterMs = 30.0;
private:
    struct K { double down = -1e9, up = -1e9; bool held = false; uint32_t n = 0, bad = 0; float minGap = 1e9f; };
    std::unordered_map<int, K> k_;
    uint32_t total_ = 0, win_ = 0, caps_ = 0, shiftBurst_ = 0;
    std::vector<double> winAt_;
    std::deque<double> shift_;
};

class NetMeter {
public:
    void onPacket(double t, uint64_t flow, bool udp, bool recv, uint32_t bytes);
    void onOther(double t, const std::string& proc, uint32_t bytes, bool recv);
    void finish(double end);
    void fill(NetStats& out) const;
private:
    struct Flow {
        bool udp = false; uint64_t rx = 0, tx = 0; double last = -1, lastTx = -1; double first = 0;
        std::deque<double> recent; std::vector<uint32_t> hist = std::vector<uint32_t>(2000, 0); // 0.5 ms
        struct G { double t; float dur, base; uint32_t other; bool sending; double confirmBy; int after; bool ok; };
        std::vector<G> gaps;
    };
    std::unordered_map<uint64_t, Flow> f_;
    std::unordered_map<std::string, double> hog_;
    std::deque<double> other_;
};

} // namespace kzn
