#pragma once
#include "model.h"

namespace kzn {

struct Stutter {
    double t = 0; float ft = 0, base = 0;
    std::string cause;       // 原因编号
    int conf = 0;            // 3 高 2 中 1 低 0 说不准
    std::string why;         // 一句证据
    bool counted = true;     // 读图、切出去这类不计
};

struct Cause {
    std::string id, title, side;
    int level = 1;           // 3 主要 2 明显 1 顺带
    int conf = 2;
    double score = 0;
    std::string what;
    std::vector<std::string> evidence, steps, fixes;
    int hits = 0;
    std::vector<double> at;
};

struct ChainPart { std::string name; float ms = 0; std::string note; bool measured = true; };

struct Report {
    bool ok = false;               // 数据够不够下结论
    int grade = 0;                 // 0 很顺 1 小毛病 2 明显有问题 3 问题严重
    std::string headline, sub;
    double minutes = 0;
    float fps = 0, low1 = 0, medFt = 0, maxFt = 0;
    int frames = 0, stutters = 0, bigStutters = 0, skipped = 0;
    float perMin = 0;
    float cpuBoundPct = 0, gpuBoundPct = 0;
    float dispLat = -1, clickLat = -1;
    int clickN = 0;
    std::string mode;
    bool frameGen = false;
    std::vector<Stutter> list;
    std::vector<Cause> causes;
    std::vector<ChainPart> chain;
    std::vector<std::string> good;      // 查过、没问题
    std::vector<std::string> unknown;   // 这次测不出来
    // “鼠标划不动”拆开看
    int mgMouse = 0, mgPc = 0, mgFrame = 0, mgFocus = 0;
};

Report analyze(const Recording& r);
const char* modeName(uint8_t m);

} // namespace kzn
