#include <winsock2.h>
#include <ws2tcpip.h>
#include "sys.h"
#include <iphlpapi.h>
#include <icmpapi.h>
#include <netioapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <dxgi.h>
#include <powrprof.h>
#include <winevt.h>
extern "C" {
#include <hidsdi.h>
}
#include <shlobj.h>
#include <winioctl.h>
#include <wlanapi.h>
#include <tlhelp32.h>
#include <wtsapi32.h>
#include <algorithm>
#include <cmath>
#include <regex>
#include <set>

namespace kzn {

std::string u8(const std::wstring& w) { if (w.empty()) return {}; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s; }
std::wstring u16(const std::string& s) { if (s.empty()) return {}; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w; }
static std::string lowS(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

std::wstring dataDir() { wchar_t b[MAX_PATH]; std::wstring d; if (SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, b) == S_OK) d = b; else d = L"."; d += L"\\KaZaiNa"; CreateDirectoryW(d.c_str(), nullptr); return d; }
bool otherAccount() { wchar_t me[256]{}; DWORD n = 256; GetUserNameW(me, &n); LPWSTR s = nullptr; DWORD b = 0; if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSUserName, &s, &b) || !s) return false; bool d = *s && _wcsicmp(s, me); WTSFreeMemory(s); return d; }
bool isAdmin() { HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false; TOKEN_ELEVATION e{}; DWORD n; bool ok = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) && e.TokenIsElevated; CloseHandle(t); return ok; }

int regDword(HKEY r, const wchar_t* p, const wchar_t* n, int def) { DWORD v, s = sizeof v; return RegGetValueW(r, p, n, RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, nullptr, &v, &s) == ERROR_SUCCESS ? (int)v : def; }
std::wstring regStr(HKEY r, const wchar_t* p, const wchar_t* n) {
    DWORD s = 0; if (RegGetValueW(r, p, n, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_RT_REG_MULTI_SZ | RRF_NOEXPAND | RRF_SUBKEY_WOW6464KEY, nullptr, nullptr, &s) != ERROR_SUCCESS || s < 2) return {};
    std::wstring v(s / 2 + 1, 0); if (RegGetValueW(r, p, n, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_RT_REG_MULTI_SZ | RRF_NOEXPAND | RRF_SUBKEY_WOW6464KEY, nullptr, v.data(), &s) != ERROR_SUCCESS) return {};
    v.resize(wcsnlen(v.c_str(), v.size())); return v;
}
std::wstring procPath(uint32_t pid) { std::wstring o; if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageNameW(h, 0, b, &n)) o.assign(b, n); CloseHandle(h); } return o; }
std::string procName(uint32_t pid) {
    if (pid == 4 || pid == 0) return "Windows 系统内核";
    auto p = procPath(pid); if (!p.empty()) { auto i = p.find_last_of(L'\\'); return u8(p.substr(i + 1)); }
    std::string o; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{sizeof e}; if (s != INVALID_HANDLE_VALUE) { for (BOOL k = Process32FirstW(s, &e); k; k = Process32NextW(s, &e)) if (e.th32ProcessID == pid) { o = u8(e.szExeFile); break; } CloseHandle(s); } return o;
}

const std::vector<Collect> kCollect = {
    {"画面", "每一帧花了多久、怎么送上屏幕", "找出每一次卡顿"},
    {"画面", "显示器分辨率和刷新率、接在哪块显卡", "发现 165 Hz 的屏只跑 60 Hz 这类问题"},
    {"处理器和驱动", "哪个程序、哪个驱动在占处理器", "找出卡顿那一刻是谁在抢"},
    {"处理器和驱动", "处理器型号、实际频率、有没有被限速", "分清是不够快还是被压低了"},
    {"显卡和显存", "占用、频率、温度、降频原因、显存用量", "找出过热、供电、显存不够"},
    {"内存", "剩余多少、插了几条、跑在什么频率", "找出内存不够或没跑满速"},
    {"硬盘", "读写等了多久、是不是机械盘、剩余空间", "找出读盘造成的停顿"},
    {"鼠标", "每次汇报的时间和移动快慢、按键间隔", "分清是鼠标断信号还是画面卡"},
    {"键盘", "同一个键两次按下的间隔、按了几次 Win 和 Shift", "找出连击和误触"},
    {"网络", "游戏收到消息的间隔、网卡报错、Wi-Fi 信号、谁在占网速", "找出断流，不向外发任何东西"},
    {"系统设置", "注册表里和游戏模式、后台录屏、窗口优化、显卡选择有关的键", "找出拖慢游戏的设置"},
    {"系统设置", "电源计划、USB 省电、指针加速、粘滞键和筛选键、键盘布局", "找出限速和按键失灵的原因"},
    {"启动项", "开机自动启动的程序名字和开关状态", "找出该关的后台程序"},
    {"系统日志", "最近 14 天显卡驱动崩溃、硬件报错、硬盘错误的次数", "发现硬件本身的毛病"},
    {"外设", "键盘鼠标的型号和连接方式", "分清蓝牙、接收器还是有线"},
};
const std::vector<const char*> kNever = {"你打了什么字、按键的先后顺序", "屏幕画面、聊天、文件内容", "浏览记录、账号、密码", "IP 地址、Wi-Fi 名字", "游戏进程的内存"};

