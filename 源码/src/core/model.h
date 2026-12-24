#pragma once
// 一局录制的全部数据。采集端（Windows）写它，分析端（可移植）读它。
// 时间一律是“从录制开始算起的毫秒”。
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace kzn {

enum class PMode : uint8_t { Unknown, LegacyFlip, LegacyCopy, IndependentFlip, ComposedFlip, ComposedCopyGpu, ComposedCopyCpu, HwComposed };

struct Frame {
    double t = 0;          // 这一帧开始准备的时刻
    float ft = 0;          // 帧时间
    float cpuBusy = 0;     // 游戏自己在算
    float cpuWait = 0;     // 卡在“交出画面”上
    float gpuLat = 0;      // 开始准备到显卡动手
    float gpuBusy = 0;     // 显卡真正在画
    float gpuWait = 0;     // 显卡这一帧里空等
    float dispLat = -1;    // 开始准备到送上屏幕；-1 = 没上屏
    float dispTime = -1;   // 在屏幕上停留多久
    float click = -1;      // 鼠标点击到送上屏幕
    float input = -1;      // 任意输入到送上屏幕
    float pso = 0;         // 这一帧里编译着色器花的时间
    int8_t sync = -1;
    uint8_t mode = 0;      // PMode
    uint8_t gen = 0;       // 1 = 补帧技术插出来的帧
    uint8_t tearing = 0;
    uint32_t chain = 0;    // 哪一条交换链（同一个游戏可能有好几条）
};

enum class Ev : uint8_t { Dpc, Isr, HardFault, DiskIo, Focus, Device, Process, MouseGap, NetGap, WifiRoam, Mark };

struct Event {
    double t = 0, dur = 0;
    Ev kind = Ev::Mark;
    uint32_t pid = 0;      // 0 = 系统
    float val = 0;         // 字节数或别的量
    float val2 = 0;
    int name = -1;         // Recording::names 的下标
};

struct Bucket {            // 每 20 毫秒一格的处理器去向
    int64_t idx = 0;
    float gameMs = 0;      // 游戏所有线程用的处理器时间
    float bgMs = 0;        // 其他程序
    float topMs = 0;
    int topName = -1;
    float idleMs = 0;
    float preemptMs = 0;   // 游戏线程被别人抢走处理器、排队等的时间
    float intMs = 0;       // 驱动中断占用
};
constexpr double kBucketMs = 20.0;

struct TopProc { int name = -1; float cpu = 0; float ioMBs = 0; };

struct Sample {            // 每秒一次
    double t = 0;
    float cpu = -1, cpuMaxCore = -1;
    float cpuPerf = -1;       // 处理器实际速度占额定的百分比（睿频会超过 100）
    float cpuLimit = -1;      // 系统或固件给的上限，100 = 没限制
    float ramFreeMB = -1, commitPct = -1, pageIn = -1;
    float gpuUtil = -1, gpuTemp = -1, gpuClk = -1, gpuMaxClk = -1, gpuPowerW = -1;
    uint32_t gpuThrottle = 0; // NVML 降频原因位
    float vramUsedMB = -1, vramTotalMB = -1, vramGameMB = -1, sharedGameMB = -1;
    float diskMs = -1, diskQueue = -1;
    float rxKB = -1, txKB = -1;
    float tcpRetransPct = -1;
    uint32_t nicErr = 0, nicDrop = 0;
    float wifiSignal = -1, wifiRateMbps = -1;
    float gatewayMs = -1;     // 只有玩家同意探测家里路由器时才有；-2 = 没回应
    uint8_t fg = 1;           // 游戏是不是在最前面
    uint8_t battery = 0;
    TopProc top[3];
};

// ---------- 键鼠的结论性数据（不含按键顺序和内容） ----------
struct MouseGap { double t = 0; float dur = 0; float speedBefore = 0, speedAfter = 0; };
struct KeyIssue { std::string key; uint32_t presses = 0, chatter = 0; float minGapMs = 0; };
struct RateBin { float hz = 0; uint32_t n = 0; };

struct InputStats {
    bool haveEtw = false;       // 时间来自系统内核记录（准），否则来自普通通道（可能被系统合并）
    uint64_t reports = 0;
    double movingSec = 0;       // 真正在划鼠标的总时长
    float hz = 0;               // 移动中的常见回报率
    float unstablePct = 0;      // 移动中间隔明显偏长的比例
    float worstMs = 0;
    std::vector<MouseGap> gaps; // 划到一半突然断掉
    uint32_t clicks = 0, dblClickChatter = 0; // 微动连击
    float minClickGapMs = 0;
    std::string chatterButton;
    uint32_t keyPresses = 0;
    std::vector<KeyIssue> keys; // 只留有问题的键
    uint32_t winKey = 0, shiftBurst = 0, capsLock = 0;
    std::vector<double> winKeyAt;
};

struct NetGap { double t = 0; float dur = 0; float baseMs = 0; uint32_t otherPkts = 0; bool stillSending = false; };
struct NetStats {
    bool have = false;
    uint64_t rxPkts = 0, txPkts = 0;
    float rxPerSec = 0;
    float baseMs = 0;           // 主要连接平时两次来包的间隔
    float jitterMs = 0;         // 来包间隔的抖动（中位偏差）
    std::vector<NetGap> gaps;
    std::string proto;          // UDP / TCP
    std::vector<std::pair<std::string, double>> hogs; // 其他程序用了多少流量（MB）
};

struct DriverStat { std::string name; uint64_t n = 0; float maxMs = 0; double totalMs = 0; uint32_t over1ms = 0; };

// ---------- 开局前后读一次的电脑情况 ----------
struct Monitor { std::string name; int w = 0, h = 0; int hz = 0, maxHz = 0; bool primary = false; std::string gpu; bool gameOn = false; std::string dev; };
struct Gpu { std::string name; std::string driver, driverDate; double vramMB = 0; bool integrated = false; };
struct Startup { std::string name, where, cmd; bool enabled = true; std::string id; };
struct LogHit { std::string kind; int count = 0; std::string last; };
struct InputDev { std::string name; std::string kind; std::string link; }; // kind: mouse/keyboard link: usb/bluetooth/receiver/ps2
struct RamStick { double sizeMB = 0; int mhz = 0, ratedMhz = 0; std::string slot; };

struct Inventory {
    std::string os; int build = 0;
    std::string cpu; int cores = 0, threads = 0; bool hybrid = false;
    double ramMB = 0; std::vector<RamStick> sticks; int ramSlots = 0;
    std::vector<Gpu> gpus;
    std::vector<Monitor> monitors;
    std::string plan; std::string planGuid; int minCpu = -1, maxCpu = -1; int usbSuspend = -1; int pciAspm = -1;
    std::string overlay;           // 电源模式（最佳能效/平衡/最佳性能）
    bool laptop = false, onBattery = false, saver = false;
    int gameMode = -1, gameDvr = -1, hags = -1, winGameOpt = -1, hvci = -1;  // -1 = 没读到
    int gamePref = -1;             // 给这个游戏指定的显卡：0 自动 1 省电 2 高性能
    std::string gameGpu;           // 实际用的显卡
    std::string gamePath;          // 只留在本机，导出时去掉
    int mouseAccel = -1, mouseSpeed = -1;
    int stickyOn = -1, stickyKey = -1, filterOn = -1, filterKey = -1, toggleOn = -1, toggleKey = -1;
    bool imeChinese = false; int layouts = 0;
    int pagefile = -1;             // 0 关 1 系统管理 2 手动
    double pagefileMB = 0;
    std::string gameDrive; int gameDriveSsd = -1; double gameDriveFreeGB = -1; double sysDriveFreeGB = -1;
    std::vector<Startup> startup;
    std::vector<std::string> overlays;   // 正在跑的叠加层、录屏类程序
    std::vector<LogHit> logs;            // 系统日志里和性能有关的报错次数
    std::string nic; bool wifi = false; double linkMbps = 0; std::string wifiBand;
    std::vector<InputDev> devices;
    std::vector<std::string> notes;      // 哪些没读到
};

struct Recording {
    int version = 1;
    bool simulated = false;
    std::string simName;
    std::string when;           // 本地时间文字
    std::string game;           // 可执行文件名
    std::string gameTitle;
    std::string endReason;
    double durMs = 0;
    std::vector<std::string> names;
    std::vector<Frame> frames;
    std::vector<Event> events;
    std::vector<Bucket> buckets;
    std::vector<Sample> samples;
    std::vector<DriverStat> drivers;
    InputStats input;
    NetStats net;
    Inventory inv;
    std::map<std::string, std::string> diag; // 采集自检：哪一路开了、丢了多少事件
    bool haveKernel = false, havePresent = false;

    int nameId(const std::string& s) {
        auto it = idx_.find(s);
        if (it != idx_.end()) return it->second;
        if (idx_.empty() && !names.empty()) for (size_t i = 0; i < names.size(); ++i) idx_[names[i]] = (int)i;
        it = idx_.find(s);
        if (it != idx_.end()) return it->second;
        names.push_back(s);
        return idx_[s] = (int)names.size() - 1;
    }
    std::string name(int i) const { return i >= 0 && i < (int)names.size() ? names[i] : std::string(); }
private:
    std::unordered_map<std::string, int> idx_;
};

} // namespace kzn
