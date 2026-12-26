// 声明关卡配置、出单安排、开局校验及 OC2 存读档。

#pragma once

#include "Ids.h"  // A 提供 RecipeId、LevelId、MapId。
#include <cstddef>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

namespace overcooked {

struct OrderSpawn {
    RecipeId recipeId{};  // 对应 B 菜谱目录中的一道菜，同一道菜可以多次出单。
    double spawnAtSeconds = 0.0;  // 从开局算起的秒数。
    double lifetimeSeconds = 0.0;  // 有效期须为正。
    int points = 0;  // 成功交付这一张订单的分值，可以是 0。
    bool requiresPackaging = false;  // 订单系统已支持。正式开局须等 B 提供打包状态。

    OrderSpawn() = default;
    OrderSpawn(RecipeId recipe, double at, double lifetime, int reward)
        : recipeId(recipe), spawnAtSeconds(at), lifetimeSeconds(lifetime), points(reward) {}

    // 同时出单允许相等，生成时刻必须早于关卡结束。
    bool validTime(double previous, double duration) const;
    double deadline() const { return spawnAtSeconds + lifetimeSeconds; }
};

struct LevelConfig {
    LevelId levelId{};
    MapId mapId{};  // 开局时 A 按此编号加载厨房布局。
    std::string displayName;  // UTF-8 选关名称。
    double durationSeconds = 0.0;  // 有限正数。
    int targetScore = 0;  // 结算时分数达到这条线就通过。
    // 生成时刻位于 [0, durationSeconds) 内，按时间排序，同刻保留表中次序。
    std::vector<OrderSpawn> schedule;
    int playerCount = 1;  // 本关玩家数：1 单人，2 同屏双人或联机

    LevelConfig() = default;
    LevelConfig(LevelId id, MapId map, std::string name, double duration, int target,
                std::vector<OrderSpawn> orders, int players = 1)
        : levelId(id), mapId(map), displayName(std::move(name)), durationSeconds(duration),
          targetScore(target), schedule(std::move(orders)), playerCount(players) {}
};

const std::vector<LevelConfig>& DefaultLevels();
bool IsValidLevel(const LevelConfig& level);

// 编辑器控件和存读档校验共同使用的限制。
constexpr double kEditorMinSeconds = 5.0;
constexpr double kEditorMaxSeconds = 3600.0;
constexpr std::size_t kEditorMaxNameBytes = 64;
constexpr std::size_t kEditorMaxOrders = 64;
constexpr std::size_t kEditorMaxFileBytes = 16384;

bool ValidateEditableLevel(const LevelConfig& level, std::string& error);
// 读取或校验失败时，保留调用者原有的关卡。传入的流可来自文件或测试。
bool ReadLevel(std::istream& input, LevelConfig& level, std::string& error);
bool WriteLevel(std::ostream& output, const LevelConfig& level, std::string& error);

}  // namespace overcooked
