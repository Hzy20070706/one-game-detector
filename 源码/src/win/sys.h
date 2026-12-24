#pragma once
#include "../core/model.h"
#include <windows.h>
#include <functional>
#include <memory>

namespace kzn {

std::string u8(const std::wstring& w); std::wstring u16(const std::string& s);
std::wstring dataDir();                        // %LOCALAPPDATA%\KaZaiNa
bool isAdmin();
bool otherAccount();                           // 用别的管理员账号提权打开的：改设置会改到那个账号头上
int regDword(HKEY root, const wchar_t* path, const wchar_t* name, int def = -1);
std::wstring regStr(HKEY root, const wchar_t* path, const wchar_t* name);
std::string procName(uint32_t pid);            // 只取文件名
std::wstring procPath(uint32_t pid);

// 会查什么、为什么查。同意页和代码用同一张表，多一项少一项都看得见。
struct Collect { const char* group; const char* what; const char* why; };
extern const std::vector<Collect> kCollect;
extern const std::vector<const char*> kNever;

void readInventory(Inventory& v, uint32_t gamePid, HWND gameWnd);
std::vector<Startup> readStartup();

struct ProcRow { uint32_t pid = 0; std::string name; uint64_t cpu = 0, io = 0, ws = 0; };
std::vector<ProcRow> listProcs();

class Sensors {
public:
    Sensors(); ~Sensors();
    Sample tick(double t, uint32_t gamePid, Recording& r, bool pingRouter);
    std::unordered_map<uint32_t, float> gpuByPid();   // 每个程序占了多少显卡（3D）
    std::string gpuOfGame(uint32_t pid);              // 游戏在哪块显卡上画
private:
    struct P; std::unique_ptr<P> p;
};

} // namespace kzn
