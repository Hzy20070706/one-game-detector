// 每一项改动：先把旧值写进“还原记录”，再改；还原就是把旧值写回去。
#include "sys.h"
#include "fixes.h"
#include "../../third_party/json.hpp"
#include <powrprof.h>
#include <fstream>
#include <mutex>
using json = nlohmann::json;
namespace kzn {
namespace {
std::mutex gm; std::wstring logPath() { return dataDir() + L"\\还原记录.json"; }
json load() { FILE* f = _wfopen(logPath().c_str(), L"rb"); if (!f) return json::array(); std::string s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); auto j = json::parse(s, nullptr, false); return j.is_array() ? j : json::array(); }
bool save(const json& j) { auto t = logPath() + L".new"; FILE* f = _wfopen(t.c_str(), L"wb"); if (!f) return false; auto s = j.dump(1, ' ', false, json::error_handler_t::replace); bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); ok = fclose(f) == 0 && ok; return ok && MoveFileExW(t.c_str(), logPath().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
HKEY rootOf(const std::string& s) { return s == "HKLM" ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER; }
// 任意注册表值：读旧值（含“原来没有”）
json regGet(const std::string& root, const std::wstring& path, const std::wstring& name) { json j{{"root", root}, {"path", u8(path)}, {"name", u8(name)}}; HKEY k; if (RegOpenKeyExW(rootOf(root), path.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k)) return j; DWORD ty, n = 0; if (!RegQueryValueExW(k, name.c_str(), nullptr, &ty, nullptr, &n)) { std::vector<uint8_t> b(n); if (!RegQueryValueExW(k, name.c_str(), nullptr, &ty, b.data(), &n)) { b.resize(n); j["type"] = ty; j["data"] = b; } } RegCloseKey(k); return j; }
bool regSet(const std::string& root, const std::wstring& path, const std::wstring& name, DWORD ty, const void* d, DWORD n) { HKEY k; if (RegCreateKeyExW(rootOf(root), path.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &k, nullptr)) return false; bool ok = !RegSetValueExW(k, name.c_str(), 0, ty, (const BYTE*)d, n); RegCloseKey(k); return ok; }
bool regBack(const json& j) { auto p = u16(j["path"]), n = u16(j["name"]); if (j.contains("data")) { auto b = j["data"].get<std::vector<uint8_t>>(); return regSet(j["root"], p, n, j["type"], b.data(), (DWORD)b.size()); } HKEY k; if (RegOpenKeyExW(rootOf(j["root"]), p.c_str(), 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &k)) return true; LONG e = RegDeleteValueW(k, n.c_str()); RegCloseKey(k); return !e || e == ERROR_FILE_NOT_FOUND; }
const GUID gHigh{0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}}, gBal{0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}}, gProc{0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}}, gMax{0xbc5038f7, 0x23e0, 0x4960, {0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec}}, gUsb{0x2a737441, 0x1930, 0x4402, {0x8d, 0x77, 0xb2, 0xbe, 0xbb, 0xa3, 0x08, 0xa3}}, gUs{0x48e6b7a6, 0x50f5, 0x4782, {0xa5, 0xd4, 0x53, 0xbb, 0x8f, 0x07, 0xe2, 0x26}}, gBest{0xded574b5, 0x45a0, 0x4f42, {0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38}};
std::string hex(const GUID& g) { std::string s; auto* p = (const uint8_t*)&g; char b[3]; for (int i = 0; i < 16; ++i) { snprintf(b, 3, "%02x", p[i]); s += b; } return s; }
GUID unhex(const std::string& s) { GUID g{}; auto* p = (uint8_t*)&g; for (int i = 0; i < 16 && i * 2 + 1 < (int)s.size(); ++i) p[i] = (uint8_t)std::stoi(s.substr(i * 2, 2), nullptr, 16); return g; }
GUID active() { GUID* g = nullptr, o{}; if (!PowerGetActiveScheme(nullptr, &g) && g) { o = *g; LocalFree(g); } return o; }
using OvG = DWORD(WINAPI*)(GUID*); using OvS = DWORD(WINAPI*)(GUID);
const wchar_t kGpu[] = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
const wchar_t kAppr[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";
struct SU { std::string root, sub, name; };
SU split(const std::string& id) { auto a = id.find('|'), b = id.find('|', a + 1); return {id.substr(0, a), id.substr(a + 1, b - a - 1), id.substr(b + 1)}; }
const Monitor* mon(const Inventory& v) { for (auto& m : v.monitors) if (m.gameOn) return m.maxHz > m.hz + 10 ? &m : nullptr; for (auto& m : v.monitors) if (m.primary) return m.maxHz > m.hz + 10 ? &m : nullptr; return nullptr; }
}

