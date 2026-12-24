// 事件字段的位置参照微软公开的 MOF 定义，并对照了 FrameScope（MIT，© 2026 KaroqDave）的做法。
#include "kernel.h"
#include <psapi.h>
#include <tlhelp32.h>
#include <cstring>

namespace kzn {
namespace {
constexpr GUID gPerf = {0xce1dbfb4, 0x137e, 0x4da6, {0x87, 0xb0, 0x3f, 0x59, 0xaa, 0x10, 0x2c, 0xbc}};
constexpr GUID gFault = {0x3d6fa8d3, 0xfe05, 0x11d0, {0x9d, 0xda, 0x00, 0xc0, 0x4f, 0xd7, 0xba, 0x7c}};
constexpr GUID gDisk = {0x3d6fa8d4, 0xfe05, 0x11d0, {0x9d, 0xda, 0x00, 0xc0, 0x4f, 0xd7, 0xba, 0x7c}};
constexpr GUID gThread = {0x3d6fa8d1, 0xfe05, 0x11d0, {0x9d, 0xda, 0x00, 0xc0, 0x4f, 0xd7, 0xba, 0x7c}};
constexpr GUID gImage = {0x2cb15d1d, 0x5fc1, 0x11d2, {0xab, 0xe1, 0x00, 0xa0, 0xc9, 0x11, 0xf5, 0x18}};
constexpr GUID gTcp = {0x9a280ac0, 0xc8e0, 0x11d1, {0x84, 0xe2, 0x00, 0xc0, 0x4f, 0xb9, 0x98, 0xa2}};
constexpr GUID gUdp = {0xbf3a50c5, 0xa9c9, 0x4988, {0xa0, 0x05, 0x2d, 0xf0, 0xb7, 0xc8, 0x0f, 0x80}};
constexpr GUID gMine = {0x5b1f9e52, 0x3c07, 0x4e0b, {0x9b, 0x4d, 0x21, 0x7c, 0x0a, 0x6e, 0x55, 0x13}};
constexpr GUID gNtKernel = {0x9e814aad, 0x3204, 0x11d2, {0x9a, 0x82, 0x00, 0x60, 0x08, 0xa8, 0x69, 0x39}};
constexpr wchar_t kMine[] = L"KaZaiNa-Kernel";

template <class T> T rd(const uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }

struct Props { alignas(8) uint8_t b[sizeof(EVENT_TRACE_PROPERTIES) + 1024]{}; EVENT_TRACE_PROPERTIES* p() { return (EVENT_TRACE_PROPERTIES*)b; }
    Props(const GUID& g, ULONG mode, ULONG flags) { auto* q = p(); q->Wnode.BufferSize = sizeof b; q->Wnode.Flags = WNODE_FLAG_TRACED_GUID; q->Wnode.ClientContext = 1; q->Wnode.Guid = g; q->LogFileMode = mode; q->EnableFlags = flags; q->BufferSize = 256; q->MinimumBuffers = 64; q->MaximumBuffers = 256; q->FlushTimer = 1; q->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES); } };

void privilege(const wchar_t* n) {
    HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return;
    TOKEN_PRIVILEGES tp{}; tp.PrivilegeCount = 1;
    if (LookupPrivilegeValueW(nullptr, n, &tp.Privileges[0].Luid)) { tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(t, FALSE, &tp, sizeof tp, nullptr, nullptr); }
    CloseHandle(t);
}
std::string narrow(const wchar_t* s, size_t max) { int n = (int)wcsnlen(s, max); if (!n) return {}; int m = WideCharToMultiByte(CP_UTF8, 0, s, n, nullptr, 0, nullptr, nullptr); std::string o(m, 0); WideCharToMultiByte(CP_UTF8, 0, s, n, o.data(), m, nullptr, nullptr); return o; }
std::string base(const std::string& p) { auto i = p.find_last_of("\\/"); return i == std::string::npos ? p : p.substr(i + 1); }
} // namespace

void KernelTrace::stopStale() { for (auto* n : {kMine, L"KaZaiNa-Present"}) { Props p(GUID{}, 0, 0); ControlTraceW(0, n, p.p(), EVENT_TRACE_CONTROL_STOP); } }

int KernelTrace::driverId(const std::string& n) { auto [it, ins] = drvId_.try_emplace(n, (int)drv_.size()); if (ins) { drv_.push_back({}); drv_.back().name = n; } return it->second; }
void KernelTrace::addDriver(uint64_t b, uint64_t size, const std::string& n) { std::lock_guard g(mx_); mods_[b] = {b + size, driverId(n)}; lastA_ = 0; }

