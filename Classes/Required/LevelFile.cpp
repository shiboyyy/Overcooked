#include "LevelFile.h"

#include "MapDefinition.h"
#include "Recipe.h"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace overcooked {
namespace {

bool Fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

}  // namespace

bool ValidateEditableLevel(const LevelConfig& level, std::string& error) {
    if (level.displayName.empty() || level.displayName.size() > 64 ||
        std::any_of(level.displayName.begin(), level.displayName.end(), [](unsigned char ch) {
            return ch < 32 || ch == 127;
        })) {
        return Fail(error, "Name must have 1 to 64 UTF-8 bytes and no control characters.");
    }
    if (level.playerCount != 1 && level.playerCount != 2) return Fail(error, "Use one or two players.");
    const auto* map = GetMapDefinition(level.mapId);
    if (!map) return Fail(error, "Unknown kitchen map.");
    if (!(level.durationSeconds >= 5 && level.durationSeconds <= 3600) || level.targetScore < 0) {
        return Fail(error, "Round duration must be 5 to 3600 seconds and the goal cannot be negative.");
    }
    if (level.schedule.empty() || level.schedule.size() > kEditorMaxOrders) {
        return Fail(error, "Use between 1 and 64 orders.");
    }

    double previous = 0;
    long long total = 0;
    for (std::size_t i = 0; i < level.schedule.size(); ++i) {
        const auto& order = level.schedule[i];
        const std::string row = "Order " + std::to_string(i + 1) + ": ";
        if (!order.validTime(previous, level.durationSeconds) || order.lifetimeSeconds > 3600) {
            return Fail(error, row + "check spawn order, round duration and lifetime.");
        }
        if (order.requiresPackaging) return Fail(error, row + "packaging is not available yet.");
        const auto* recipe = GetRecipe(order.recipeId);
        if (!recipe) return Fail(error, row + "unknown recipe.");
        for (const auto& part : recipe->ingredients) {
            const bool supplied = std::any_of(map->stations.begin(), map->stations.end(),
                [&](const StationPlacement& station) {
                    return station.ProvidesIngredient() && station.providesIngredient == part.ingredient;
                });
            if (!supplied) return Fail(error, row + "the selected map lacks a required ingredient.");
            if (part.ingredient == IngredientKind::Bun && part.heatState == HeatState::Cooked &&
                std::none_of(map->stations.begin(), map->stations.end(), [](const StationPlacement& station) {
                    return station.kind == StationKind::kOven;
                })) {
                return Fail(error, row + "the selected map needs an oven.");
            }
        }
        if (order.points < 0) return Fail(error, row + "points cannot be negative.");
        total += order.points;
        // 正式版连击单次最多额外加 20 分。提前保证总分可表示。
        if (total + 20LL * static_cast<long long>(level.schedule.size()) > std::numeric_limits<int>::max()) {
            return Fail(error, "Total score with combo bonus is too large.");
        }
        previous = order.spawnAtSeconds;
    }
    if (total < level.targetScore) return Fail(error, "The goal exceeds the base order total.");
    if (!IsValidLevel(level)) return Fail(error, "Check the level ID, map and player count.");
    error.clear();
    return true;
}

bool ReadLevel(std::istream& input, LevelConfig& level, std::string& error) {
    std::string content;
    char ch;
    while (input.get(ch)) {
        if (content.size() == kEditorMaxFileBytes) return Fail(error, "Level file is too large.");
        content += ch;
    }
    if (!input.eof() || input.bad()) return Fail(error, "Could not read level file.");

    std::istringstream fields(content);
    fields.imbue(std::locale::classic());
    LevelConfig draft;
    std::string version;
    int count;
    std::string header;
    if (!std::getline(fields, header)) return Fail(error, "Missing level header.");
    std::istringstream metadata(header);
    metadata.imbue(std::locale::classic());
    if (!(metadata >> version >> draft.levelId >> draft.mapId >> draft.playerCount
          >> draft.durationSeconds >> draft.targetScore >> count) ||
        version != "OC2" || count < 1 || static_cast<std::size_t>(count) > kEditorMaxOrders ||
        !(metadata >> std::ws).eof()) {
        return Fail(error, "Invalid OC2 header.");
    }
    if (!std::getline(fields, draft.displayName)) return Fail(error, "Missing level name.");
    if (!draft.displayName.empty() && draft.displayName.back() == '\r') draft.displayName.pop_back();
    for (int i = 0; i < count; ++i) {
        std::string row;
        if (!std::getline(fields, row)) return Fail(error, "Missing order row.");
        std::istringstream orderFields(row);
        orderFields.imbue(std::locale::classic());
        OrderSpawn order;
        if (!(orderFields >> order.recipeId >> order.spawnAtSeconds >> order.lifetimeSeconds >> order.points) ||
            !(orderFields >> std::ws).eof()) {
            return Fail(error, "Invalid order row " + std::to_string(i + 1) + ".");
        }
        draft.schedule.push_back(order);
    }
    if (!(fields >> std::ws).eof()) return Fail(error, "Unexpected data after the last order.");
    if (!ValidateEditableLevel(draft, error)) return false;
    level = std::move(draft);
    return true;
}

bool WriteLevel(std::ostream& output, const LevelConfig& level, std::string& error) {
    if (!ValidateEditableLevel(level, error)) return false;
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
    return output.good() || Fail(error, "Could not write level file.");
}

}  // namespace overcooked