// ================================================================= 开机启动项
static bool approved(HKEY root, const wchar_t* sub, const std::wstring& name) {
    BYTE b[32]; DWORD s = sizeof b; std::wstring p = std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\") + sub;
    if (RegGetValueW(root, p.c_str(), name.c_str(), RRF_RT_REG_BINARY | RRF_SUBKEY_WOW6464KEY, nullptr, b, &s) != ERROR_SUCCESS || !s) return true;
    return !(b[0] & 1);
}
std::vector<Startup> readStartup() {
    std::vector<Startup> o;
    struct R { HKEY root; const wchar_t* path; const wchar_t* sub; const char* tag; const char* where; };
    const R rs[] = {{HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run", "HKCU", "当前用户"}, {HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run", "HKLM", "所有用户"}, {HKEY_LOCAL_MACHINE, L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run32", "HKLM", "所有用户"}};
    for (auto& r : rs) { HKEY k; if (RegOpenKeyExW(r.root, r.path, 0, KEY_READ | KEY_WOW64_64KEY, &k)) continue;
        for (DWORD i = 0;; ++i) { wchar_t n[512], v[2048]; DWORD nl = 512, vl = sizeof v - 2, ty; LONG e = RegEnumValueW(k, i, n, &nl, nullptr, &ty, (BYTE*)v, &vl); if (e == ERROR_NO_MORE_ITEMS) break; if (e || (ty != REG_SZ && ty != REG_EXPAND_SZ)) continue; v[vl / 2] = 0;
            Startup s; s.name = u8(std::wstring(n, nl)); s.where = r.where; s.enabled = approved(r.root, r.sub, std::wstring(n, nl)); s.id = std::string(r.tag) + "|" + u8(r.sub) + "|" + s.name;
            // 只留程序文件名，不留路径和参数
            std::wstring c = v; std::wsmatch m; if (std::regex_search(c, m, std::wregex(LR"(([^\\/":*?<>|]+\.exe))", std::regex::icase))) s.cmd = u8(m[1]); o.push_back(s); }
        RegCloseKey(k); }
    for (auto [id, root, tag, wh] : {std::tuple{CSIDL_STARTUP, HKEY_CURRENT_USER, "HKCU", "启动文件夹"}, std::tuple{CSIDL_COMMON_STARTUP, HKEY_LOCAL_MACHINE, "HKLM", "公共启动文件夹"}}) {
        wchar_t d[MAX_PATH]; if (SHGetFolderPathW(nullptr, id, nullptr, 0, d) != S_OK) continue; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((std::wstring(d) + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do { if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || !_wcsicmp(f.cFileName, L"desktop.ini")) continue; Startup s; std::wstring n = f.cFileName; auto dot = n.find_last_of(L'.'); s.name = u8(n.substr(0, dot)); s.cmd = s.name; s.where = wh; s.enabled = approved(root, L"StartupFolder", n); s.id = std::string(tag) + "|StartupFolder|" + u8(n); o.push_back(s); } while (FindNextFileW(h, &f)); FindClose(h); }
    return o;
}

// ================================================================= 进程表
std::vector<ProcRow> listProcs() {
    std::vector<ProcRow> o; static thread_local std::vector<uint8_t> b(1 << 20); ULONG need = 0;
    using F = LONG(NTAPI*)(ULONG, PVOID, ULONG, PULONG); static F q = (F)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"); if (!q) return o;
    LONG e; while ((e = q(5, b.data(), (ULONG)b.size(), &need)) == (LONG)0xC0000004 && b.size() < (64u << 20)) b.resize(b.size() * 2); if (e) return o;
    auto rd = [&](size_t p) { uint64_t v; memcpy(&v, &b[p], 8); return v; };
    for (size_t p = 0;;) { ProcRow r; r.pid = (uint32_t)rd(p + 80); r.cpu = rd(p + 40) + rd(p + 48); r.ws = rd(p + 144); r.io = rd(p + 232) + rd(p + 240); USHORT l; memcpy(&l, &b[p + 56], 2); auto* w = (wchar_t*)rd(p + 64); if (w && l) r.name = u8(std::wstring(w, l / 2)); else r.name = r.pid ? "Windows 系统内核" : "空闲"; o.push_back(std::move(r));
        ULONG nx; memcpy(&nx, &b[p], 4); if (!nx) break; p += nx; }
    return o;
}

// ================================================================= 盘点
static std::string guidStr(const GUID& g) { char b[64]; snprintf(b, 64, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]); return b; }
static bool looksIntegrated(const std::wstring& n, UINT vendor, uint64_t vram) {
    if (vendor == 0x8086) return !(n.find(L"Arc") != std::wstring::npos && vram > (2ull << 30));
    if (vendor == 0x1002) { if (std::regex_search(n, std::wregex(LR"(RX|Pro W|XT)"))) return false; return n.find(L"Graphics") != std::wstring::npos || n.find(L"Vega") != std::wstring::npos || std::regex_search(n, std::wregex(LR"(\b\d{3}M\b)")); }
    return false;
}

static void readSmbios(Inventory& v) {
    UINT n = GetSystemFirmwareTable('RSMB', 0, nullptr, 0); if (n < 16) { v.notes.push_back("内存条信息没读到"); return; }
    std::vector<uint8_t> b(n); GetSystemFirmwareTable('RSMB', 0, b.data(), n); size_t p = 8;
    while (p + 4 <= b.size()) { uint8_t ty = b[p], len = b[p + 1]; if (len < 4 || p + len > b.size()) break; size_t s = p + len; std::vector<std::string> str; while (s < b.size() && b[s]) { std::string x((char*)&b[s], strnlen((char*)&b[s], b.size() - s)); s += x.size() + 1; str.push_back(x); } if (str.empty()) ++s;
        auto u16at = [&](size_t o) -> unsigned { return o + 1 < len ? b[p + o] | b[p + o + 1] << 8 : 0; };
        if (ty == 17 && len >= 0x15) { ++v.ramSlots; unsigned sz = u16at(0x0C); double mb = sz == 0x7FFF && len >= 0x20 ? (double)(b[p + 0x1C] | b[p + 0x1D] << 8 | b[p + 0x1E] << 16 | (unsigned)b[p + 0x1F] << 24) : sz & 0x8000 ? (sz & 0x7FFF) / 1024.0 : sz;
            if (mb > 0) { RamStick r; r.sizeMB = mb; r.ratedMhz = (int)u16at(0x15); r.mhz = len > 0x21 ? (int)u16at(0x20) : r.ratedMhz; auto S = [&](size_t o) { size_t i = o < len ? b[p + o] : 0; return i && i <= str.size() ? str[i - 1] : std::string(); }; r.slot = S(0x10);
                std::string part = S(0x1A); std::smatch m; if (std::regex_search(part, m, std::regex("(2666|2800|2933|3000|3200|3333|3466|3600|3733|4000|4400|4800|5200|5600|6000|6200|6400|6600|6800|7200|7600|8000)"))) r.ratedMhz = std::max(r.ratedMhz, std::stoi(m[1])); v.sticks.push_back(r); } }
        if (ty == 127) break; p = s + 1; }
}

static void readLogs(Inventory& v) {
    struct Q { const char* kind; const wchar_t* prov; const wchar_t* ids; }; const Q qs[] = {{"tdr", L"Display", L"EventID=4101"}, {"whea", L"Microsoft-Windows-WHEA-Logger", L"EventID=17 or EventID=18 or EventID=19 or EventID=46 or EventID=47"}, {"disk", L"disk", L"EventID=7 or EventID=51 or EventID=153"}, {"cpucap", L"Microsoft-Windows-Kernel-Processor-Power", L"EventID=37"}};
    for (auto& q : qs) { std::wstring x = std::wstring(L"*[System[Provider[@Name='") + q.prov + L"'] and (" + q.ids + L") and TimeCreated[timediff(@SystemTime) <= 1209600000]]]";
        EVT_HANDLE h = EvtQuery(nullptr, L"System", x.c_str(), EvtQueryChannelPath | EvtQueryReverseDirection); if (!h) continue; LogHit l; l.kind = q.kind; EVT_HANDLE e[32]; DWORD got = 0; bool first = true;
        while (l.count < 500) { SetLastError(0); if (!EvtNext(h, 32, e, 5000, 0, &got)) { if (GetLastError() != ERROR_NO_MORE_ITEMS) v.notes.push_back(std::string("系统日志没读完：") + q.kind); break; } for (DWORD i = 0; i < got; ++i) { if (first) { first = false; EVT_HANDLE c = EvtCreateRenderContext(0, nullptr, EvtRenderContextSystem); BYTE b[4096]; DWORD u, pc; if (c && EvtRender(c, e[i], EvtRenderEventValues, sizeof b, b, &u, &pc)) { auto* va = (EVT_VARIANT*)b; ULARGE_INTEGER t; t.QuadPart = va[EvtSystemTimeCreated].FileTimeVal; FILETIME f{t.LowPart, t.HighPart}, lf; SYSTEMTIME st; FileTimeToLocalFileTime(&f, &lf); FileTimeToSystemTime(&lf, &st); char d[32]; snprintf(d, 32, "%d 月 %d 日", st.wMonth, st.wDay); l.last = d; } if (c) EvtClose(c); } ++l.count; EvtClose(e[i]); } }
        EvtClose(h); if (l.count) v.logs.push_back(l); }
}

static void readDevices(Inventory& v) {
    UINT n = 0; GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)); std::vector<RAWINPUTDEVICELIST> l(n); if (n) n = GetRawInputDeviceList(l.data(), &n, sizeof(RAWINPUTDEVICELIST)); if (n == (UINT)-1) return; std::set<std::string> seen;
    for (UINT i = 0; i < n; ++i) { if (l[i].dwType > RIM_TYPEKEYBOARD) continue; UINT s = 0; GetRawInputDeviceInfoW(l[i].hDevice, RIDI_DEVICENAME, nullptr, &s); std::wstring nm(s + 1, 0); GetRawInputDeviceInfoW(l[i].hDevice, RIDI_DEVICENAME, nm.data(), &s); nm.resize(wcslen(nm.c_str())); std::wstring up = nm; for (auto& c : up) c = towupper(c); if (up.find(L"ROOT#") != std::wstring::npos) continue;
        InputDev d; d.kind = l[i].dwType == RIM_TYPEMOUSE ? "mouse" : "keyboard"; d.link = up.find(L"00001812-0000-1000") != std::wstring::npos || up.find(L"BTHENUM") != std::wstring::npos || up.find(L"00001124-0000-1000") != std::wstring::npos ? "bluetooth" : up.find(L"ACPI#") != std::wstring::npos ? "ps2" : "usb";
        HANDLE h = CreateFileW(nm.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { wchar_t b[128]{}; if (HidD_GetProductString(h, b, sizeof b - 2)) d.name = u8(b); CloseHandle(h); }
        auto ln = lowS(d.name); if (d.link == "usb") for (auto* k : {"receiver", "wireless", "dongle", "2.4g", "lightspeed", "hyperspeed", "slipstream", "无线", "接收器"}) if (ln.find(k) != std::string::npos) d.link = "receiver";
        if (d.name.empty()) d.name = d.link == "ps2" ? "内置设备" : "未命名设备"; if (seen.insert(d.kind + d.name + d.link).second) v.devices.push_back(d); }
    // 同一个接收器常同时报成键盘和鼠标，这里不强行拆
}

void readInventory(Inventory& v, uint32_t pid, HWND wnd) {
    v = {};
    { using F = LONG(WINAPI*)(RTL_OSVERSIONINFOW*); RTL_OSVERSIONINFOW o{sizeof o}; if (auto f = (F)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")) f(&o); v.build = (int)o.dwBuildNumber; v.os = std::string(o.dwBuildNumber >= 22000 ? "Windows 11 " : "Windows 10 ") + u8(regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"DisplayVersion")); }
    v.cpu = u8(regStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString")); while (!v.cpu.empty() && v.cpu.back() == ' ') v.cpu.pop_back();
    { DWORD n = 0; GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &n); std::vector<uint8_t> b(n); if (n && GetLogicalProcessorInformationEx(RelationProcessorCore, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)b.data(), &n)) { std::set<int> ec; for (DWORD p = 0; p < n;) { auto* i = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)&b[p]; ++v.cores; ec.insert(((BYTE*)&i->Processor)[1]); p += i->Size; } v.hybrid = ec.size() > 1; } v.threads = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }
    { MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); v.ramMB = m.ullTotalPhys / 1048576.0; } readSmbios(v);
    // 显卡
    IDXGIFactory1* f = nullptr; if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) { IDXGIAdapter1* a; for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; ++i) { DXGI_ADAPTER_DESC1 d; a->GetDesc1(&d); a->Release(); if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE || d.VendorId == 0x1414) continue; Gpu g; g.name = u8(d.Description); g.vramMB = d.DedicatedVideoMemory / 1048576.0; g.integrated = looksIntegrated(d.Description, d.VendorId, d.DedicatedVideoMemory); bool dup = false; for (auto& x : v.gpus) dup |= x.name == g.name; if (!dup) v.gpus.push_back(g); } f->Release(); }
    for (int i = 0; i < 12; ++i) { wchar_t p[200]; swprintf(p, 200, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\%04d", i); auto n = u8(regStr(HKEY_LOCAL_MACHINE, p, L"DriverDesc")); for (auto& g : v.gpus) if (g.name == n) { g.driver = u8(regStr(HKEY_LOCAL_MACHINE, p, L"DriverVersion")); g.driverDate = u8(regStr(HKEY_LOCAL_MACHINE, p, L"DriverDate")); } }
    // 显示器
    std::map<std::wstring, std::string> friendly; { UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) == ERROR_SUCCESS) { std::vector<DISPLAYCONFIG_PATH_INFO> P(np); std::vector<DISPLAYCONFIG_MODE_INFO> M(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, P.data(), &nm, M.data(), nullptr) == ERROR_SUCCESS) for (UINT32 i = 0; i < np; ++i) { DISPLAYCONFIG_SOURCE_DEVICE_NAME s{}; s.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, P[i].sourceInfo.adapterId, P[i].sourceInfo.id}; DISPLAYCONFIG_TARGET_DEVICE_NAME t{}; t.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, P[i].targetInfo.adapterId, P[i].targetInfo.id}; if (!DisplayConfigGetDeviceInfo(&s.header) && !DisplayConfigGetDeviceInfo(&t.header)) friendly[s.viewGdiDeviceName] = u8(t.monitorFriendlyDeviceName); } } }
    MONITORINFOEXW gm{}; gm.cbSize = sizeof gm; bool hasGm = wnd && GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &gm);
    DISPLAY_DEVICEW dd{}; dd.cb = sizeof dd; for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i, dd.cb = sizeof dd) { if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue; DEVMODEW m{}; m.dmSize = sizeof m; if (!EnumDisplaySettingsExW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &m, 0)) continue; Monitor o; o.w = m.dmPelsWidth; o.h = m.dmPelsHeight; o.hz = m.dmDisplayFrequency; o.maxHz = o.hz; o.primary = dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE; o.gpu = u8(dd.DeviceString); o.name = friendly[dd.DeviceName]; o.dev = u8(dd.DeviceName); o.gameOn = hasGm && !wcscmp(gm.szDevice, dd.DeviceName);
        DEVMODEW x{}; x.dmSize = sizeof x; for (DWORD k = 0; EnumDisplaySettingsExW(dd.DeviceName, k, &x, 0); ++k) if ((int)x.dmPelsWidth == o.w && (int)x.dmPelsHeight == o.h && !(x.dmDisplayFlags & DM_INTERLACED)) o.maxHz = std::max(o.maxHz, (int)x.dmDisplayFrequency); v.monitors.push_back(o); }
    // 电源
    { GUID* g = nullptr; if (PowerGetActiveScheme(nullptr, &g) == ERROR_SUCCESS && g) { v.planGuid = guidStr(*g); wchar_t n[256]; DWORD s = sizeof n; if (PowerReadFriendlyName(nullptr, g, nullptr, nullptr, (UCHAR*)n, &s) == ERROR_SUCCESS) v.plan = u8(n);
        static const GUID proc{0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}}, mn{0x893dee8e, 0x2bef, 0x41e0, {0x89, 0xc6, 0xb5, 0x5d, 0x09, 0x29, 0x96, 0x4c}}, mx{0xbc5038f7, 0x23e0, 0x4960, {0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec}}, usb{0x2a737441, 0x1930, 0x4402, {0x8d, 0x77, 0xb2, 0xbe, 0xbb, 0xa3, 0x08, 0xa3}}, us{0x48e6b7a6, 0x50f5, 0x4782, {0xa5, 0xd4, 0x53, 0xbb, 0x8f, 0x07, 0xe2, 0x26}};
        DWORD x; if (PowerReadACValueIndex(nullptr, g, &proc, &mn, &x) == ERROR_SUCCESS) v.minCpu = (int)x; if (PowerReadACValueIndex(nullptr, g, &proc, &mx, &x) == ERROR_SUCCESS) v.maxCpu = (int)x; if (PowerReadACValueIndex(nullptr, g, &usb, &us, &x) == ERROR_SUCCESS) v.usbSuspend = (int)x; LocalFree(g); }
      if (HMODULE h = LoadLibraryW(L"powrprof.dll")) { using F = DWORD(WINAPI*)(GUID*); if (auto q = (F)(void*)GetProcAddress(h, "PowerGetEffectiveOverlayScheme")) { GUID o{}; if (!q(&o)) { auto s = guidStr(o); v.overlay = s.rfind("ded574b5", 0) == 0 ? "最佳性能" : s.rfind("961cc777", 0) == 0 ? "最佳能效" : s.rfind("3af9b8d9", 0) == 0 ? "更好的性能" : "平衡"; } } }
      SYSTEM_POWER_STATUS s{}; if (GetSystemPowerStatus(&s)) { v.laptop = s.BatteryFlag != 128 && s.BatteryFlag != 255; v.onBattery = v.laptop && s.ACLineStatus == 0; v.saver = s.SystemStatusFlag == 1; } }
    // 系统里和游戏有关的开关
    v.gameMode = regDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
    v.gameDvr = regDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"HistoricalCaptureEnabled", 0) == 1;
    { auto s = regStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", L"DirectXUserGlobalSettings"); v.winGameOpt = s.find(L"SwapEffectUpgradeEnable=1") != std::wstring::npos; }
    std::wstring path = pid ? procPath(pid) : L"";
    v.gamePath = u8(path);
    if (!path.empty()) { auto s = regStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", path.c_str()); auto i = s.find(L"GpuPreference="); v.gamePref = i == std::wstring::npos ? 0 : _wtoi(s.c_str() + i + 14); }
    { int m[3]{}; if (SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0)) v.mouseAccel = m[2] != 0; int sp = 0; if (SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &sp, 0)) v.mouseSpeed = sp; }
    { STICKYKEYS k{sizeof k}; if (SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof k, &k, 0)) { v.stickyOn = !!(k.dwFlags & SKF_STICKYKEYSON); v.stickyKey = !!(k.dwFlags & SKF_HOTKEYACTIVE); } FILTERKEYS q{sizeof q}; if (SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof q, &q, 0)) { v.filterOn = !!(q.dwFlags & FKF_FILTERKEYSON); v.filterKey = !!(q.dwFlags & FKF_HOTKEYACTIVE); } TOGGLEKEYS t{sizeof t}; if (SystemParametersInfoW(SPI_GETTOGGLEKEYS, sizeof t, &t, 0)) { v.toggleOn = !!(t.dwFlags & TKF_TOGGLEKEYSON); v.toggleKey = !!(t.dwFlags & TKF_HOTKEYACTIVE); } }
    { HKL l[32]; int n = GetKeyboardLayoutList(32, l); v.layouts = n; for (int i = 0; i < n; ++i) if (PRIMARYLANGID(LOWORD((DWORD_PTR)l[i])) == LANG_CHINESE) v.imeChinese = true; }
    { auto s = regStr(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"PagingFiles"); v.pagefile = s.empty() ? 0 : s[0] == L'?' ? 1 : 2; }
    // 硬盘
    { wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); ULARGE_INTEGER fr; std::wstring sd(w, 3); if (GetDiskFreeSpaceExW(sd.c_str(), &fr, nullptr, nullptr)) v.sysDriveFreeGB = fr.QuadPart / 1073741824.0;
      std::wstring gd = path.size() > 2 && path[1] == L':' ? path.substr(0, 3) : sd; v.gameDrive = u8(gd.substr(0, 2)); if (GetDiskFreeSpaceExW(gd.c_str(), &fr, nullptr, nullptr)) v.gameDriveFreeGB = fr.QuadPart / 1073741824.0;
      HANDLE h = CreateFileW((L"\\\\.\\" + gd.substr(0, 2)).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { STORAGE_PROPERTY_QUERY q{}; q.PropertyId = StorageDeviceSeekPenaltyProperty; q.QueryType = PropertyStandardQuery; DEVICE_SEEK_PENALTY_DESCRIPTOR d{}; DWORD n; if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, &d, sizeof d, &n, nullptr)) v.gameDriveSsd = !d.IncursSeekPenalty; CloseHandle(h); } }
    v.startup = readStartup();
    { static const std::pair<const char*, const char*> ov[] = {{"discord.exe", "Discord"}, {"nvidia overlay.exe", "NVIDIA 悬浮层"}, {"nvidia share.exe", "NVIDIA 悬浮层"}, {"rtss.exe", "RTSS 帧数显示"}, {"gamebar.exe", "Xbox Game Bar"}, {"obs64.exe", "OBS 录屏"}, {"overwolf.exe", "Overwolf"}, {"wegame.exe", "WeGame"}, {"bandicam.exe", "Bandicam 录屏"}, {"msiafterburner.exe", "微星小飞机"}, {"steamwebhelper.exe", ""}, {"wallpaper64.exe", "Wallpaper Engine 动态壁纸"}, {"wallpaper32.exe", "Wallpaper Engine 动态壁纸"}};
      std::set<std::string> s; for (auto& p : listProcs()) for (auto& [e, n] : ov) if (*n && lowS(p.name) == e) s.insert(n); v.overlays.assign(s.begin(), s.end()); }
    readLogs(v); readDevices(v);
    // 网卡：只问本机走哪块网卡，不发数据
    { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = 0x08080808; DWORD ix = 0; if (GetBestInterfaceEx((sockaddr*)&a, &ix) == NO_ERROR) { MIB_IF_ROW2 r{}; r.InterfaceIndex = ix; if (GetIfEntry2(&r) == NO_ERROR) { v.nic = u8(r.Description); v.wifi = r.Type == IF_TYPE_IEEE80211; v.linkMbps = r.ReceiveLinkSpeed / 1e6; } } }
}

