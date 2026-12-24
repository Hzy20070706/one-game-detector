#include "session.h"
#include <objbase.h>
#include <dbt.h>
extern "C" {
#include <hidsdi.h>
}
#include <tlhelp32.h>
#include <algorithm>

namespace kzn {
static int64_t qpc() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static std::string lowS(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

// ---------------------------------------------------------------- 键鼠
bool InputTap::start(HWND w) { w_ = w; RAWINPUTDEVICE d[2] = {{1, 2, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, w}, {1, 6, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, w}}; return RegisterRawInputDevices(d, 2, sizeof d[0]); }
void InputTap::stop() { RAWINPUTDEVICE d[2] = {{1, 2, RIDEV_REMOVE, nullptr}, {1, 6, RIDEV_REMOVE, nullptr}}; RegisterRawInputDevices(d, 2, sizeof d[0]); }
void InputTap::onRaw(HRAWINPUT h) {
    int64_t q = qpc(); alignas(8) BYTE b[256]; UINT n = sizeof b; if (GetRawInputData(h, RID_INPUT, b, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1) return; auto* r = (RAWINPUT*)b;
    if (r->header.dwType == RIM_TYPEMOUSE) { if (mouse) mouse(q, r->data.mouse, r->header.hDevice); }
    else if (r->header.dwType == RIM_TYPEKEYBOARD && key) { auto& k = r->data.keyboard; if (k.VKey == 255) return; int vk = k.VKey; if (vk == VK_SHIFT) vk = MapVirtualKeyW(k.MakeCode, MAPVK_VSC_TO_VK_EX); else if (vk == VK_CONTROL) vk = k.Flags & RI_KEY_E0 ? VK_RCONTROL : VK_LCONTROL; else if (vk == VK_MENU) vk = k.Flags & RI_KEY_E0 ? VK_RMENU : VK_LMENU; key(q, vk, !(k.Flags & RI_KEY_BREAK), r->header.hDevice); }
}
std::string keyName(int vk) {
    static const std::map<int, const char*> m = {{VK_SPACE, "空格"}, {VK_LSHIFT, "左 Shift"}, {VK_RSHIFT, "右 Shift"}, {VK_LCONTROL, "左 Ctrl"}, {VK_RCONTROL, "右 Ctrl"}, {VK_LMENU, "左 Alt"}, {VK_RMENU, "右 Alt"}, {VK_LWIN, "Win"}, {VK_RWIN, "右 Win"}, {VK_TAB, "Tab"}, {VK_CAPITAL, "大写锁定"}, {VK_ESCAPE, "Esc"}, {VK_RETURN, "回车"}, {VK_BACK, "退格"}, {VK_UP, "↑"}, {VK_DOWN, "↓"}, {VK_LEFT, "←"}, {VK_RIGHT, "→"}, {VK_OEM_3, "`"}, {VK_OEM_COMMA, ","}, {VK_OEM_PERIOD, "."}, {VK_OEM_2, "/"}, {VK_OEM_1, ";"}, {VK_OEM_7, "'"}, {VK_OEM_4, "["}, {VK_OEM_6, "]"}, {VK_OEM_5, "\\"}, {VK_OEM_MINUS, "-"}, {VK_OEM_PLUS, "="}, {VK_DELETE, "Del"}, {VK_INSERT, "Ins"}, {VK_HOME, "Home"}, {VK_END, "End"}, {VK_PRIOR, "PgUp"}, {VK_NEXT, "PgDn"}, {VK_NUMLOCK, "Num"}};
    auto it = m.find(vk); if (it != m.end()) return it->second; if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, (char)vk); if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1); if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "小键盘 " + std::to_string(vk - VK_NUMPAD0); char b[16]; snprintf(b, 16, "键 %02X", vk); return b;
}

// ---------------------------------------------------------------- 认游戏
static const char* kNot[] = {"explorer.exe", "dwm.exe", "chrome.exe", "msedge.exe", "firefox.exe", "brave.exe", "opera.exe", "360se.exe", "360chrome.exe", "qqbrowser.exe", "sogouexplorer.exe", "vivaldi.exe", "arc.exe", "code.exe", "devenv.exe", "idea64.exe", "pycharm64.exe", "windowsterminal.exe", "searchhost.exe", "shellexperiencehost.exe", "startmenuexperiencehost.exe", "applicationframehost.exe", "systemsettings.exe", "taskmgr.exe", "kazaina.exe", "discord.exe", "steam.exe", "steamwebhelper.exe", "epicgameslauncher.exe", "wegame.exe", "battle.net.exe", "riotclientux.exe", "leagueclientux.exe", "leagueclientuxrender.exe", "qq.exe", "wechat.exe", "weixin.exe", "dingtalk.exe", "feishu.exe", "lark.exe", "slack.exe", "teams.exe", "ms-teams.exe", "zoom.exe", "potplayermini64.exe", "vlc.exe", "mpc-hc64.exe", "mpv.exe", "cloudmusic.exe", "qqmusic.exe", "spotify.exe", "bilibili.exe", "哔哩哔哩.exe", "obs64.exe", "wallpaper64.exe", "wallpaper32.exe", "photoshop.exe", "afterfx.exe", "blender.exe", "winword.exe", "excel.exe", "powerpnt.exe", "wps.exe", "notion.exe", "claude.exe", "cursor.exe", "textinputhost.exe", "lockapp.exe", "nvidia app.exe", "nvidia overlay.exe", "gamebar.exe", "msedgewebview2.exe"};
static bool notGame(const std::string& n) { auto l = lowS(n); for (auto* k : kNot) if (l == k) return true; return false; }
bool Session::looksLikeGame(const std::wstring& path, HWND w) {
    auto p = lowS(u8(path)); if (p.empty()) return false; auto n = p.substr(p.find_last_of('\\') + 1); if (notGame(n)) return false;
    for (auto* k : {"\\steamapps\\common\\", "\\epic games\\", "\\riot games\\", "\\wegameapps\\", "\\xboxgames\\", "\\ubisoft game launcher\\games\\", "\\ea games\\", "\\mihoyo", "\\genshin impact", "\\star rail", "\\zenlesszonezero", "\\netease\\", "\\腾讯游戏\\", "\\网易"}) if (p.find(k) != std::string::npos) return true;
    RECT r; MONITORINFO m{sizeof m}; if (w && GetWindowRect(w, &r) && GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m) && r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right && r.bottom >= m.rcMonitor.bottom) return true;
    return false;
}

