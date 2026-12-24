#pragma once
// 把 PresentMon 的 PresentEvent 换算成一帧一帧的数字。实时录制和回放 .etl 走同一条路。
#include "../core/model.h"
#include "../core/meters.h"
#include <memory>
#include <windows.h>
struct PMTraceConsumer; struct PMTraceSession; struct PresentEvent;

namespace kzn {

struct ProcFrames { uint32_t pid = 0; std::vector<Frame> frames; };

class PresentTracker {
public:
    PresentTracker(); ~PresentTracker();
    bool startLive(std::string& err);        // 要管理员
    void stopLive();
    uint32_t eventsLost() const { return lost_; }
    // 回放
    PMTraceConsumer* consumer() { return pm_.get(); }
    PMTraceSession* session() { return ss_.get(); }
    // 取走完成的帧：pid 为 0 时全要；t0 是录制起点的 QPC
    void drain(uint32_t pid, int64_t t0, double qpcToMs, std::vector<Frame>& out);
    // 每个进程最近 2 秒交了多少帧，用来认出谁是游戏
    std::unordered_map<uint32_t, int> recentPresents();
    std::function<void(int64_t qpc)> onMouseRead; // 系统读到一次鼠标（不含内容）
    static void hook(void* rec);
private:
    void handle(PresentEvent& p, int64_t t0, double k, std::vector<Frame>& out);
    struct Chain { uint64_t lastStart = 0, lastStop = 0, lastReady = 0; std::unique_ptr<Frame> waiting; uint64_t waitingShown = 0; };
    std::unordered_map<uint64_t, Chain> chains_;
    std::unordered_map<uint32_t, std::deque<uint64_t>> recent_;
    std::unique_ptr<PMTraceConsumer> pm_; std::unique_ptr<PMTraceSession> ss_;
    HANDLE th_ = nullptr; uint32_t lost_ = 0;
};

} // namespace kzn