// ================================================================= 每秒一次的读数
struct Nvml { HMODULE h = nullptr; void* dev = nullptr; template <class T> T fn(const char* n) { return (T)(void*)GetProcAddress(h, n); }
    int (*temp)(void*, int, unsigned*) = nullptr; int (*clk)(void*, int, unsigned*) = nullptr; int (*mclk)(void*, int, unsigned*) = nullptr; int (*thr)(void*, unsigned long long*) = nullptr; int (*pw)(void*, unsigned*) = nullptr; int (*util)(void*, unsigned*) = nullptr; int (*mem)(void*, unsigned long long*) = nullptr;
    void open() { h = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!h) return; auto in = fn<int (*)()>("nvmlInit_v2"); auto get = fn<int (*)(unsigned, void**)>("nvmlDeviceGetHandleByIndex_v2"); if (!in || !get || in() || get(0, &dev)) { dev = nullptr; return; }
        temp = fn<decltype(temp)>("nvmlDeviceGetTemperature"); clk = fn<decltype(clk)>("nvmlDeviceGetClockInfo"); mclk = fn<decltype(mclk)>("nvmlDeviceGetMaxClockInfo"); thr = fn<decltype(thr)>("nvmlDeviceGetCurrentClocksThrottleReasons"); pw = fn<decltype(pw)>("nvmlDeviceGetPowerUsage"); util = fn<decltype(util)>("nvmlDeviceGetUtilizationRates"); mem = fn<decltype(mem)>("nvmlDeviceGetMemoryInfo"); } };

