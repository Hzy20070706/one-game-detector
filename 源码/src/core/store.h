#pragma once
#include "analyze.h"
#include <functional>
namespace kzn {
std::vector<uint8_t> pack(const Recording& r);                    // 存本机：压缩后的二进制
bool unpack(const std::vector<uint8_t>& b, Recording& r);
using Redact = std::function<std::string(const std::string&)>;
Redact makeRedactor(const std::string& user, const std::string& host);
// 诊断包：zip，里面全是能直接打开看的文本，已去掉个人信息
std::vector<uint8_t> exportZip(const Recording& r, const Report& R, const Redact& red, const std::string& selfTest);
std::string reportHtml(const Recording& r, const Report& R, const Redact& red);
std::string inventoryText(const Inventory& v);
}
