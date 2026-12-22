// 两关共用一份菜谱。改订单时间和分数时，直接看 DefaultLevels 里的表。
#include "LevelConfig.h"
#include "MapDefinition.h"
#include "Recipe.h"

#include <cmath>
#include <limits>

namespace overcooked {
bool OrderSpawn::validTime(double previous, double duration) const {
    // 第一单的 previous 为 0。同一秒可以出多单，关卡结束那一刻不能再出单。
    const bool inOrder = previous >= 0.0 && previous <= spawnAtSeconds;
    const bool beforeFinish = std::isfinite(duration) && spawnAtSeconds < duration;

    // 例如第 35 秒出单，能等 95 秒，第 130 秒起就不能再交。
    const double end = deadline();
    const bool hasTimeToServe = std::isfinite(end) && end > spawnAtSeconds;
    return inOrder && beforeFinish && hasTimeToServe;
}

const std::vector<LevelConfig>& DefaultLevels() {
    // 每关依次填写关卡号、地图号、名称、时长、目标分、订单表。
    // 单行订单依次填写菜谱号、开局后第几秒出单、能等几秒、交对得几分。
    // 同菜的有效订单按表中顺序匹配。不同菜可以先交任意一种。
    static const std::vector<LevelConfig> levels = {
        {1, 1, "Training Kitchen", 150.0, 40, {
            {kBasicBurger,     0,  80, 15},
            {kLettuceBurger,   0, 100, 25},
            {kTomatoBurger,   35,  95, 30},
            {kBasicBurger,    55,  75, 15},
            {kTomatoBurger,   85,  60, 30}
        }},
        // 第二关路线更长，豪华汉堡还要切两种蔬菜。错开后半场的出单时间。
        {2, 2, "Dinner Rush", 240.0, 70, {
            {kTomatoBurger,    0,  85, 30},
            {kBasicBurger,     0,  85, 15},
            {kLettuceBurger,  30,  95, 25},
            {kDeluxeBurger,   90, 100, 40},
            {kLettuceBurger, 130,  90, 25},
            {kTomatoBurger,  165,  75, 30}
        }},
        // 第三关：烤箱厨房。芝士汉堡直接用芝士，烤面包汉堡要先把面包胚送进烤箱。
        {3, 3, "Oven Special", 210.0, 80, {
            {kCheeseBurger,    0,  90, 20},
            {kToastedBurger,   0, 100, 25},
            {kCheeseBurger,   45,  80, 20},
            {kToastedDeluxe,  80, 100, 40},
            {kToastedBurger, 120,  80, 25},
            {kCheeseBurger,  150,  55, 20}
        }},
        // 第四关：大厨房。两条加工线，单子又密又贵。
        {4, 4, "Grand Feast", 300.0, 120, {
            {kCheeseBurger,    0,  90, 20},
            {kBasicBurger,     0,  90, 15},
            {kToastedDeluxe,  40, 110, 40},
            {kToastedBurger,  85,  90, 25},
            {kDeluxeBurger,  125, 100, 35},
            {kCheeseBurger,  165,  90, 20},
            {kToastedDeluxe, 205,  80, 40}
        }}
    };
    return levels;
}

namespace {

// 保持菜谱以 B 的目录为准，关卡只校验 A 的地图能否提供所需食材。
bool HasIngredients(const MapDefinition& map, const RecipeDef& recipe) {
    for (const auto& needed : recipe.ingredients) {
        bool found = false;
        for (const auto& slot : map.stations) {
            if (slot.ProvidesIngredient() && slot.providesIngredient == needed.ingredient) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

// 只检查订单表。前一行决定下一行最早能何时出单，所有行的分数决定能否达标。
bool IsValidSchedule(const LevelConfig& level, const MapDefinition& map) {
    const auto maxOrders = static_cast<std::size_t>(std::numeric_limits<OrderId>::max());
    if (level.schedule.empty() || level.schedule.size() > maxOrders) {
        return false;
    }

    double previousSpawnTime = 0.0;
    int availablePoints = 0;
    for (const auto& spawn : level.schedule) {
        // 外带规则已在订单层实现。打包工位和判菜状态接入前，禁开外带关。
        if (spawn.requiresPackaging) return false;
        const auto* recipe = GetRecipe(spawn.recipeId);
        if (!recipe || !HasIngredients(map, *recipe)) {
            return false;
        }
        if (!spawn.validTime(previousSpawnTime, level.durationSeconds)) {
            return false;
        }
        // 在加法前判断，防止总分超出 int 能保存的范围。
        if (spawn.points < 0 || spawn.points > std::numeric_limits<int>::max() - availablePoints) {
            return false;
        }
        previousSpawnTime = spawn.spawnAtSeconds;
        availablePoints += spawn.points;
    }
    return availablePoints >= level.targetScore;
}

}  // namespace

bool IsValidLevel(const LevelConfig& level) {
    if (level.levelId < kMinLevelId || level.levelId > kMaxLevelId ||
        level.displayName.find_first_not_of(" \t\r\n") == std::string::npos) {
        return false;
    }
    if (!std::isfinite(level.durationSeconds) || level.durationSeconds <= 0.0 || level.targetScore < 0) {
        return false;
    }

    if (level.playerCount < 1 || level.playerCount > kMaxPlayerCount) {
        return false;
    }

    const auto* map = GetMapDefinition(level.mapId);
    if (!map || map->spawnPoints.empty() || !map->AllCratesConfigured()) {
        return false;
    }
    // 双人关要有两个出生点，否则两个人会叠在同一格。
    if (static_cast<int>(map->spawnPoints.size()) < level.playerCount) {
        return false;
    }
    // 每个出生点都要能站人，避免角色一开局就卡在墙里或工位上。
    for (int i = 0; i < level.playerCount; ++i) {
        const auto& start = map->spawnPoints[static_cast<std::size_t>(i)];
        if (!map->IsWalkable(start.col, start.row)) {
            return false;
        }
    }
    return IsValidSchedule(level, *map);
}

}  // namespace overcooked
