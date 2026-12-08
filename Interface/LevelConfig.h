// 定义订单生成安排 OrderSpawn 和关卡配置 LevelConfig。

#pragma once

#include "Ids.h"  // A 提供 RecipeId、LevelId、MapId。
#include <string>
#include <vector>

namespace overcooked {

struct OrderSpawn {
    RecipeId recipeId{};  // 对应 B 菜谱目录中的一道菜，同一道菜可以多次出单。
    double spawnAtSeconds = 0.0;  // 从开局算起的秒数。
    double lifetimeSeconds = 0.0;  // 有效期须为正。
    int points = 0;
};

struct LevelConfig {
    LevelId levelId{};
    MapId mapId{};  // 开局时 A 按此编号加载厨房布局。
    std::string displayName;  // UTF-8 选关名称。
    double durationSeconds = 0.0;  // 有限正数。
    int targetScore = 0;
    // 生成时刻位于 [0, durationSeconds) 内，按时间排序，同刻保留表中次序。
    std::vector<OrderSpawn> schedule;
};

}  // namespace overcooked