int KernelTrace::resolve(uint64_t a) {
    if (a == lastA_) return lastId_;
    int id = 0; auto it = mods_.upper_bound(a); if (it != mods_.begin()) { --it; if (a < it->second.first) id = it->second.second; }
    lastA_ = a; return lastId_ = id;
}

void KernelTrace::account(Cpu& c, int64_t end) {
    if (end <= c.since) return;
    double a = (c.since - t0_) * k_, b = (end - t0_) * k_; if (b <= 0) return; if (a < 0) a = 0;
    if (b - a > 2000) a = b - 2000;
    uint32_t tg = target_;
    for (int64_t i = (int64_t)(a / kBucketMs); i * kBucketMs < b; ++i) {
        float d = (float)(std::min(b, (i + 1) * kBucketMs) - std::max(a, i * kBucketMs)); auto& o = at(i);
        if (c.tid == 0) o.b.idleMs += d; else if (tg && c.pid == tg) o.b.gameMs += d; else { o.b.bgMs += d; o.bg[c.pid] += d; }
    }
}

void KernelTrace::close(int64_t before) {
    std::lock_guard g(mx_);
    while (!open_.empty() && open_.begin()->first < before) { done_.push_back(std::move(open_.begin()->second)); open_.erase(open_.begin()); }
}

void KernelTrace::onEvent(const EVENT_RECORD& r) {
    const auto& h = r.EventHeader; auto op = h.EventDescriptor.Opcode; auto* d = (const uint8_t*)r.UserData; size_t len = r.UserDataLength;
    if (!d) return; ++n_;
    const int64_t q = h.TimeStamp.QuadPart; const double t = (q - t0_) * k_;
    if (IsEqualGUID(h.ProviderId, gPerf)) {
        bool isr = op == 67; if (!isr && op != 66 && op != 68 && op != 69) return;
        if (len < 16) { ++nBad_; return; }
        int64_t dt = q - rd<int64_t>(d); if (dt < 0 || dt * k_ > 1000) { ++nBad_; return; }
        ++nDpc_; double ms = dt * k_; uint64_t a = rd<uint64_t>(d + 8);
        int id; { // 模块表只在开头和加载驱动时改，锁很少撞上
            std::lock_guard g(mx_); id = resolve(a); auto& s = drv_[id]; ++s.n; s.totalMs += ms; s.maxMs = std::max(s.maxMs, (float)ms); s.over1ms += ms >= 1;
            if (!id) ++nUnres_;
            if (ms >= 0.25 && t >= 0) { Raw e; e.e = {t - ms, ms, isr ? Ev::Isr : Ev::Dpc}; { size_t c = r.BufferContext.ProcessorNumber; e.e.val = target_ && c < cpus_.size() && cpus_[c].pid == target_ ? 1.f : 0.f; } /* 打断的是不是游戏自己的线程 */ e.name = drv_[id].name; ev_.push_back(std::move(e)); }
        }
        if (t >= 0 && ms > 0.02) at((int64_t)(t / kBucketMs)).b.intMs += (float)ms;
        return;
    }
    if (IsEqualGUID(h.ProviderId, gThread)) {
        if (op == 36) {
            if (len < 16) { ++nBad_; return; }
            ++nCs_; size_t c = r.BufferContext.ProcessorNumber; if (c >= cpus_.size()) cpus_.resize(c + 1);
            uint32_t nt = rd<uint32_t>(d), ot = rd<uint32_t>(d + 4); int8_t oldState = (int8_t)d[14]; auto& cs = cpus_[c]; uint32_t tg = target_;
            if (cs.ok) account(cs, q);
            // 旧线程还想继续跑（Ready/Standby）却被换下：从现在起它在排队
            if (tg && ot) { auto it = tid2pid_.find(ot); if (it != tid2pid_.end() && it->second == tg && (oldState == 1 || oldState == 3)) preempt_[ot] = q; }
            uint32_t np = 0; if (nt) { auto it = tid2pid_.find(nt); if (it != tid2pid_.end()) np = it->second; }
            if (tg && np == tg) { auto it = preempt_.find(nt); if (it != preempt_.end()) {
                double a = (it->second - t0_) * k_; preempt_.erase(it);
                if (t - a > 0.2 && t - a < 2000 && a >= 0) for (int64_t i = (int64_t)(a / kBucketMs); i * kBucketMs < t; ++i) at(i).b.preemptMs += (float)(std::min(t, (i + 1) * kBucketMs) - std::max(a, i * kBucketMs)); } }
            cs = {nt, np, q, true};
            if ((++sinceClose_ & 0x7ff) == 0) close(maxI_ - 100);
            return;
        }
        if (len < 8) return; uint32_t p = rd<uint32_t>(d), tid = rd<uint32_t>(d + 4);
        if (op == 1 || op == 3) tid2pid_[tid] = p; else if (op == 2 || op == 4) { tid2pid_.erase(tid); preempt_.erase(tid); }
        return;
    }
    if (IsEqualGUID(h.ProviderId, gUdp) || IsEqualGUID(h.ProviderId, gTcp)) {
        bool udp = IsEqualGUID(h.ProviderId, gUdp), v6 = op == 26 || op == 27, recv = op == 11 || op == 27; if (!recv && op != 10 && op != 26) return;
        size_t need = v6 ? 4 + 4 + 32 + 4 : 20; if (len < need) { ++nBad_; return; } ++nNet_;
        uint32_t pid = rd<uint32_t>(d), size = rd<uint32_t>(d + 4);
        // 地址只混成一个编号用来分辨“是不是同一条连接”，不保存
        auto end = [&](size_t a, size_t al, size_t po) { uint64_t f = 1469598103934665603ull; for (size_t i = a; i < a + al; ++i) f = (f ^ d[i]) * 1099511628211ull; for (size_t i = po; i < po + 2; ++i) f = (f ^ d[i]) * 1099511628211ull; return f; };
        size_t al = v6 ? 16 : 4; uint64_t f = end(8, al, 8 + 2 * al) + end(8 + al, al, 10 + 2 * al); // 收和发算同一条
        if (onNet && t >= 0) onNet(t, f, udp, recv, size, pid);
        return;
    }
    if (IsEqualGUID(h.ProviderId, gFault) && op == 32) {
        if (len < 40) { ++nBad_; return; }
        int64_t a = rd<int64_t>(d); if (a > q || (q - a) * k_ > 10000) { ++nBad_; return; } ++nFault_;
        uint32_t tid = rd<uint32_t>(d + 32), bytes = rd<uint32_t>(d + 36); auto it = tid2pid_.find(tid); uint32_t p = it == tid2pid_.end() ? 0 : it->second;
        double ms = (q - a) * k_; if (p == target_ && target_ && ms >= 0.3 && t >= 0) { Raw e; e.e = {t - ms, ms, Ev::HardFault, p, (float)bytes}; std::lock_guard g(mx_); ev_.push_back(std::move(e)); }
        return;
    }
    if (IsEqualGUID(h.ProviderId, gDisk) && (op == 10 || op == 11)) {
        if (len < 48) { ++nBad_; return; } int64_t resp = rd<int64_t>(d + 40); if (resp < 0 || resp * k_ > 60000) { ++nBad_; return; } ++nDisk_;
        uint32_t tid = len >= 52 ? rd<uint32_t>(d + 48) : 0; auto it = tid2pid_.find(tid); uint32_t p = it == tid2pid_.end() ? 0 : it->second; double ms = resp * k_;
        if (ms >= 3 && t >= 0 && p) { Raw e; e.e = {t - ms, ms, Ev::DiskIo, p, (float)rd<uint32_t>(d + 8), (float)(op == 11)}; e.namePid = p; std::lock_guard g(mx_); ev_.push_back(std::move(e)); }
        return;
    }
    if (IsEqualGUID(h.ProviderId, gImage)) {
        if (len < 58 || (op != 10 && op != 3)) return; uint64_t b = rd<uint64_t>(d); if (!(b >> 63)) return;
        addDriver(b, rd<uint64_t>(d + 8), base(narrow((const wchar_t*)(d + 56), (len - 56) / 2)));
    }
}

