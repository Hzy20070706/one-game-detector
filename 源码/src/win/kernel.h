#pragma once
// 系统底层记录：驱动中断、线程切换、硬盘、缺页、网络包到达。只记时间、大小和程序名。
#include "../core/model.h"
#include "../core/meters.h"
#include <windows.h>
#include <evntcons.h>
#include <evntrace.h>
#include <atomic>
#include <mutex>
#include <thread>

namespace kzn {

class KernelTrace {
public:
    ~KernelTrace() { stop(); }
    bool start(std::string& err);
    void stop();
    void setTarget(uint32_t pid) { target_ = pid; }
    void setClock(int64_t t0, double k) { t0_ = t0; k_ = k; }
    // 取走攒下的事件和处理器格子（线程安全）
    void drain(Recording& r, bool all);
    void drivers(std::vector<DriverStat>& out);
    std::function<std::string(uint32_t)> procName;       // PID → 程序名
    std::function<void(double t, uint64_t flow, bool udp, bool recv, uint32_t bytes, uint32_t pid)> onNet;
    std::map<std::string, std::string> diag();
    void onEvent(const EVENT_RECORD& r);
    void addDriver(uint64_t base, uint64_t size, const std::string& name);
    static void stopStale();
private:
    struct Cpu { uint32_t tid = 0, pid = 0; int64_t since = 0; bool ok = false; };
    struct Open { Bucket b; std::unordered_map<uint32_t, float> bg; };
    struct Raw { Event e; uint32_t namePid = 0; std::string name; };
    void account(Cpu& c, int64_t end);
    Open& at(int64_t i) { auto& o = open_[i]; o.b.idx = i; if (i > maxI_) maxI_ = i; return o; }
    void close(int64_t before);
    int driverId(const std::string& n);
    int resolve(uint64_t a);
    std::atomic<uint32_t> target_{0}; int64_t t0_ = 0; double k_ = 1e-4;
    TRACEHANDLE h_ = 0, c_ = INVALID_PROCESSTRACE_HANDLE; std::thread th_; std::wstring name_; ULONG mode_ = 0;
    std::vector<Cpu> cpus_; std::unordered_map<uint32_t, uint32_t> tid2pid_; std::unordered_map<uint32_t, int64_t> preempt_;
    std::map<int64_t, Open> open_; int64_t maxI_ = -1;
    std::map<uint64_t, std::pair<uint64_t, int>> mods_; uint64_t lastA_ = 0; int lastId_ = 0;
    std::mutex mx_; std::vector<Raw> ev_; std::vector<Open> done_; std::vector<DriverStat> drv_{{"未知驱动"}}; std::unordered_map<std::string, int> drvId_;
    std::atomic<uint64_t> n_{0}, nDpc_{0}, nCs_{0}, nDisk_{0}, nFault_{0}, nNet_{0}, nUnres_{0}, nBad_{0}, lost_{0}; uint32_t sinceClose_ = 0;
    std::string how_;
};

} // namespace kzn
