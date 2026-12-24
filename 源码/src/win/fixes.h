#pragma once
#include "../core/model.h"
namespace kzn {
struct FixInfo { std::string id, title, change; bool undo = true; bool confirmScreen = false; std::string after; };
struct Applied { int64_t key = 0; std::string id, title, when, change; bool undone = false; std::string data; };
FixInfo fixInfo(const std::string& id, const Inventory& inv);
// 返回空串 = 成功，否则是说给人听的原因
std::string applyFix(const std::string& id, const Inventory& inv, int64_t* key = nullptr);
std::string undoFix(int64_t key);
void keepFix(int64_t key);          // 玩家确认画面正常后，才把刷新率写进系统
std::vector<Applied> fixLog();
}