bool KernelTrace::start(std::string& err) {
    privilege(SE_SYSTEM_PROFILE_NAME); privilege(SE_DEBUG_NAME);
    // 先把已经加载的驱动记下来，免得错过开头
    std::vector<LPVOID> m(2048); DWORD need = 0;
    if (EnumDeviceDrivers(m.data(), (DWORD)(m.size() * sizeof(LPVOID)), &need)) {
        std::vector<uint64_t> a; for (size_t i = 0; i < std::min<size_t>(m.size(), need / sizeof(LPVOID)); ++i) if (m[i]) a.push_back((uint64_t)m[i]);
        std::sort(a.begin(), a.end());
        for (size_t i = 0; i < a.size(); ++i) { wchar_t n[260]; if (GetDeviceDriverBaseNameW((LPVOID)a[i], n, 260)) addDriver(a[i], std::min<uint64_t>(i + 1 < a.size() ? a[i + 1] - a[i] : 0x4000000, 0x8000000), narrow(n, 260)); }
    }
    { HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 e{sizeof e}; if (s != INVALID_HANDLE_VALUE) { for (BOOL k = Thread32First(s, &e); k; k = Thread32Next(s, &e)) tid2pid_[e.th32ThreadID] = e.th32OwnerProcessID; CloseHandle(s); } }
    ULONG fl = EVENT_TRACE_FLAG_DPC | EVENT_TRACE_FLAG_INTERRUPT | EVENT_TRACE_FLAG_THREAD | EVENT_TRACE_FLAG_CSWITCH | EVENT_TRACE_FLAG_IMAGE_LOAD | EVENT_TRACE_FLAG_MEMORY_HARD_FAULTS | EVENT_TRACE_FLAG_DISK_IO | EVENT_TRACE_FLAG_NETWORK_TCPIP;
    auto go = [&](const wchar_t* n, const GUID& g, ULONG mode) { Props s(g, mode, 0); if (g == gMine) ControlTraceW(0, n, s.p(), EVENT_TRACE_CONTROL_STOP); Props p(g, mode, fl); ULONG e = StartTraceW(&h_, n, p.p()); if (e == ERROR_SUCCESS) { name_ = n; mode_ = mode; } return e; };
    ULONG e = go(kMine, gMine, EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE); how_ = "独立系统会话";
    if (e != ERROR_SUCCESS) { ULONG e2 = go(L"NT Kernel Logger", gNtKernel, EVENT_TRACE_REAL_TIME_MODE); how_ = "NT Kernel Logger"; if (e2 != ERROR_SUCCESS) { h_ = 0; err = e == ERROR_ACCESS_DENIED ? "系统不允许（代码 5）。请右键用管理员身份运行；已经是的话，多半是安全软件拦了" : "系统拒绝了底层记录，代码 " + std::to_string(e) + "/" + std::to_string(e2); return false; } }
    EVENT_TRACE_LOGFILEW lf{}; lf.LoggerName = name_.data(); lf.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP; lf.Context = this;
    lf.EventRecordCallback = [](PEVENT_RECORD r) { ((KernelTrace*)r->UserContext)->onEvent(*r); };
    c_ = OpenTraceW(&lf);
    if (c_ == INVALID_PROCESSTRACE_HANDLE) { err = "底层记录打不开，代码 " + std::to_string(GetLastError()); Props p(gMine, mode_, 0); ControlTraceW(h_, nullptr, p.p(), EVENT_TRACE_CONTROL_STOP); h_ = 0; return false; }
    th_ = std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); ProcessTrace(&c_, 1, nullptr, nullptr); });
    return true;
}
void KernelTrace::stop() {
    if (!h_) return;
    Props p(gMine, mode_, 0); if (ControlTraceW(h_, nullptr, p.p(), EVENT_TRACE_CONTROL_STOP) == ERROR_SUCCESS) lost_ = p.p()->EventsLost + p.p()->RealTimeBuffersLost;
    h_ = 0; if (th_.joinable()) th_.join(); CloseTrace(c_); c_ = INVALID_PROCESSTRACE_HANDLE; close(INT64_MAX);
}
void KernelTrace::drain(Recording& r, bool all) {
    if (all) close(INT64_MAX);
    std::vector<Raw> e; std::vector<Open> b; { std::lock_guard g(mx_); e.swap(ev_); b.swap(done_); }
    for (auto& x : e) { if (x.namePid && procName) x.name = procName(x.namePid); if (!x.name.empty()) x.e.name = r.nameId(x.name); r.events.push_back(x.e); }
    for (auto& o : b) { uint32_t top = 0; for (auto& [p, v] : o.bg) if (v > o.b.topMs) { o.b.topMs = v; top = p; } if (o.b.topMs > 0.5f) { std::string n = top == 4 ? "Windows 系统内核" : procName ? procName(top) : ""; if (n.empty()) n = "已退出的程序"; o.b.topName = r.nameId(n); } r.buckets.push_back(o.b); }
}
void KernelTrace::drivers(std::vector<DriverStat>& out) { std::lock_guard g(mx_); out.clear(); for (auto& d : drv_) if (d.n) out.push_back(d); std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.maxMs > b.maxMs; }); if (out.size() > 25) out.resize(25); }
std::map<std::string, std::string> KernelTrace::diag() {
    std::map<std::string, std::string> m; auto s = [](uint64_t v) { return std::to_string(v); };
    m["底层记录"] = how_; m["底层事件总数"] = s(n_); m["驱动中断"] = s(nDpc_); m["没认出的驱动"] = s(nUnres_); m["线程切换"] = s(nCs_); m["硬盘读写"] = s(nDisk_); m["缺页"] = s(nFault_); m["网络包"] = s(nNet_); m["格式不对的"] = s(nBad_); m["丢掉的底层事件"] = s(lost_); m["认识的线程"] = s(tid2pid_.size()); return m;
}

} // namespace kzn
