#pragma once
// 一局的总指挥：等游戏、录、自动停、交出 Recording。
#include "sys.h"
#include "present.h"
#include "kernel.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace kzn {

enum class St { Idle, Waiting, Recording, Finishing, Done };

struct Live {                       // 给界面看的实时状态
    St st = St::Idle; std::string game; double sec = 0; int fps = 0; int stutters = 0; float gpuTemp = -1; int hz = 0;
    std::string note; std::vector<std::string> warn; bool kernel = false, present = false;
};
struct Options { bool pingRouter = false; bool autoStop = true; };

// 键鼠旁听：用系统的原始输入接口登记一个后台接收者，不装钩子
class InputTap {
public:
    bool start(HWND msgWnd); void stop();
    // 收到 WM_INPUT 时调用
    void onRaw(HRAWINPUT h);
    std::function<void(int64_t q, const RAWMOUSE&, HANDLE)> mouse;
    std::function<void(int64_t q, int vk, bool down, HANDLE)> key;
    std::function<void(int64_t q, bool arrive, HANDLE)> device;
private:
    HWND w_ = nullptr;
};
std::string keyName(int vk);

class Session {
public:
    Session(); ~Session();
    void begin(const Options& o);        // 开始等游戏
    void pick(uint32_t pid);             // 玩家自己指定
    void end(const std::string& why);    // 停（异步）
    void cancel();
    Live live();
    std::shared_ptr<Recording> take();   // 完成后取走
    static std::vector<std::pair<uint32_t, std::string>> candidates();
    static bool looksLikeGame(const std::wstring& path, HWND w);
private:
    void run(); void startRec(uint32_t pid, HWND w); void pump(bool last);
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    void inputThread();
    std::thread th_, in_; std::atomic<bool> quit_{false}; std::atomic<uint32_t> pick_{0}; std::atomic<bool> stop_{false}; std::string why_;
    std::mutex mx_; Live lv_; Options op_; std::shared_ptr<Recording> done_;
    // 录制中的东西
    std::unique_ptr<PresentTracker> pt_; std::unique_ptr<KernelTrace> kt_; std::unique_ptr<Sensors> se_; std::shared_ptr<Recording> r_;
    std::mutex im_; MouseMeter mm_; KeyMeter km_; NetMeter nm_; std::atomic<int64_t> t0_{0}; double k_ = 0; std::atomic<uint32_t> pid_{0}; HWND wnd_ = nullptr; std::atomic<bool> fg_{true};
    DWORD inTid_ = 0; double fgOff_ = -1; std::string fgOffName_; std::vector<Event> inEv_; std::vector<std::string> inName_; std::unordered_map<HANDLE, std::string> dev_;
    std::unordered_map<uint32_t, std::string> pn_; std::mutex pnm_;
};

} // namespace kzn