Session::Session() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); k_ = 1000.0 / f.QuadPart; }
Session::~Session() { cancel(); }
Live Session::live() { std::lock_guard g(mx_); return lv_; }
std::shared_ptr<Recording> Session::take() { std::lock_guard g(mx_); auto d = done_; done_.reset(); if (d) lv_ = {}; return d; }
void Session::begin(const Options& o) { cancel(); op_ = o; quit_ = false; stop_ = false; pick_ = 0; why_.clear(); { std::lock_guard g(mx_); lv_ = {}; lv_.st = St::Waiting; done_.reset(); } th_ = std::thread([this] { run(); }); }
void Session::pick(uint32_t pid) { pick_ = pid; }
void Session::end(const std::string& w) { { std::lock_guard g(mx_); why_ = w; if (lv_.st == St::Recording) lv_.st = St::Finishing; } stop_ = true; }
void Session::cancel() { quit_ = true; stop_ = true; if (th_.joinable()) th_.join(); std::lock_guard g(mx_); lv_ = {}; done_.reset(); }

std::vector<std::pair<uint32_t, std::string>> Session::candidates() {
    std::vector<std::pair<uint32_t, std::string>> o; EnumWindows([](HWND w, LPARAM l) -> BOOL { auto& v = *(std::vector<std::pair<uint32_t, std::string>>*)l; if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE; RECT r; GetWindowRect(w, &r); if (r.right - r.left < 400 || r.bottom - r.top < 300) { if (!IsIconic(w)) return TRUE; } wchar_t t[128]; if (!GetWindowTextW(w, t, 128)) return TRUE; DWORD p; GetWindowThreadProcessId(w, &p); if (p == GetCurrentProcessId()) return TRUE; for (auto& x : v) if (x.first == p) return TRUE; auto n = procName(p); if (n.empty() || notGame(n)) return TRUE; v.push_back({p, n + "\t" + u8(t)}); return TRUE; }, (LPARAM)&o); return o;
}

