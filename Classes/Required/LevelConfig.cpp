// 内置关卡、开局规则和 OC2 存读档都使用同一套关卡数据。
#include "LevelConfig.h"
#include "OrderTypes.h"
#include "MapDefinition.h"
#include "Recipe.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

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

bool Fail(std::string& error, std::string message) {
    error = std::move(message);
    return false;
}

// 开局和编辑器共享菜谱约束。缺少食材或烤箱时，返回具体原因。
std::string CheckRecipe(const MapDefinition& map, RecipeId id, bool hasOven) {
    const auto* recipe = GetRecipe(id);
    if (!recipe) {
        return "unknown recipe.";
    }

    for (const auto& part : recipe->ingredients) {
        const bool supplied = std::any_of(map.stations.begin(), map.stations.end(),
            [&part](const StationPlacement& station) {
                return station.ProvidesIngredient() && station.providesIngredient == part.ingredient;
            });
        if (!supplied) {
            return "the selected map lacks a required ingredient.";
        }
        if (!hasOven && part.ingredient == IngredientKind::Bun && part.heatState == HeatState::Cooked) {
            return "the selected map needs an oven.";
        }
    }
    return {};
}

enum class LevelUse { Play, Edit };

std::string CheckSchedule(const LevelConfig& level, const MapDefinition& map, LevelUse use) {
    const bool editing = use == LevelUse::Edit;
    const auto maxOrders = editing ? kEditorMaxOrders
        : static_cast<std::size_t>(std::numeric_limits<OrderId>::max());
    if (level.schedule.empty() || level.schedule.size() > maxOrders) {
        return editing ? "Use between 1 and 64 orders." : "Invalid order count.";
    }
    const bool hasOven = std::any_of(map.stations.begin(), map.stations.end(),
        [](const StationPlacement& station) { return station.kind == StationKind::kOven; });

    double previousSpawn = 0.0;
    long long baseScore = 0;
    long long bonusBudget = 0;
    for (std::size_t i = 0; i < level.schedule.size(); ++i) {
        const auto& order = level.schedule[i];
        const auto orderError = [i](const std::string& message) {
            return "Order " + std::to_string(i + 1) + ": " + message;
        };
        if (!order.validTime(previousSpawn, level.durationSeconds) ||
            (editing && order.lifetimeSeconds > kEditorMaxSeconds)) {
            return orderError("check spawn order, round duration and lifetime.");
        }
        if (order.requiresPackaging) {
            return orderError("packaging is not available yet.");
        }
        const auto recipeError = CheckRecipe(map, order.recipeId, hasOven);
        if (!recipeError.empty()) {
            return orderError(recipeError);
        }
        if (order.points < 0) {
            return orderError("points cannot be negative.");
        }
        // 达标只看基础分。溢出检查还要预留奖励，编辑器允许玩家继续增删和重排订单。
        baseScore += order.points;
        bonusBudget += editing ? kMaxComboBonus : DeliveryComboBonus(i);
        if (baseScore + bonusBudget > std::numeric_limits<int>::max()) {
            return "Total score with combo bonus is too large.";
        }
        previousSpawn = order.spawnAtSeconds;
    }
    if (baseScore < level.targetScore) {
        return "The goal exceeds the base order total.";
    }
    return {};
}

std::string CheckLevel(const LevelConfig& level, LevelUse use) {
    if (level.levelId < kMinLevelId || level.levelId > kMaxLevelId ||
        level.displayName.find_first_not_of(" \t\r\n") == std::string::npos) {
        return "Check the level ID and name.";
    }
    if (!std::isfinite(level.durationSeconds) || level.durationSeconds <= 0.0 || level.targetScore < 0) {
        return "Use a positive round duration and a non-negative score goal.";
    }
    const auto* map = GetMapDefinition(level.mapId);
    if (!map || !map->AllCratesConfigured()) {
        return "Unknown kitchen map or incomplete ingredient supply.";
    }
    if (level.playerCount < 1 || level.playerCount > kMaxPlayerCount ||
        static_cast<std::size_t>(level.playerCount) > map->spawnPoints.size()) {
        return "Check the player count and spawn points.";
    }
    for (int i = 0; i < level.playerCount; ++i) {
        const auto& start = map->spawnPoints[static_cast<std::size_t>(i)];
        if (!map->IsWalkable(start.col, start.row)) {
            return "A player spawn point is blocked.";
        }
    }
    return CheckSchedule(level, *map, use);
}