FixInfo fixInfo(const std::string& id, const Inventory& v) {
    FixInfo f; f.id = id; auto has = [&](const char* p) { return id.rfind(p, 0) == 0; };
    if (id == "refresh") { auto* m = mon(v); f.title = m ? "把刷新率调到 " + std::to_string(m->maxHz) + " Hz" : "调高刷新率"; f.change = "只改这块显示器的刷新率，分辨率不动。改完 15 秒内没点确认会自动变回去。"; f.confirmScreen = true; }
    else if (id == "accel") { f.title = "关掉指针加速"; f.change = "把系统鼠标设置里的“提高指针精确度”取消勾选。桌面上鼠标手感会变，要适应一两天。"; }
    else if (id == "stickykeys") { f.title = "关掉粘滞键弹窗"; f.change = "关掉连按 5 次 Shift 触发粘滞键、按住 Num 触发切换键的快捷方式。"; }
    else if (id == "filterkeys") { f.title = "关掉筛选键"; f.change = "关掉筛选键和按住右 Shift 8 秒触发它的快捷方式。"; }
    else if (id == "dvr") { f.title = "关掉后台录屏"; f.change = "关掉 Windows 的“在后台录制”。手动录屏不受影响。"; }
    else if (id == "gamemode") { f.title = "打开游戏模式"; f.change = "打开系统设置里的“游戏模式”。"; }
    else if (id == "power") { f.title = "换成性能模式"; f.change = "切到高性能电源计划（没有就用平衡），处理器上限改回 100%。笔记本会更费电、风扇更响。"; }
    else if (id == "usbsuspend") { f.title = "关掉 USB 省电"; f.change = "不让系统为了省电暂停 USB 口。笔记本会多用一点电。"; }
    else if (id == "gpupref") { f.title = "让这个游戏用独显"; f.change = "在系统的图形设置里，把这个游戏指定为“高性能”。"; f.after = "重开游戏后生效"; }
    else if (id == "wingameopt") { f.title = "打开窗口游戏优化"; f.change = "打开系统图形设置里的“窗口化游戏优化”。"; f.after = "重开游戏后生效"; }
    else if (has("startup:")) { auto s = split(id.substr(8)); f.title = "不让 " + s.name + " 开机启动"; f.change = "和在任务管理器里点“禁用”一样，程序还在，只是不自动开。"; f.after = "下次开机生效"; }
    else if (has("close:")) { f.title = "请 " + id.substr(6) + " 退出"; f.change = "像点它窗口右上角的叉一样请它关闭，不强行结束。有没保存的东西它会先问你。"; f.undo = false; }
    return f;
}