// ---------------------------------------------------------------- 键鼠线程：一个看不见的窗口，专门收原始输入
LRESULT CALLBACK Session::proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto* s = (Session*)GetWindowLongPtrW(w, GWLP_USERDATA); static thread_local InputTap tap;
    if (m == WM_CREATE) { s = (Session*)((CREATESTRUCTW*)lp)->lpCreateParams; SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)s);
        tap.mouse = [s](int64_t q, const RAWMOUSE& r, HANDLE) { if (!s->t0_ || !s->fg_) return; double t = (q - s->t0_) * s->k_; std::lock_guard g(s->im_); if (!(r.usFlags & MOUSE_MOVE_ABSOLUTE)) s->mm_.onMove(t, r.lLastX, r.lLastY); static const USHORT dn[] = {RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_5_DOWN}; for (int i = 0; i < 5; ++i) { if (r.usButtonFlags & dn[i]) s->mm_.onButton(t, i, true); if (r.usButtonFlags & (dn[i] << 1)) s->mm_.onButton(t, i, false); } };
        // 只在游戏在最前面时计；键的编号只用来分辨同一个键
        tap.key = [s](int64_t q, int vk, bool down, HANDLE) { if (!s->t0_ || !s->fg_) return; std::lock_guard g(s->im_); s->km_.onKey((q - s->t0_) * s->k_, vk, down); };
        tap.start(w); SetTimer(w, 1, 50, nullptr); return 0; }
    if (!s) return DefWindowProcW(w, m, wp, lp);
    if (m == WM_INPUT) { tap.onRaw((HRAWINPUT)lp); return DefWindowProcW(w, m, wp, lp); }
    if (m == WM_INPUT_DEVICE_CHANGE) { HANDLE h = (HANDLE)lp; std::string n; if (wp == GIDC_ARRIVAL) { UINT sz = 0; GetRawInputDeviceInfoW(h, RIDI_DEVICENAME, nullptr, &sz); std::wstring p(sz + 1, 0); GetRawInputDeviceInfoW(h, RIDI_DEVICENAME, p.data(), &sz); HANDLE f = CreateFileW(p.c_str(), 0, 3, nullptr, OPEN_EXISTING, 0, nullptr); if (f != INVALID_HANDLE_VALUE) { wchar_t b[128]{}; if (HidD_GetProductString(f, b, 250)) n = u8(b); CloseHandle(f); } if (n.empty()) n = "键盘或鼠标"; s->dev_[h] = n; } else n = s->dev_.count(h) ? s->dev_[h] : "键盘或鼠标";
        double t = s->t0_ ? (qpc() - s->t0_) * s->k_ : -1; if (t > 3000) { std::lock_guard g(s->im_); Event e; e.t = t; e.kind = Ev::Device; e.val = wp == GIDC_ARRIVAL; s->inEv_.push_back(e); s->inName_.push_back(n); } return 0; }
    if (m == WM_TIMER) { if (!s->t0_) return 0; HWND f = GetForegroundWindow(); DWORD p = 0; if (f) GetWindowThreadProcessId(f, &p); bool in = p == s->pid_; if (in != s->fg_) { s->fg_ = in; double t = (qpc() - s->t0_) * s->k_; std::string n = in ? "" : p == GetCurrentProcessId() ? "本软件" : p ? procName(p) : "桌面"; std::lock_guard g(s->im_); Event e; e.t = t; e.kind = Ev::Focus; e.val = in; s->inEv_.push_back(e); s->inName_.push_back(n); } return 0; }
    if (m == WM_DESTROY) { tap.stop(); PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}
void Session::inputThread() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); inTid_ = GetCurrentThreadId(); WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"KaZaiNaInput"; RegisterClassW(&c);
    HWND w = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, this); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { if (m.message == WM_APP + 9) { DestroyWindow(w); continue; } DispatchMessageW(&m); }
}

