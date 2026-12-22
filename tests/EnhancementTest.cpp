// =============================================================================
// EnhancementTest.cpp —— 新增玩法的回归测试
// 覆盖：烤箱与烤面包、芝士食材与新菜谱、连续出餐奖励、同屏双人、动态工位。
// 不需要游戏窗口和引擎（用 tests/stub 里的 Vec2 替身）。
// =============================================================================
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <queue>
#include <vector>

#include "GameSession.h"
#include "GameSnapshot.h"
#include "ItemManager.h"
#include "LevelConfig.h"
#include "MapDefinition.h"
#include "PlayerManager.h"
#include "Recipe.h"
#include "StationManager.h"

using namespace overcooked;

static int g_failures = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_failures;
}

// ---------------------------------------------------------------------------
// 小工具：模拟按键（和 test_kitchen_flow 一样的走法）
// ---------------------------------------------------------------------------
static std::uint32_t g_seq = 0;
static const GridPos kDirs[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

static void Step(GameSession& game, PlayerId who, GridPos direction, double length) {
    PlayerCommand cmd;
    cmd.player = who;
    cmd.move = MoveDirFromAxis(direction.col, -direction.row);
    game.setMovement(cmd);
    game.advance(length / game.playerManager().GetState(who)->moveSpeed);
}

static void Walk(GameSession& game, PlayerId who, GridPos destination) {
    const auto& players = game.playerManager();
    const auto& map = *players.GetMap();
    const auto begin = players.GetState(who)->cell;
    std::queue<GridPos> queue;
    auto index = [&](GridPos cell) { return cell.row * map.cols + cell.col; };
    std::vector<GridPos> previous(map.tiles.size(), GridPos(-1, -1));
    previous[index(begin)] = begin;
    queue.push(begin);
    while (!queue.empty() && previous[index(destination)].col == -1) {
        auto cell = queue.front();
        queue.pop();
        for (auto offset : kDirs) {
            GridPos next(cell.col + offset.col, cell.row + offset.row);
            if (map.IsWalkable(next.col, next.row) && previous[index(next)].col == -1) {
                previous[index(next)] = cell;
                queue.push(next);
            }
        }
    }
    assert(previous[index(destination)].col != -1);
    std::vector<GridPos> path;
    for (auto pos = destination; pos != begin; pos = previous[index(pos)]) {
        path.push_back(pos);
    }
    for (auto i = path.rbegin(); i != path.rend(); ++i) {
        const auto current = players.GetState(who)->cell;
        for (int part = 0; part < 4; ++part) {
            Step(game, who, GridPos(i->col - current.col, i->row - current.row), kTileSize / 4);
        }
        assert(players.GetState(who)->cell == *i);
    }
}

// 走到某个工位旁边并朝向它
static void Aim(GameSession& game, PlayerId who, StationKind kind,
                IngredientKind ingredient = IngredientKind::None) {
    const auto& players = game.playerManager();
    const auto& map = *players.GetMap();
    for (const auto& station : map.stations) {
        if (station.kind != kind || (station.IsCrate() && station.providesIngredient != ingredient)) {
            continue;
        }
        for (auto offset : kDirs) {
            GridPos neighbor(station.cell.col + offset.col, station.cell.row + offset.row);
            if (!map.IsWalkable(neighbor.col, neighbor.row)) {
                continue;
            }
            Walk(game, who, neighbor);
            Step(game, who, GridPos(-offset.col, -offset.row), 0.5);
            assert(players.GetTarget(who).station == station.id);
            game.setMovement(PlayerCommand());
            return;
        }
    }
    assert(false);
}

static CommandOutcome Use(GameSession& game, PlayerId who) {
    game.advance(0.25);
    PlayerCommand cmd;
    cmd.player = who;
    cmd.interactPressed = true;
    cmd.sequence = ++g_seq;
    return game.submit(cmd);
}

// ===========================================================================
// 1. 新地图与动态工位
// ===========================================================================
static void TestMaps() {
    const MapDefinition* map3 = GetMapDefinition(3);
    const MapDefinition* map4 = GetMapDefinition(4);
    Check(map3 != nullptr && map4 != nullptr, "地图 3、4 存在");
    Check(map3->spawnPoints.size() == 2 && map4->spawnPoints.size() == 2, "新地图各有两个出生点");
    Check(map3->AllCratesConfigured() && map4->AllCratesConfigured(), "新地图的取料点都配了食材");

    bool hasOven = false;
    bool hasCheese = false;
    bool hasMoving = false;
    for (const auto& station : map3->stations) {
        if (station.kind == StationKind::kOven) hasOven = true;
        if (station.providesIngredient == IngredientKind::Cheese) hasCheese = true;
        if (station.moves) hasMoving = true;
    }
    Check(hasOven, "三号图有烤箱");
    Check(hasCheese, "三号图有芝士取料点");
    Check(hasMoving, "三号图有会移动的小餐车");

    // 动态工位：前半个周期在原格，后半个周期在巡逻格
    const StationPlacement* cart = nullptr;
    for (const auto& station : map3->stations) {
        if (station.moves) cart = &station;
    }
    Check(cart != nullptr && cart->patrolCell != cart->cell, "动态工位有两个不同的位置");
    if (cart) {
        Check(cart->CellAt(0.0) == cart->cell, "第 0 秒在起点");
        Check(cart->CellAt(cart->movePeriod * 0.5) == cart->patrolCell, "半个周期后在巡逻点");
        Check(cart->CellAt(cart->movePeriod) == cart->cell, "一个周期后回到起点");
        Check(map3->FindStationAt(cart->patrolCell, cart->movePeriod * 0.5) == cart,
              "按时刻查工位能查到移动后的位置");
        Check(map3->FindStationAt(cart->patrolCell, 0.0) == nullptr,
              "第 0 秒巡逻点没有工位");
        Check(!map3->IsWalkable(cart->patrolCell.col, cart->patrolCell.row, cart->movePeriod * 0.5),
              "动态工位移动到巡逻点时那一格不能走");
        Check(map3->IsWalkable(cart->patrolCell.col, cart->patrolCell.row, 0.0),
              "动态工位不在时巡逻点可以走");
    }
}

// 动态工位挡路：玩家在它移到巡逻格时走不进去
static void TestDynamicBlocksPlayer() {
    const MapDefinition* map3 = GetMapDefinition(3);
    const StationPlacement* cart = nullptr;
    for (const auto& station : map3->stations) {
        if (station.moves) cart = &station;
    }
    if (!cart) return;

    // 把玩家放到巡逻格左边一格，让它在餐车停在巡逻格时往右走
    PlayerManager pm;
    pm.ResetPlayers(map3, 1);
    PlayerState* state = const_cast<PlayerState*>(pm.GetState(1));
    const GridPos start(cart->patrolCell.col - 1, cart->patrolCell.row);
    state->cell = start;
    state->position.x = map3->CellCenterPixelX(start.col);
    state->position.y = map3->CellCenterPixelY(start.row);

    // 餐车正停在巡逻格：往右走不动
    pm.SetElapsedSeconds(cart->movePeriod * 0.5);
    for (int i = 0; i < 60; ++i) {
        PlayerCommand cmd;
        cmd.player = 1;
        cmd.move = MoveDir::kRight;
        pm.Update(1.0f / 60.0f, {cmd});
    }
    Check(pm.GetState(1)->cell == start, "餐车停着时玩家走不进它占的格子");

    // 餐车不在巡逻格：能走过去（走 20 帧刚好跨过一格）
    pm.SetElapsedSeconds(0.0);
    for (int i = 0; i < 20; ++i) {
        PlayerCommand cmd;
        cmd.player = 1;
        cmd.move = MoveDir::kRight;
        pm.Update(1.0f / 60.0f, {cmd});
    }
    Check(pm.GetState(1)->cell.col >= cart->patrolCell.col, "餐车离开后玩家能穿过那一格");
}

// ===========================================================================
// 2. 烤箱：烤香、烤焦、进度
// ===========================================================================
static void TestOven() {
    const MapDefinition* map3 = GetMapDefinition(3);
    StationManager stations;
    Check(stations.Initialize(*map3), "烤箱测试：StationManager 初始化成功");
    ItemManager items;

    StationId oven = kNoStation;
    for (const auto& station : map3->stations) {
        if (station.kind == StationKind::kOven) oven = station.id;
    }
    Check(oven != kNoStation, "找到烤箱");

    // 烤箱只收面包胚：放肉饼被拒绝
    ItemId patty = items.CreateIngredient(IngredientKind::Patty);
    ItemId heldPatty = patty;
    ActionResult r = stations.PlaceItem(oven, items, heldPatty);
    Check(!r.success && r.actionReason == ActionDenialReason::kWrongIngredient, "烤箱不收肉饼");

    // 放面包胚，自动开始烤
    ItemId bun = items.CreateIngredient(IngredientKind::Bun);
    ItemId heldBun = bun;
    r = stations.PlaceItem(oven, items, heldBun);
    Check(r.success && heldBun == kNoItem, "面包胚放进烤箱，手上清空");
    Check(stations.GetStation(oven)->processState == StationProcessState::Processing, "放进去自动开始烤");

    stations.Update(2.0f, items);
    Check(items.GetItem(bun)->heatState == HeatState::Unheated, "2 秒还没烤好");
    Check(stations.GetProgress(oven) > 0.0f && stations.GetProgress(oven) < 1.0f, "进度在 0~1 之间");

    stations.Update(2.5f, items);  // 共 4.5 秒 > kOvenTime(4)
    Check(items.GetItem(bun)->heatState == HeatState::Cooked, "4 秒后烤香");
    Check(stations.GetStation(oven)->processState == StationProcessState::Finished, "状态变成已完成");

    stations.Update(6.0f, items);  // 共 10.5 秒 > kOvenBurnTime(9)
    Check(items.GetItem(bun)->heatState == HeatState::Burnt, "烤过头会烧焦");
    Check(stations.GetStation(oven)->processState == StationProcessState::Burnt, "状态变成烧焦");

    // 烤焦的面包胚能取出来，也能扔掉
    ItemId taken = kNoItem;
    r = stations.TakeItem(oven, items, taken);
    Check(r.success && taken == bun, "烤焦的面包胚可以取出");
}

// 新菜谱：芝士汉堡、烤面包汉堡、豪华烤堡能被正确判定
static void TestNewRecipes() {
    ItemManager items;
    // 芝士汉堡：生面包胚 + 熟肉饼 + 芝士
    ItemId plate = items.CreatePlate();
    items.AddIngredientToPlate(plate, items.CreateIngredient(IngredientKind::Bun));
    ItemId patty = items.CreateIngredient(IngredientKind::Patty);
    items.CookIngredient(patty);
    items.AddIngredientToPlate(plate, patty);
    items.AddIngredientToPlate(plate, items.CreateIngredient(IngredientKind::Cheese));
    DishInfo dish = EvaluateDish(items, plate);
    Check(dish.completed && dish.recipeId == kCheeseBurger, "芝士汉堡判定正确");

    // 烤面包汉堡：烤过的面包胚 + 熟肉饼
    ItemId plate2 = items.CreatePlate();
    ItemId toasted = items.CreateIngredient(IngredientKind::Bun);
    items.CookIngredient(toasted);
    items.AddIngredientToPlate(plate2, toasted);
    ItemId patty2 = items.CreateIngredient(IngredientKind::Patty);
    items.CookIngredient(patty2);
    items.AddIngredientToPlate(plate2, patty2);
    dish = EvaluateDish(items, plate2);
    Check(dish.completed && dish.recipeId == kToastedBurger, "烤面包汉堡判定正确");

    // 生面包胚 + 熟肉饼 仍然是基础汉堡，不会误判成烤面包汉堡
    ItemId plate3 = items.CreatePlate();
    items.AddIngredientToPlate(plate3, items.CreateIngredient(IngredientKind::Bun));
    ItemId patty3 = items.CreateIngredient(IngredientKind::Patty);
    items.CookIngredient(patty3);
    items.AddIngredientToPlate(plate3, patty3);
    dish = EvaluateDish(items, plate3);
    Check(dish.completed && dish.recipeId == kBasicBurger, "生面包胚仍是基础汉堡");
}

// ===========================================================================
// 3. 连续出餐奖励：30 秒内连续交付两单，第二单有额外奖励
// ===========================================================================
static void MakeAndServeBasicBurger(GameSession& game, PlayerId who, CommandOutcome& out) {
    // 装盘台空手按一下拿盘子，再按一下把盘子放到台上
    Aim(game, who, StationKind::kPlateStation);
    assert(Use(game, who).action.success);
    assert(Use(game, who).action.success);

    Aim(game, who, StationKind::kCrate, IngredientKind::Bun);
    assert(Use(game, who).action.success);  // 拿面包胚
    Aim(game, who, StationKind::kPlateStation);
    assert(Use(game, who).action.success);  // 面包胚装盘

    Aim(game, who, StationKind::kCrate, IngredientKind::Patty);
    assert(Use(game, who).action.success);
    Aim(game, who, StationKind::kStove);
    assert(Use(game, who).action.success);  // 放上炉灶
    game.advance(5.5);
    assert(Use(game, who).action.success);  // 取回煎好的肉饼
    Aim(game, who, StationKind::kPlateStation);
    assert(Use(game, who).action.success);  // 肉饼装盘
    assert(Use(game, who).action.success);  // 空手把装好的盘子端起来
    Aim(game, who, StationKind::kServingBin);
    out = Use(game, who);
}

static void TestCombo() {
    LevelConfig level;
    level.levelId = 9;
    level.mapId = 1;
    level.displayName = "Combo Test";
    level.durationSeconds = 120.0;
    level.targetScore = 10;
    level.playerCount = 1;
    level.schedule = {{kBasicBurger, 0.0, 100.0, 15}, {kBasicBurger, 0.0, 100.0, 15}};
    Check(IsValidLevel(level), "连击测试关卡配置合法");

    auto game = CreateGameSession();
    Check(game->startLevel(level), "连击测试开局");
    CommandOutcome first;
    MakeAndServeBasicBurger(*game, 1, first);
    Check(first.completedOrder && first.scoreDelta == 15, "第一单：原价 15 分");
    Check(first.comboCount == 1 && first.comboBonus == 0, "第一单不算连击，没有奖励");
    Check(game->snapshot().comboCount == 1, "快照里连击数为 1");

    CommandOutcome second;
    MakeAndServeBasicBurger(*game, 1, second);
    Check(second.completedOrder, "第二单也交付成功");
    const double elapsed = level.durationSeconds - game->snapshot().remainingSeconds;
    std::printf("     第二单完成时 t=%.1f 秒，comboCount=%d comboBonus=%d scoreDelta=%d\n",
                elapsed, second.comboCount, second.comboBonus, second.scoreDelta);
    Check(second.comboCount == 2, "30 秒内再交一单：连击变成 2");
    Check(second.comboBonus == 5, "第二连额外 +5 分");
    Check(second.scoreDelta == 20, "第二单共得 15 + 5 = 20 分");
    Check(game->snapshot().score == 35, "总分 15 + 20 = 35");
    Check(game->snapshot().comboCount == 2, "快照连击数为 2");
}

// ===========================================================================
// 4. 同屏双人：两名玩家都能动、都能交互
// ===========================================================================
static void TestLocalCoop() {
    LevelConfig level;
    level.levelId = 10;
    level.mapId = 1;
    level.displayName = "Co-op Test";
    level.durationSeconds = 120.0;
    level.targetScore = 10;
    level.playerCount = 2;
    level.schedule = {{kBasicBurger, 0.0, 100.0, 15}};
    Check(IsValidLevel(level), "双人关卡配置合法");

    auto game = CreateGameSession();
    Check(game->startLevel(level), "双人开局成功");
    auto state = game->snapshot();
    Check(state.players.size() == 2, "双人局有两名玩家");
    Check(state.players[0].cell != state.players[1].cell, "两个人出生在不同格子");

    // 1 号往左、2 号往右，互不干扰
    const auto p1Start = state.players[0].position;
    const auto p2Start = state.players[1].position;
    PlayerCommand c1;
    c1.player = 1;
    c1.move = MoveDir::kLeft;
    PlayerCommand c2;
    c2.player = 2;
    c2.move = MoveDir::kRight;
    game->setMovement(c1);
    game->setMovement(c2);
    game->advance(0.2);
    state = game->snapshot();
    Check(state.players[0].position.x < p1Start.x, "1 号玩家往左走");
    Check(state.players[1].position.x > p2Start.x, "2 号玩家往右走");

    // 2 号也能独立交互：走到取料点拿一个食材
    Aim(*game, 2, StationKind::kCrate, IngredientKind::Bun);
    const CommandOutcome took = Use(*game, 2);
    Check(took.action.success, "2 号玩家能自己从取料点拿食材");
    state = game->snapshot();
    Check(state.players[1].heldItem != kNoItem && state.players[0].heldItem == kNoItem,
          "拿到的食材在 2 号手里，1 号仍是空手");

    // 1 号的指令不会影响 2 号
    PlayerCommand stop;
    stop.player = 1;
    stop.move = MoveDir::kNone;
    game->setMovement(stop);
    game->advance(0.05);
    Check(game->snapshot().players[1].heldItem != kNoItem, "1 号的操作不影响 2 号手持");
}

// ===========================================================================
// 5. 关卡配置：四张地图的关卡都合法；双人关要有两个出生点
// ===========================================================================
static void TestLevels() {
    const auto& levels = DefaultLevels();
    Check(levels.size() >= 4, "默认关卡至少有 4 关");
    for (const auto& level : levels) {
        Check(IsValidLevel(level), ("关卡配置合法: " + level.displayName).c_str());
    }
    // 双人关：地图要有两个出生点。单人的一号图原来只有一个，现在有两个。
    LevelConfig duo = levels.front();
    duo.playerCount = 2;
    Check(IsValidLevel(duo), "第一关也能开双人局（两个出生点）");
    LevelConfig bad = levels.front();
    bad.playerCount = 3;
    Check(!IsValidLevel(bad), "三人配置被拒绝");
}

int main() {
    TestMaps();
    TestDynamicBlocksPlayer();
    TestOven();
    TestNewRecipes();
    TestCombo();
    TestLocalCoop();
    TestLevels();
    std::printf("\n===== 失败数: %d =====\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
