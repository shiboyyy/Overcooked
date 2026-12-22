#pragma once

#include "LevelConfig.h"

#include <iosfwd>
#include <string>

namespace overcooked {

constexpr std::size_t kEditorMaxOrders = 64;
constexpr std::size_t kEditorMaxFileBytes = 16384;

bool ValidateEditableLevel(const LevelConfig& level, std::string& error);
// 读取或校验失败时，保留调用者原有的关卡。传入的流可来自文件或测试。
bool ReadLevel(std::istream& input, LevelConfig& level, std::string& error);
bool WriteLevel(std::ostream& output, const LevelConfig& level, std::string& error);

}  // namespace overcooked