// ---------------------------------------------------------------- 主流程
void Session::startRec(uint32_t pid, HWND w) {
    r_ = std::make_shared<Recording>(); pid_ = pid; wnd_ = w; fg_ = true; { std::lock_guard g(im_); mm_ = {}; km_ = {}; nm_ = {}; inEv_.clear(); inName_.clear(); }
    r_->game = procName(pid); wchar_t t[200]{}; if (w) GetWindowTextW(w, t, 200); r_->gameTitle = u8(t); SYSTEMTIME st; GetLocalTime(&st); char b[64]; snprintf(b, 64, "%04d-%02d-%02d %02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute); r_->when = b;
    readInventory(r_->inv, pid, w);
    int64_t t0 = qpc();
    kt_ = std::make_unique<KernelTrace>(); kt_->setClock(t0, k_); kt_->setTarget(pid); kt_->procName = [this](uint32_t p) { std::lock_guard g(pnm_); auto it = pn_.find(p); if (it != pn_.end() && !it->second.empty()) return it->second; return pn_[p] = procName(p); };
    kt_->onNet = [this](double t, uint64_t f, bool udp, bool recv, uint32_t n, uint32_t p) { if (p == pid_) { std::lock_guard g(im_); nm_.onPacket(t, f, udp, recv, n); } else { std::string q; { std::lock_guard g(pnm_); auto it = pn_.find(p); if (it != pn_.end()) q = it->second; else q = pn_[p] = procName(p); } std::lock_guard g(im_); nm_.onOther(t, q, n, recv); } };
    std::string e; r_->haveKernel = kt_->start(e); if (!r_->haveKernel) r_->diag["底层记录失败"] = e;
    { std::lock_guard g(pnm_); pn_.clear(); }
    { std::vector<Frame> junk; pt_->drain(0, t0, k_, junk); }
    t0_ = t0; std::lock_guard g(mx_); lv_.st = St::Recording; lv_.game = r_->game; lv_.kernel = r_->haveKernel; if (!r_->haveKernel) lv_.warn.push_back("底层记录没打开：" + e);
}

void Session::pump(bool last) {
    pt_->drain(pid_, t0_, k_, r_->frames); kt_->drain(*r_, last);
    std::lock_guard g(im_); for (size_t i = 0; i < inEv_.size(); ++i) { if (!inName_[i].empty()) inEv_[i].name = r_->nameId(inName_[i]); r_->events.push_back(inEv_[i]); } inEv_.clear(); inName_.clear();
}

void Session::run() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); t0_ = 0; se_ = std::make_unique<Sensors>(); pt_ = std::make_unique<PresentTracker>(); std::string e; pt_->onMouseRead = [this](int64_t q) { if (!t0_ || !fg_) return; std::lock_guard g(im_); mm_.onRead((q - t0_) * k_); }; bool ok = pt_->startLive(e);
    { std::lock_guard g(mx_); lv_.present = ok; if (!ok) lv_.warn.push_back("画面记录没打开：" + e); }
    in_ = std::thread([this] { inputThread(); });
    uint32_t cand = 0; int hits = 0; HWND w = nullptr; uint32_t pid = 0;
    while (!stop_ && !quit_) { // 等游戏
        Sleep(500); { std::vector<Frame> junk; pt_->drain(1, qpc(), k_, junk); } auto rec = pt_->recentPresents();
        if (uint32_t p = pick_) { pid = p; struct X { DWORD p; HWND w; } x{p, nullptr}; EnumWindows([](HWND h, LPARAM l) -> BOOL { auto* x = (X*)l; DWORD q; GetWindowThreadProcessId(h, &q); if (q == x->p && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) { x->w = h; return FALSE; } return TRUE; }, (LPARAM)&x); w = x.w; break; }
        HWND f = GetForegroundWindow(); DWORD p = 0; if (f) GetWindowThreadProcessId(f, &p); if (!p || p == GetCurrentProcessId()) { hits = 0; continue; }
        if (p != cand) { cand = p; hits = 0; }
        auto path = procPath(p); if (path.empty()) path = u16(procName(p)); if (!looksLikeGame(path, f)) { hits = 0; continue; }
        auto gpu = se_->gpuByPid(); bool drawing = ok ? rec[p] >= 40 : gpu[p] > 15; if (drawing || gpu[p] > 15) ++hits; else hits = 0;
        if (hits >= 6) { pid = p; w = f; }
        if (pid) break;
    }
    if (pid && !quit_ && !stop_) {
        startRec(pid, w); HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); double next = 0, away = 0; size_t lastN = 0; size_t scan = 0; int stu = 0; float med = 0; bool gpuAsked = false;
        while (!stop_ && !quit_) {
            Sleep(100); double t = (qpc() - t0_) * k_; pump(false);
            // 界面上的粗略计数，正式结论由分析给出
            auto& fr = r_->frames; if (fr.size() > lastN + 60) { std::vector<float> v; for (size_t i = fr.size() - 60; i < fr.size(); ++i) v.push_back(fr[i].ft); std::nth_element(v.begin(), v.begin() + 30, v.end()); med = v[30]; lastN = fr.size(); } if (med > 0) for (; scan < fr.size(); ++scan) if (fr[scan].ft > 2 * med && fr[scan].ft > med + 8) ++stu;
            if (t >= next) { next = t + 1000; Sample s = se_->tick(t, pid, *r_, op_.pingRouter); s.fg = fg_; r_->samples.push_back(s); if (!gpuAsked && t > 20000) { r_->inv.gameGpu = se_->gpuOfGame(pid); gpuAsked = !r_->inv.gameGpu.empty(); }
                int n = 0; for (size_t i = fr.size(); i-- > 0 && fr[i].t > t - 2500;) if (fr[i].t < t - 500 && !fr[i].gen) ++n; std::lock_guard g(mx_); lv_.sec = t / 1000; lv_.fps = n / 2; lv_.stutters = stu; lv_.gpuTemp = s.gpuTemp;
                away = fg_ ? 0 : away + 1; }
            if (h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0) { why_ = "游戏退出了，自动结束"; break; }
            if (op_.autoStop && away > 240) { why_ = "离开游戏超过 4 分钟，自动结束"; break; }
            if (t > 4 * 3600e3) { why_ = "录满 4 小时，自动结束"; break; }
        }
        if (h) CloseHandle(h);
        if (!quit_) {
            { std::lock_guard g(mx_); lv_.st = St::Finishing; } double end = (qpc() - t0_) * k_; r_->durMs = end; r_->endReason = why_; kt_->stop(); pt_->stopLive(); Sleep(50); pump(true); kt_->drivers(r_->drivers);
            { // 只留帧最多的那条交换链，悬浮窗、启动画面不掺进来
                std::unordered_map<uint32_t, size_t> n; for (auto& f : r_->frames) ++n[f.chain]; uint32_t b = 0; size_t m = 0; for (auto& [k, v] : n) if (v > m) { m = v; b = k; } if (n.size() > 1) { r_->diag["交换链"] = std::to_string(n.size()) + " 条，用了最多的一条"; std::erase_if(r_->frames, [b](auto& f) { return f.chain != b; }); } }
            r_->havePresent = !r_->frames.empty(); for (auto& [a, b] : kt_->diag()) r_->diag[a] = b; r_->diag["丢掉的画面事件"] = std::to_string(pt_->eventsLost()); r_->diag["画面记录"] = ok ? "正常" : e; r_->diag["画面帧数"] = std::to_string(r_->frames.size());
            { std::lock_guard g(im_); mm_.finish(); mm_.fill(r_->input); km_.fill(r_->input, keyName); nm_.finish(end); nm_.fill(r_->net); }
            std::sort(r_->frames.begin(), r_->frames.end(), [](auto& a, auto& b) { return a.t < b.t; }); std::sort(r_->events.begin(), r_->events.end(), [](auto& a, auto& b) { return a.t < b.t; }); std::sort(r_->buckets.begin(), r_->buckets.end(), [](auto& a, auto& b) { return a.idx < b.idx; });
            while (!r_->frames.empty() && r_->frames.front().t < 0) r_->frames.erase(r_->frames.begin());
        }
    }
    t0_ = 0; kt_.reset(); pt_.reset(); se_.reset(); if (inTid_) PostThreadMessageW(inTid_, WM_APP + 9, 0, 0); if (in_.joinable()) in_.join(); inTid_ = 0;
    std::lock_guard g(mx_); if (r_ && !quit_) { done_ = r_; lv_.st = St::Done; } else lv_ = {}; r_.reset(); CoUninitialize();
}

} // namespace kzn