std::string applyFix(const std::string& id, const Inventory& v, int64_t* key) {
    std::lock_guard g(gm); auto info = fixInfo(id, v); if (info.title.empty()) return "没有这一项"; if (id.rfind("close:", 0) && id != "refresh" && id != "power" && id != "usbsuspend" && otherAccount()) return "你是用另一个管理员账号打开的，改了会改到那个账号上。请用平时登录的账号打开再改。"; json d; auto has = [&](const char* p) { return id.rfind(p, 0) == 0; }; std::string err; std::function<bool()> go;
    if (has("close:")) { auto n = id.substr(6); int c = 0; for (auto& p : listProcs()) if (!_stricmp(p.name.c_str(), n.c_str())) { struct X { DWORD p; int* c; } x{p.pid, &c}; EnumWindows([](HWND w, LPARAM l) -> BOOL { auto* x = (X*)l; DWORD q; GetWindowThreadProcessId(w, &q); if (q == x->p && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { PostMessageW(w, WM_CLOSE, 0, 0); ++*x->c; } return TRUE; }, (LPARAM)&x); } return c ? "" : "它没有打开的窗口，请从右下角托盘里右键退出它"; }
    if (id == "refresh") { auto* m = mon(v); if (!m) return "没找到可以调高的显示器"; DISPLAY_DEVICEW dd{}; dd.cb = sizeof dd; std::wstring dev; DEVMODEW cur{}; cur.dmSize = sizeof cur; for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i, dd.cb = sizeof dd) if (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP && EnumDisplaySettingsExW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &cur, 0) && (m->dev.empty() || m->dev == u8(dd.DeviceName)) && (int)cur.dmPelsWidth == m->w && (int)cur.dmPelsHeight == m->h && (int)cur.dmDisplayFrequency == m->hz) { dev = dd.DeviceName; break; } if (dev.empty()) return "显示器设置和检查时不一样了，请重新检查"; d = {{"dev", u8(dev)}, {"hz", cur.dmDisplayFrequency}, {"w", cur.dmPelsWidth}, {"h", cur.dmPelsHeight}, {"to", m->maxHz}}; int hz = m->maxHz; go = [=]() mutable { cur.dmDisplayFrequency = hz; cur.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY; if (ChangeDisplaySettingsExW(dev.c_str(), &cur, nullptr, CDS_TEST, nullptr) != DISP_CHANGE_SUCCESSFUL) return false; return ChangeDisplaySettingsExW(dev.c_str(), &cur, nullptr, 0, nullptr) == DISP_CHANGE_SUCCESSFUL; }; err = "显示器没接受这个刷新率，请在系统的高级显示设置里改"; }
    else if (id == "accel") { int m[3]{}; if (!SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0)) return "读不到鼠标设置"; d = {{"m", {m[0], m[1], m[2]}}}; go = [] { int z[3] = {0, 0, 0}; return !!SystemParametersInfoW(SPI_SETMOUSE, 0, z, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }; }
    else if (id == "stickykeys") { STICKYKEYS s{sizeof s}; TOGGLEKEYS t{sizeof t}; if (!SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof s, &s, 0) || !SystemParametersInfoW(SPI_GETTOGGLEKEYS, sizeof t, &t, 0)) return "读不到这一项设置"; d = {{"s", s.dwFlags}, {"t", t.dwFlags}}; go = [s, t]() mutable { s.dwFlags &= ~(SKF_STICKYKEYSON | SKF_HOTKEYACTIVE); t.dwFlags &= ~(TKF_TOGGLEKEYSON | TKF_HOTKEYACTIVE); return SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof s, &s, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE) && SystemParametersInfoW(SPI_SETTOGGLEKEYS, sizeof t, &t, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }; }
    else if (id == "filterkeys") { FILTERKEYS s{sizeof s}; if (!SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof s, &s, 0)) return "读不到这一项设置"; d = {{"f", s.dwFlags}, {"w", s.iWaitMSec}, {"d", s.iDelayMSec}, {"r", s.iRepeatMSec}, {"b", s.iBounceMSec}}; go = [s]() mutable { s.dwFlags &= ~(FKF_FILTERKEYSON | FKF_HOTKEYACTIVE); return !!SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof s, &s, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }; }
    else if (id == "dvr" || id == "gamemode") { bool dv = id == "dvr"; std::wstring p = dv ? L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR" : L"Software\\Microsoft\\GameBar", n = dv ? L"HistoricalCaptureEnabled" : L"AutoGameModeEnabled"; d = {{"reg", json::array({regGet("HKCU", p, n)})}}; go = [=] { DWORD x = dv ? 0 : 1; return regSet("HKCU", p, n, REG_DWORD, &x, 4); }; }
    else if (id == "gpupref" || id == "wingameopt") { bool gp = id == "gpupref"; if (gp && v.gamePath.empty()) return "不知道游戏装在哪，请先录一局"; std::wstring n = gp ? u16(v.gamePath) : L"DirectXUserGlobalSettings", k = gp ? L"GpuPreference" : L"SwapEffectUpgradeEnable", val = gp ? L"2" : L"1"; auto old = regStr(HKEY_CURRENT_USER, kGpu, n.c_str()); d = {{"reg", json::array({regGet("HKCU", kGpu, n)})}}; std::wstring out; size_t i = 0; bool put = false; while (i < old.size()) { auto e = old.find(L';', i); if (e == std::wstring::npos) e = old.size(); auto it = old.substr(i, e - i); i = e + 1; if (it.empty()) continue; if (it.rfind(k + L"=", 0) == 0) { it = k + L"=" + val; put = true; } out += it + L";"; } if (!put) out += k + L"=" + val + L";"; go = [=] { return regSet("HKCU", kGpu, n, REG_SZ, out.c_str(), (DWORD)(out.size() + 1) * 2); }; }
    else if (has("startup:")) { auto s = split(id.substr(8)); std::wstring p = std::wstring(kAppr) + u16(s.sub), n = u16(s.name); d = {{"reg", json::array({regGet(s.root, p, n)})}}; go = [=] { BYTE b[12] = {3, 0, 0, 0}; FILETIME f; GetSystemTimeAsFileTime(&f); memcpy(b + 4, &f, 8); return regSet(s.root, p, n, REG_BINARY, b, 12); }; }
    else if (id == "power") { GUID a = active(); DWORD mx = 100; PowerReadACValueIndex(nullptr, &a, &gProc, &gMax, &mx); auto h = LoadLibraryW(L"powrprof.dll"); auto og = (OvG)(void*)GetProcAddress(h, "PowerGetActualOverlayScheme"); auto os = (OvS)(void*)GetProcAddress(h, "PowerSetActiveOverlayScheme"); GUID ov{}; bool hv = og && os && !og(&ov); d = {{"g", hex(a)}, {"mx", mx}}; SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps); d["acline"] = ps.ACLineStatus == 0 ? 0 : 1; if (hv) d["ov"] = hex(ov);
        go = [=]() mutable { GUID to = a; if (PowerSetActiveScheme(nullptr, &gHigh) == ERROR_SUCCESS) to = gHigh; else if (PowerSetActiveScheme(nullptr, &gBal) == ERROR_SUCCESS) to = gBal; if (IsEqualGUID(to, a) && mx < 100) { PowerWriteACValueIndex(nullptr, &a, &gProc, &gMax, 100); PowerSetActiveScheme(nullptr, &a); } bool ok = IsEqualGUID(active(), to); if (hv && !IsEqualGUID(to, gHigh)) ok = os(gBest) == ERROR_SUCCESS && ok; return ok; }; }
    else if (id == "usbsuspend") { GUID a = active(); DWORD x = 1, y = 1; PowerReadACValueIndex(nullptr, &a, &gUsb, &gUs, &x); PowerReadDCValueIndex(nullptr, &a, &gUsb, &gUs, &y); d = {{"g", hex(a)}, {"ac", x}, {"dc", y}}; go = [a] { return PowerWriteACValueIndex(nullptr, &a, &gUsb, &gUs, 0) == ERROR_SUCCESS && PowerWriteDCValueIndex(nullptr, &a, &gUsb, &gUs, 0) == ERROR_SUCCESS && PowerSetActiveScheme(nullptr, &a) == ERROR_SUCCESS; }; }
    else return "没有这一项";
    // 先记后改：万一改到一半出事，也知道原来是什么
    auto j = load(); SYSTEMTIME st; GetLocalTime(&st); char w[40]; snprintf(w, 40, "%02d-%02d %02d:%02d", st.wMonth, st.wDay, st.wHour, st.wMinute); FILETIME ft; GetSystemTimeAsFileTime(&ft); int64_t k = ((int64_t)ft.dwHighDateTime << 32 | ft.dwLowDateTime);
    j.push_back({{"key", k}, {"id", id}, {"title", info.title}, {"change", info.change}, {"when", w}, {"undone", false}, {"pending", info.confirmScreen}, {"old", d}}); if (!save(j)) return "写不了还原记录，为了能还原，这一项没有改";
    if (!go()) { j.erase(j.end() - 1); save(j); return err.empty() ? "系统没让改，可能需要管理员权限" : err; }
    if (key) *key = k; return "";
}