struct Sensors::P {
    PDH_HQUERY q = nullptr, gq = nullptr; PDH_HCOUNTER perf{}, lim{}, pin{}, dms{}, dq{}, eng{}, gded{}, gsh{}, aded{};
    Nvml nv; LUID luid{}; UINT hAd = 0; double vramTotal = 0;
    std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> last; ULONGLONG lastT = 0; std::vector<uint64_t> cpuPrev; ULONGLONG rx = 0, tx = 0; DWORD seg = 0, ret = 0; DWORD ifx = 0;
    HANDLE wl = nullptr; GUID wif{}; bool wok = false; DOT11_MAC_ADDRESS bss{}; bool hasBss = false; HMODULE hw = nullptr; HANDLE icmp = INVALID_HANDLE_VALUE; IPAddr gw = 0;
    decltype(&WlanQueryInterface) wq = nullptr; decltype(&WlanFreeMemory) wf = nullptr;
    std::map<std::string, std::string> luidName;
    static double val(PDH_HCOUNTER c) { PDH_FMT_COUNTERVALUE v; return c && PdhGetFormattedCounterValue(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &v) == ERROR_SUCCESS && v.CStatus <= 1 ? v.doubleValue : -1; }
    static void each(PDH_HCOUNTER c, const std::function<void(const wchar_t*, double)>& f) { if (!c) return; DWORD s = 0, n = 0; if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &s, &n, nullptr) != (PDH_STATUS)PDH_MORE_DATA) return; std::vector<uint8_t> b(s); auto* i = (PDH_FMT_COUNTERVALUE_ITEM_W*)b.data(); if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &s, &n, i) == ERROR_SUCCESS) for (DWORD k = 0; k < n; ++k) if (i[k].FmtValue.CStatus <= 1) f(i[k].szName, i[k].FmtValue.doubleValue); }
    static uint32_t pidOf(const wchar_t* n) { auto* p = wcsstr(n, L"pid_"); return p ? (uint32_t)_wtoi(p + 4) : 0; }
};
Sensors::Sensors() : p(std::make_unique<P>()) {
    auto add = [](PDH_HQUERY q, const wchar_t* n, PDH_HCOUNTER* c) { if (PdhAddEnglishCounterW(q, n, 0, c) != ERROR_SUCCESS) *c = nullptr; };
    if (PdhOpenQueryW(nullptr, 0, &p->q) == ERROR_SUCCESS) { add(p->q, L"\\Processor Information(_Total)\\% Processor Performance", &p->perf); add(p->q, L"\\Processor Information(_Total)\\% Performance Limit", &p->lim); add(p->q, L"\\Memory\\Pages Input/sec", &p->pin); add(p->q, L"\\PhysicalDisk(_Total)\\Avg. Disk sec/Transfer", &p->dms); add(p->q, L"\\PhysicalDisk(_Total)\\Current Disk Queue Length", &p->dq); add(p->q, L"\\GPU Process Memory(*)\\Dedicated Usage", &p->gded); add(p->q, L"\\GPU Process Memory(*)\\Shared Usage", &p->gsh); add(p->q, L"\\GPU Adapter Memory(*)\\Dedicated Usage", &p->aded); PdhCollectQueryData(p->q); }
    if (PdhOpenQueryW(nullptr, 0, &p->gq) == ERROR_SUCCESS) { add(p->gq, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", &p->eng); PdhCollectQueryData(p->gq); }
    p->nv.open();
    IDXGIFactory1* f = nullptr; if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) { IDXGIAdapter1* a; UINT64 best = 0; for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; ++i) { DXGI_ADAPTER_DESC1 d; a->GetDesc1(&d); a->Release(); if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue; char k[40]; snprintf(k, 40, "luid_0x%08lx_0x%08lx", (unsigned long)d.AdapterLuid.HighPart, (unsigned long)d.AdapterLuid.LowPart); p->luidName[k] = u8(d.Description); if (d.DedicatedVideoMemory > best) { best = d.DedicatedVideoMemory; p->luid = d.AdapterLuid; p->vramTotal = best / 1048576.0; } } f->Release(); }
    struct Open { LUID l; UINT h; } o{p->luid, 0}; if (HMODULE g = GetModuleHandleW(L"gdi32.dll")) if (auto fn = (LONG(WINAPI*)(Open*))(void*)GetProcAddress(g, "D3DKMTOpenAdapterFromLuid")) if (p->luid.LowPart && !fn(&o)) p->hAd = o.h;
    { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = 0x08080808; GetBestInterfaceEx((sockaddr*)&a, &p->ifx); MIB_IPFORWARDROW r{}; if (GetBestRoute(0x08080808, 0, &r) == NO_ERROR) { DWORD n = ntohl(r.dwForwardNextHop); bool lan = (n >> 24) == 10 || (n >> 20) == 0xAC1 || (n >> 16) == 0xC0A8; if (lan) p->gw = r.dwForwardNextHop; } }
    if ((p->hw = LoadLibraryW(L"wlanapi.dll"))) { auto op = (decltype(&WlanOpenHandle))(void*)GetProcAddress(p->hw, "WlanOpenHandle"); auto en = (decltype(&WlanEnumInterfaces))(void*)GetProcAddress(p->hw, "WlanEnumInterfaces"); p->wq = (decltype(p->wq))(void*)GetProcAddress(p->hw, "WlanQueryInterface"); p->wf = (decltype(p->wf))(void*)GetProcAddress(p->hw, "WlanFreeMemory"); DWORD ver; PWLAN_INTERFACE_INFO_LIST l = nullptr; if (op && en && p->wq && p->wf && !op(2, nullptr, &ver, &p->wl) && !en(p->wl, nullptr, &l) && l) { for (DWORD i = 0; i < l->dwNumberOfItems; ++i) if (l->InterfaceInfo[i].isState == wlan_interface_state_connected) { p->wif = l->InterfaceInfo[i].InterfaceGuid; p->wok = true; } p->wf(l); } }
}
Sensors::~Sensors() { if (p->q) PdhCloseQuery(p->q); if (p->gq) PdhCloseQuery(p->gq); if (p->icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(p->icmp); }

std::unordered_map<uint32_t, float> Sensors::gpuByPid() { std::unordered_map<uint32_t, float> m; if (p->gq && PdhCollectQueryData(p->gq) == ERROR_SUCCESS) P::each(p->eng, [&](const wchar_t* n, double v) { m[P::pidOf(n)] += (float)v; }); return m; }
std::string Sensors::gpuOfGame(uint32_t pid) { std::map<std::string, double> m; P::each(p->eng, [&](const wchar_t* n, double v) { if (P::pidOf(n) != pid) return; auto s = lowS(u8(n)); auto i = s.find("luid_"); if (i != std::string::npos) m[s.substr(i, 26)] += v; }); std::string b; double mx = 1; for (auto& [k, v] : m) if (v > mx) { mx = v; for (auto& [l, n] : p->luidName) if (lowS(l) == k) b = n; } return b; }

Sample Sensors::tick(double t, uint32_t pid, Recording& r, bool ping) {
    Sample s; s.t = t; PdhCollectQueryData(p->q);
    s.cpuPerf = (float)P::val(p->perf); s.cpuLimit = (float)P::val(p->lim); s.pageIn = (float)P::val(p->pin); { double d = P::val(p->dms); s.diskMs = d >= 0 ? (float)(d * 1000) : -1; } s.diskQueue = (float)P::val(p->dq);
    // 处理器总占用、最忙的一个核
    { using F = LONG(NTAPI*)(ULONG, PVOID, ULONG, PULONG); static F q = (F)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"); struct X { LARGE_INTEGER idle, kern, user, d, i; ULONG n; }; std::vector<X> x(256); ULONG n = 0; if (q && !q(8, x.data(), (ULONG)(x.size() * sizeof(X)), &n)) { size_t c = n / sizeof(X); bool had = p->cpuPrev.size() == c * 2; if (!had) p->cpuPrev.assign(c * 2, 0); double si = 0, st = 0, mx = 0; for (size_t i = 0; i < c; ++i) { uint64_t id = x[i].idle.QuadPart, to = x[i].kern.QuadPart + x[i].user.QuadPart; double di = (double)(id - p->cpuPrev[i * 2]), dt = (double)(to - p->cpuPrev[i * 2 + 1]); p->cpuPrev[i * 2] = id; p->cpuPrev[i * 2 + 1] = to; if (dt > 0) { si += di; st += dt; mx = std::max(mx, 1 - di / dt); } } if (had && st > 0) { s.cpu = (float)(100 * (1 - si / st)); s.cpuMaxCore = (float)(100 * mx); } } }
    { MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); s.ramFreeMB = m.ullAvailPhys / 1048576.f; s.commitPct = m.ullTotalPageFile ? (float)(100.0 * (m.ullTotalPageFile - m.ullAvailPageFile) / m.ullTotalPageFile) : -1; }
    // 每个程序
    { ULONGLONG now = GetTickCount64(); double dt = p->lastT ? (now - p->lastT) / 1000.0 : 0; std::vector<TopProc> v; std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> cur; DWORD me = GetCurrentProcessId(); int th = std::max(1, (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)); for (auto& x : listProcs()) { if (!x.pid) continue; cur[x.pid] = {x.cpu, x.io}; if (x.pid == pid || x.pid == me || dt <= 0) continue; auto it = p->last.find(x.pid); if (it == p->last.end()) continue; float c = (float)((x.cpu - it->second.first) / 1e7 / dt / th * 100), io = (float)((x.io - it->second.second) / 1048576.0 / dt); if (c > 1 || io > 5) v.push_back({r.nameId(x.name), c, io}); } std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.cpu + a.ioMBs * 0.1f > b.cpu + b.ioMBs * 0.1f; }); for (size_t i = 0; i < 3 && i < v.size(); ++i) s.top[i] = v[i]; p->last.swap(cur); p->lastT = now; }
    // 显卡
    auto gu = gpuByPid(); if (!gu.empty()) { float sum = 0; for (auto& [k, x] : gu) sum += x; s.gpuUtil = std::min(100.f, sum); }
    { double d = 0, sh = 0, tot = 0; bool any = false; P::each(p->gded, [&](const wchar_t* n, double v) { if (pid && P::pidOf(n) == pid) { d += v; any = true; } }); P::each(p->gsh, [&](const wchar_t* n, double v) { if (pid && P::pidOf(n) == pid) sh += v; }); double mx = -1; P::each(p->aded, [&](const wchar_t*, double v) { mx = std::max(mx, v); }); (void)tot; if (any) { s.vramGameMB = (float)(d / 1048576); s.sharedGameMB = (float)(sh / 1048576); } if (mx >= 0 && p->vramTotal > 256) { s.vramUsedMB = (float)(mx / 1048576); s.vramTotalMB = (float)p->vramTotal; } }
    if (p->nv.dev) { unsigned u[2]; auto& n = p->nv; if (n.temp && !n.temp(n.dev, 0, u)) s.gpuTemp = (float)u[0]; if (n.clk && !n.clk(n.dev, 0, u)) s.gpuClk = (float)u[0]; if (n.mclk && !n.mclk(n.dev, 0, u)) s.gpuMaxClk = (float)u[0]; if (n.pw && !n.pw(n.dev, u)) s.gpuPowerW = u[0] / 1000.f; unsigned long long l[3]; if (n.thr && !n.thr(n.dev, l)) s.gpuThrottle = (uint32_t)l[0]; if (n.util && !n.util(n.dev, u)) s.gpuUtil = std::max(s.gpuUtil, (float)u[0]); if (n.mem && !n.mem(n.dev, l)) { s.vramTotalMB = l[0] / 1048576.f; s.vramUsedMB = l[2] / 1048576.f; } }
    else if (p->hAd) { struct Q { UINT h; UINT type; void* d; UINT n; }; static auto fn = (LONG(WINAPI*)(Q*))(void*)GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "D3DKMTQueryAdapterInfo"); struct Ad { UINT32 i; ULONGLONG mf, mmf, mmo, mb, pb; ULONG fan, power, temp; UCHAR o; } a{}; Q q{p->hAd, 62, &a, sizeof a}; if (fn && !fn(&q) && a.temp > 0 && a.temp < 1500) s.gpuTemp = a.temp / 10.f; struct No { UINT32 n, i; ULONGLONG f, mf, mo; ULONG v, mv, vo; ULONGLONG l; } b{}; Q q2{p->hAd, 61, &b, sizeof b}; if (fn && !fn(&q2) && b.f) { s.gpuClk = (float)(b.f / 1e6); s.gpuMaxClk = (float)(b.mf / 1e6); } }
    // 网络：只读本机计数
    { MIB_IF_ROW2 x{}; x.InterfaceIndex = p->ifx; if (p->ifx && GetIfEntry2(&x) == NO_ERROR) { s.nicErr = (uint32_t)(x.InErrors + x.OutErrors); s.nicDrop = (uint32_t)(x.InDiscards + x.OutDiscards); if (p->rx) { s.rxKB = (float)((x.InOctets - p->rx) / 1024.0); s.txKB = (float)((x.OutOctets - p->tx) / 1024.0); } p->rx = x.InOctets; p->tx = x.OutOctets; }
      MIB_TCPSTATS a{}, b{}; if (GetTcpStatisticsEx(&a, AF_INET) == NO_ERROR) { GetTcpStatisticsEx(&b, AF_INET6); DWORD sg = a.dwOutSegs + b.dwOutSegs, rt = a.dwRetransSegs + b.dwRetransSegs; if (p->seg && sg - p->seg > 50) s.tcpRetransPct = 100.f * (rt - p->ret) / (sg - p->seg); p->seg = sg; p->ret = rt; } }
    if (p->wok) { DWORD n; PVOID d = nullptr; if (!p->wq(p->wl, &p->wif, wlan_intf_opcode_current_connection, nullptr, &n, &d, nullptr) && d) { auto* c = (WLAN_CONNECTION_ATTRIBUTES*)d; s.wifiSignal = (float)c->wlanAssociationAttributes.wlanSignalQuality; s.wifiRateMbps = c->wlanAssociationAttributes.ulRxRate / 1000.f; if (p->hasBss && memcmp(p->bss, c->wlanAssociationAttributes.dot11Bssid, 6)) { Event e; e.t = t; e.kind = Ev::WifiRoam; r.events.push_back(e); } memcpy(p->bss, c->wlanAssociationAttributes.dot11Bssid, 6); p->hasBss = true; p->wf(d); } }
    if (ping && p->gw) { if (p->icmp == INVALID_HANDLE_VALUE) p->icmp = IcmpCreateFile(); char dat[8]{}; BYTE rp[sizeof(ICMP_ECHO_REPLY) + 64]; if (p->icmp != INVALID_HANDLE_VALUE) { DWORD k = IcmpSendEcho(p->icmp, p->gw, dat, 8, nullptr, rp, sizeof rp, 300); auto* e = (ICMP_ECHO_REPLY*)rp; s.gatewayMs = k && e->Status == IP_SUCCESS ? (float)e->RoundTripTime : -2; } }
    { SYSTEM_POWER_STATUS x{}; if (GetSystemPowerStatus(&x)) s.battery = x.ACLineStatus == 0; }
    return s;
}

} // namespace kzn
