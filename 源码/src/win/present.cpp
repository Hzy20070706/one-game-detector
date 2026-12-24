#include "../../third_party/PresentData/PresentMonTraceConsumer.hpp"
#include "../../third_party/PresentData/PresentMonTraceSession.hpp"
#include "../../third_party/PresentData/ETW/Microsoft_Windows_Win32k.h"
#include "present.h"
#include <process.h>

namespace kzn {
static PresentTracker* g_tracker = nullptr;
static const wchar_t kName[] = L"KaZaiNa-Present";

PresentTracker::PresentTracker() : pm_(std::make_unique<PMTraceConsumer>()), ss_(std::make_unique<PMTraceSession>()) {
    pm_->mTrackDisplay = true; pm_->mTrackGPU = true; pm_->mTrackInput = true; pm_->mTrackFrameType = true;
    pm_->mTrackD3D12ShaderCompilation = true;
    ss_->mPMConsumer = pm_.get();
    g_tracker = this;
    KznEventHook = [](EVENT_RECORD* r) { PresentTracker::hook(r); };
}
PresentTracker::~PresentTracker() { stopLive(); if (g_tracker == this) { g_tracker = nullptr; KznEventHook = nullptr; } }

void PresentTracker::hook(void* p) {
    auto r = (EVENT_RECORD*)p; auto* g = g_tracker; if (!g || !g->onMouseRead) return;
    if (r->EventHeader.EventDescriptor.Id != Microsoft_Windows_Win32k::InputDeviceRead_Stop::Id || r->EventHeader.ProviderId != Microsoft_Windows_Win32k::GUID) return;
    EventDataDesc d[] = {{L"DeviceType"}}; uint32_t n = 1;
    g->pm_->mMetadata.GetEventData(r, d, &n);
    if (n == 1 && d[0].GetData<uint32_t>() == 0) g->onMouseRead(r->EventHeader.TimeStamp.QuadPart);
}

bool PresentTracker::startLive(std::string& err) {
    StopNamedTraceSession(kName);
    LARGE_INTEGER fr; QueryPerformanceFrequency(&fr); pm_->mDeferralTimeLimit = fr.QuadPart * 2;
    ULONG s = ss_->Start(nullptr, kName);
    if (s != ERROR_SUCCESS) { err = s == ERROR_ACCESS_DENIED ? "系统不允许（代码 5）。请右键用管理员身份运行；已经是的话，多半是安全软件拦了" : "系统拒绝了画面记录，代码 " + std::to_string(s); return false; }
    th_ = (HANDLE)_beginthreadex(nullptr, 0, [](void* p) -> unsigned {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        TRACEHANDLE h = ((PMTraceSession*)p)->mTraceHandle; ProcessTrace(&h, 1, nullptr, nullptr); return 0; }, ss_.get(), 0, nullptr);
    return true;
}
void PresentTracker::stopLive() {
    if (!th_) return;
    ss_->Stop(); lost_ = ss_->mNumEventsLost;
    WaitForSingleObject(th_, 8000); CloseHandle(th_); th_ = nullptr;
}

void PresentTracker::handle(PresentEvent& p, int64_t t0, double k, std::vector<Frame>& out) {
    if (p.IsLost || p.PresentFailed) return;
    if (p.Runtime == Runtime::Other && p.PresentMode == PresentMode::Unknown) return;
    const uint64_t key = p.SwapChainAddress ^ ((uint64_t)p.ProcessId << 40); auto& c = chains_[key];
    auto D = [&](uint64_t a, uint64_t b) { return a && b ? (float)(((int64_t)(b - a)) * k) : 0.f; };
    uint64_t stop = p.PresentStartTime + p.TimeInPresent;
    if (!c.lastStart || p.PresentStartTime < c.lastStart) { c.lastStart = p.PresentStartTime; c.lastStop = stop; c.lastReady = p.ReadyTime; return; }
    uint64_t start = c.lastStop;             // 上一帧交完，这一帧开始准备
    bool gen = false; uint64_t shown = 0;
    for (auto& [ft, q] : p.Displayed) { if (!shown) { shown = q; gen = ft == FrameType::Intel_XEFG || ft == FrameType::AMD_AFMF || ft == FrameType::AMD_FSR_FG || ft == FrameType::Repeated; } else if (gen && (ft == FrameType::Application || ft == FrameType::NotSet)) { shown = q; gen = false; } }
    Frame f;
    f.t = (int64_t)(start - t0) * k; f.cpuBusy = std::max(0.f, D(start, p.PresentStartTime)); f.cpuWait = (float)(p.TimeInPresent * k); f.ft = f.cpuBusy + f.cpuWait;
    f.gpuLat = p.GPUStartTime ? std::max(0.f, D(start, p.GPUStartTime)) : 0;
    f.gpuBusy = (float)(p.GPUDuration * k);
    f.gpuWait = p.GPUStartTime && p.ReadyTime > p.GPUStartTime ? std::max(0.f, D(p.GPUStartTime, p.ReadyTime) - f.gpuBusy) : 0;
    f.pso = (float)(p.InterPresentPsoStats().busyQpc * k);
    f.sync = (int8_t)std::clamp(p.SyncInterval, -1, 4); f.tearing = p.SupportsTearing; f.gen = gen; f.chain = (uint32_t)(key ^ (key >> 32));
    switch (p.PresentMode) {
    case PresentMode::Hardware_Legacy_Flip: f.mode = (uint8_t)PMode::LegacyFlip; break;
    case PresentMode::Hardware_Legacy_Copy_To_Front_Buffer: f.mode = (uint8_t)PMode::LegacyCopy; break;
    case PresentMode::Hardware_Independent_Flip: f.mode = (uint8_t)PMode::IndependentFlip; break;
    case PresentMode::Composed_Flip: f.mode = (uint8_t)PMode::ComposedFlip; break;
    case PresentMode::Composed_Copy_GPU_GDI: f.mode = (uint8_t)PMode::ComposedCopyGpu; break;
    case PresentMode::Composed_Copy_CPU_GDI: f.mode = (uint8_t)PMode::ComposedCopyCpu; break;
    case PresentMode::Hardware_Composed_Independent_Flip: f.mode = (uint8_t)PMode::HwComposed; break;
    default: f.mode = 0;
    }
    if (shown && p.FinalState == PresentResult::Presented) {
        f.dispLat = D(start, shown);
        if (p.MouseClickTime && p.MouseClickTime < shown) f.click = D(p.MouseClickTime, shown);
        if (p.InputTime && p.InputTime < shown) f.input = D(p.InputTime, shown);
        if (c.waiting) { c.waiting->dispTime = D(c.waitingShown, shown); out.push_back(*c.waiting); }
        c.waiting = std::make_unique<Frame>(f); c.waitingShown = shown;
    } else out.push_back(f);
    c.lastStart = p.PresentStartTime; c.lastStop = stop; c.lastReady = p.ReadyTime;
}

void PresentTracker::drain(uint32_t pid, int64_t t0, double k, std::vector<Frame>& out) {
    std::vector<std::shared_ptr<PresentEvent>> v; pm_->DequeuePresentEvents(v);
    std::vector<ProcessEvent> pe; pm_->DequeueProcessEvents(pe);
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    for (auto& p : v) {
        if (p->Runtime != Runtime::Other || p->PresentMode != PresentMode::Unknown) recent_[p->ProcessId].push_back(p->PresentStartTime);
        if (pid && p->ProcessId != pid) continue;
        handle(*p, t0, k, out);
    }
    for (auto it = recent_.begin(); it != recent_.end();) { auto& q = it->second; while (!q.empty() && (double)((int64_t)(now.QuadPart - q.front())) * k > 2000) q.pop_front(); if (q.empty()) it = recent_.erase(it); else ++it; }
}
std::unordered_map<uint32_t, int> PresentTracker::recentPresents() { std::unordered_map<uint32_t, int> m; for (auto& [p, q] : recent_) m[p] = (int)q.size(); return m; }

} // namespace kzn
