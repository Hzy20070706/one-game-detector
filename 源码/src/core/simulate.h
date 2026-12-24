#pragma once
#include "model.h"
namespace kzn {
// 造一局带着已知毛病的模拟数据：给自动测试对答案，也给“看个示例”用。界面上会标明是模拟。
Recording simulate(const std::string& scene, double minutes = 5, unsigned seed = 1);
std::vector<std::string> simScenes();
}
