// 验证 OC2 格式、坏档保护、关卡分数边界和外带订单的匹配规则。
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "GameSession.h"
#include "GameSnapshot.h"
#include "LevelConfig.h"
#include "OrderSystem.h"
#include "Recipe.h"

#include <cassert>
#include <iostream>
#include <limits>
#include <sstream>

using namespace overcooked;

static void testRoundTrip() {
    auto original = DefaultLevels().at(2);
    original.displayName = "A shared kitchen";
    original.durationSeconds = 230.125;
    original.targetScore = 44;
    original.playerCount = 2;
    original.schedule.at(2).spawnAtSeconds = 48.25;
    original.schedule.at(2).lifetimeSeconds = 95.5;
    original.schedule.at(2).points = 29;
    original.schedule.push_back({kBasicBurger, 201, 21, 12});

    std::string error;
    std::ostringstream file;
    assert(WriteLevel(file, original, error));
    assert(file.str().find("OC2 ") == 0);
    std::istringstream input(file.str());
    LevelConfig loaded;
    assert(ReadLevel(input, loaded, error));
    assert(loaded.displayName == original.displayName && loaded.durationSeconds == 230.125);
    assert(loaded.playerCount == 2 && loaded.targetScore == 44 && loaded.mapId == 3);
    assert(loaded.schedule.size() == original.schedule.size());
    assert(loaded.schedule[2].spawnAtSeconds == 48.25);
    assert(loaded.schedule[2].lifetimeSeconds == 95.5 && loaded.schedule[2].points == 29);

    auto game = CreateGameSession();
    assert(game->startLevel(loaded));
    assert(game->snapshot().players.size() == 2);
    assert(game->snapshot().orders.size() == 2 && game->snapshot().targetScore == 44);
    game->advance(48.25);
    const auto state = game->snapshot();
    assert(state.orders.size() == 3 && state.orders.back().points == 29);
    assert(state.orders.back().remainingSeconds == 95.5);
    assert(game->restartLevel() && game->snapshot().remainingSeconds == 230.125);
}

static void testInvalidFiles() {
    auto unchanged = DefaultLevels().at(3);
    const auto originalName = unchanged.displayName;
    std::string error;
    const std::string prefix = "OC2 1 1 1 150 10 1\nExample\n";
    for (const auto& text : {std::string("OC1 1 1 150 10 1\nOld\n1 0 20 15\n"),
                             prefix + "1 0 30\n",
                             prefix + "1 0 30 15 8\n",
                             std::string("OC2 1 1 1 150 10 1 9\nExample\n1 0 30 15\n"),
                             prefix + "1 0 30 15\nextra",
                             prefix + "1 151 30 15\n",
                             prefix + "6 0 30 15\n",
                             prefix + "1 0 30 2147483647\n",
                             std::string(kEditorMaxFileBytes + 1, 'x')}) {
        std::istringstream input(text);
        assert(!ReadLevel(input, unchanged, error));
        assert(!error.empty() && unchanged.displayName == originalName && unchanged.mapId == 4);
    }

    std::istringstream windows("OC2 1 1 1 150 10 1\r\nExample\r\n1 0 30 15\r\n");
    assert(ReadLevel(windows, unchanged, error));
    assert(unchanged.displayName == "Example");

    // 正好 16 KiB 仍可读，多一个字节必须拒绝，原有草稿继续可用。
    std::string padded = prefix + "1 0 30 15\n";
    padded.resize(kEditorMaxFileBytes, ' ');
    std::istringstream exactLimit(padded);
    assert(ReadLevel(exactLimit, unchanged, error));
    std::istringstream tooLarge(padded + " ");
    assert(!ReadLevel(tooLarge, unchanged, error));
    assert(unchanged.displayName == "Example" && unchanged.schedule.size() == 1);

    unchanged.playerCount = 3;
    std::ostringstream untouched;
    untouched << "previous";
    assert(!WriteLevel(untouched, unchanged, error) && untouched.str() == "previous");
}

static void testPackagingRules() {
    auto draft = DefaultLevels().front();
    draft.schedule = {{kBasicBurger, 0, 90, 15}, {kBasicBurger, 0, 90, 25}};
    draft.schedule.front().requiresPackaging = true;
    assert(!IsValidLevel(draft));  // B 的打包状态接进来之前，正式关卡不能生成这种单。
    auto orders = CreateOrderSystem();
    orders->reset(draft);
    int times = 0;
    const auto consume = [&times] { ++times; return true; };
    DishInfo valid;
    valid.recipeId = kBasicBurger;
    valid.completed = true;
    assert(orders->orders()[0].requiresPackaging && !orders->orders()[1].requiresPackaging);
    assert(orders->tryDeliver(valid, consume).scoreDelta == 25);
    assert(!orders->tryDeliver(valid, consume).completedOrder && times == 1);
    assert(orders->tryDeliver(valid, consume, true).scoreDelta == 15 && times == 2);
    assert(!orders->tryDeliver(valid, consume, true).completedOrder && times == 2);
}

static void testLevelLimits() {
    auto noOven = DefaultLevels().front();
    noOven.schedule = {{kToastedBurger, 0, 90, 50}};
    std::string error;
    assert(!IsValidLevel(noOven));
    assert(!ValidateEditableLevel(noOven, error) && error.find("oven") != std::string::npos);

    auto highScore = DefaultLevels().front();
    highScore.schedule = {{kBasicBurger, 0, 90, std::numeric_limits<int>::max() - 4},
                          {kBasicBurger, 0, 90, 0}};
    assert(!IsValidLevel(highScore));  // 两连会多加 5 分。
    --highScore.schedule.front().points;
    assert(IsValidLevel(highScore));
}

int main() {
    testRoundTrip();
    testInvalidFiles();
    testPackagingRules();
    testLevelLimits();
    std::cout << "Level editor and packaging-order tests passed.\n";
}