// OC2 的首行和订单行都必须独立成行。多写一列、少写一列都不能串到下一行。
template <typename... Fields>
bool ReadRow(std::istream& input, Fields&... fields) {
    std::string line;
    if (!std::getline(input, line)) {
        return false;
    }
    std::istringstream row(line);
    row.imbue(std::locale::classic());
    // 按调用处给出的顺序把字段读到对应变量，最后只允许剩下空白。
    return (row >> ... >> fields) && (row >> std::ws).eof();
}

}  // namespace

bool IsValidLevel(const LevelConfig& level) {
    return CheckLevel(level, LevelUse::Play).empty();
}

bool ValidateEditableLevel(const LevelConfig& level, std::string& error) {
    if (level.displayName.empty() || level.displayName.size() > kEditorMaxNameBytes ||
        std::any_of(level.displayName.begin(), level.displayName.end(), [](unsigned char ch) {
            return ch < 32 || ch == 127;
        })) {
        return Fail(error, "Name must have 1 to 64 UTF-8 bytes and no control characters.");
    }
    if (level.playerCount != 1 && level.playerCount != 2) {
        return Fail(error, "Use one or two players.");
    }
    if (level.durationSeconds < kEditorMinSeconds || level.durationSeconds > kEditorMaxSeconds) {
        return Fail(error, "Round duration must be 5 to 3600 seconds.");
    }
    error = CheckLevel(level, LevelUse::Edit);
    return error.empty();
}

bool ReadLevel(std::istream& input, LevelConfig& level, std::string& error) {
    // 多读一个字节用于区分刚好达到上限与超长文件。只在校验成功时替换原草稿。
    std::string content(kEditorMaxFileBytes + 1, '\0');
    input.read(content.data(), static_cast<std::streamsize>(content.size()));
    if (input.bad() || (input.fail() && !input.eof())) {
        return Fail(error, "Could not read level file.");
    }
    content.resize(static_cast<std::size_t>(input.gcount()));
    if (content.size() > kEditorMaxFileBytes) {
        return Fail(error, "Level file is too large.");
    }

    std::istringstream fields(content);
    fields.imbue(std::locale::classic());
    LevelConfig draft;
    std::string version;
    int count = 0;
    if (!ReadRow(fields, version, draft.levelId, draft.mapId, draft.playerCount,
                 draft.durationSeconds, draft.targetScore, count) ||
        version != "OC2" || count < 1 || static_cast<std::size_t>(count) > kEditorMaxOrders) {
        return Fail(error, "Invalid OC2 header.");
    }
    if (!std::getline(fields, draft.displayName)) {
        return Fail(error, "Missing level name.");
    }
    if (!draft.displayName.empty() && draft.displayName.back() == '\r') {
        draft.displayName.pop_back();
    }
    draft.schedule.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < draft.schedule.size(); ++i) {
        auto& order = draft.schedule[i];
        if (!ReadRow(fields, order.recipeId, order.spawnAtSeconds, order.lifetimeSeconds, order.points)) {
            return Fail(error, "Invalid order row " + std::to_string(i + 1) + ".");
        }
    }
    if (!(fields >> std::ws).eof()) {
        return Fail(error, "Unexpected data after the last order.");
    }
    if (!ValidateEditableLevel(draft, error)) {
        return false;
    }
    level = std::move(draft);
    return true;
}

bool WriteLevel(std::ostream& output, const LevelConfig& level, std::string& error) {
    if (!ValidateEditableLevel(level, error)) {
        return false;
    }
    std::ostringstream fields;
    fields.imbue(std::locale::classic());
    fields << std::setprecision(std::numeric_limits<double>::max_digits10)
           << "OC2 " << level.levelId << ' ' << level.mapId << ' ' << level.playerCount << ' '
           << level.durationSeconds << ' ' << level.targetScore << ' ' << level.schedule.size() << '\n'
           << level.displayName << '\n';
    for (const auto& order : level.schedule) {
        fields << order.recipeId << ' ' << order.spawnAtSeconds << ' ' << order.lifetimeSeconds
               << ' ' << order.points << '\n';
    }
    output << fields.str();
    if (!output) {
        return Fail(error, "Could not write level file.");
    }
    return true;
}

}  // namespace overcooked