std::string undoFix(int64_t key) {
    std::lock_guard g(gm); auto j = load(); for (auto& e : j) { if (e.value("key", (int64_t)0) != key) continue; if (e.value("undone", false)) return ""; auto id = e["id"].get<std::string>(); auto& d = e["old"]; bool ok = false;
        try {
            if (id == "power" && d.contains("ov")) { SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps); int ac = ps.ACLineStatus == 0 ? 0 : 1; if (ac != d.value("acline", 1)) return ac ? "改的时候是用电池，请先拔掉电源再点还原" : "改的时候插着电源，请先插上电源再点还原"; }
            if (id == "refresh" && e.value("pending", false)) ok = ChangeDisplaySettingsExW(u16(d["dev"]).c_str(), nullptr, nullptr, 0, nullptr) == DISP_CHANGE_SUCCESSFUL; // 还没写进系统，回到系统里存的那一档
            else if (d.contains("reg")) { ok = true; for (auto& r : d["reg"]) ok = regBack(r) && ok; }
            else if (id == "refresh") { DEVMODEW m{}; m.dmSize = sizeof m; auto dev = u16(d["dev"]); EnumDisplaySettingsExW(dev.c_str(), ENUM_CURRENT_SETTINGS, &m, 0); m.dmPelsWidth = d["w"]; m.dmPelsHeight = d["h"]; m.dmDisplayFrequency = d["hz"]; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY; ok = ChangeDisplaySettingsExW(dev.c_str(), &m, nullptr, CDS_UPDATEREGISTRY, nullptr) == DISP_CHANGE_SUCCESSFUL; }
            else if (id == "accel") { int m[3] = {d["m"][0], d["m"][1], d["m"][2]}; ok = SystemParametersInfoW(SPI_SETMOUSE, 0, m, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }
            else if (id == "stickykeys") { STICKYKEYS s{sizeof s, d["s"]}; TOGGLEKEYS t{sizeof t, d["t"]}; ok = SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof s, &s, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE) && SystemParametersInfoW(SPI_SETTOGGLEKEYS, sizeof t, &t, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }
            else if (id == "filterkeys") { FILTERKEYS s{sizeof s, d["f"], d["w"], d["d"], d["r"], d["b"]}; ok = SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof s, &s, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }
            else if (id == "power") { GUID a = unhex(d["g"]); DWORD mx = d["mx"]; PowerWriteACValueIndex(nullptr, &a, &gProc, &gMax, mx); ok = PowerSetActiveScheme(nullptr, &a) == ERROR_SUCCESS; if (d.contains("ov")) if (auto os = (OvS)(void*)GetProcAddress(LoadLibraryW(L"powrprof.dll"), "PowerSetActiveOverlayScheme")) os(unhex(d["ov"])); }
            else if (id == "usbsuspend") { GUID a = unhex(d["g"]); ok = PowerWriteACValueIndex(nullptr, &a, &gUsb, &gUs, d["ac"]) == ERROR_SUCCESS && PowerWriteDCValueIndex(nullptr, &a, &gUsb, &gUs, d["dc"]) == ERROR_SUCCESS; GUID c = active(); PowerSetActiveScheme(nullptr, &c); }
        } catch (...) { ok = false; }
        if (!ok) return "没能还原，请确认是用管理员身份打开的"; e["undone"] = true; save(j); return ""; }
    return "找不到这条记录";
}
void keepFix(int64_t key) { std::lock_guard g(gm); auto j = load(); for (auto& e : j) if (e.value("key", (int64_t)0) == key && e.value("pending", false)) { auto& d = e["old"]; DEVMODEW m{}; m.dmSize = sizeof m; auto dev = u16(d["dev"]); EnumDisplaySettingsExW(dev.c_str(), ENUM_CURRENT_SETTINGS, &m, 0); m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY; ChangeDisplaySettingsExW(dev.c_str(), &m, nullptr, CDS_UPDATEREGISTRY | CDS_NORESET, nullptr); e["pending"] = false; save(j); } }
std::vector<Applied> fixLog() { std::lock_guard g(gm); std::vector<Applied> o; for (auto& e : load()) { Applied a; a.key = e.value("key", (int64_t)0); a.id = e.value("id", ""); a.title = e.value("title", ""); a.when = e.value("when", ""); a.change = e.value("change", ""); a.undone = e.value("undone", false) || e.value("pending", false); o.push_back(a); } std::reverse(o.begin(), o.end()); return o; }
}
