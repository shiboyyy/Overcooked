// A、B、C 联调回归。两关各走一次，检查食材加工、出餐、重复输入、结算和重开。
// 独立测试程序，使用真实的对局接口，不依赖游戏窗口。
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "GameSession.h"
#include "GameSnapshot.h"
#include "LevelConfig.h"
#include "PlayerManager.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include "Recipe.h"
#include <queue>
using namespace overcooked;

static std::uint32_t sequence = 0;
static const GridPos directions[] = {{1,0},{-1,0},{0,1},{0,-1}};

static void step(GameSession& game, const GridPos direction, double length) {
    PlayerCommand cmd;
    cmd.player = 1;
    cmd.move = MoveDirFromAxis(direction.col, -direction.row);
    game.setMovement(cmd);
    game.advance(length / game.playerManager().GetState(1)->moveSpeed);
}

// 广度优先找一条绕过墙和工位的路线，再分小步移动，测试过程不直接改玩家坐标。
// 地图上有会移动的小餐车：算路线时按当时的时刻判断，走到一半被餐车挡住就重新找路。
static void walk(GameSession& game, GridPos destination) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        const auto& players = game.playerManager();
        const auto& map = *players.GetMap();
        const double now = players.GetElapsedSeconds();
        const auto begin = players.GetState(1)->cell;
        std::queue<GridPos> queue;
        auto index = [&](GridPos cell) { return cell.row * map.cols + cell.col; };
        std::vector<GridPos> previous(map.tiles.size(), GridPos(-1,-1));
        previous[index(begin)] = begin;
        queue.push(begin);
        while (!queue.empty() && previous[index(destination)].col == -1) {
            auto cell = queue.front();
            queue.pop();
            for (auto offset : directions) {
                GridPos next(cell.col + offset.col, cell.row + offset.row);
                if (map.IsWalkable(next.col, next.row, now) && previous[index(next)].col == -1) {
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
        bool blocked = false;
        for (auto i = path.rbegin(); i != path.rend() && !blocked; ++i) {
            const auto current = players.GetState(1)->cell;
            for (int part = 0; part < 4; ++part) {
                step(game, GridPos(i->col - current.col, i->row - current.row), kTileSize / 4);
            }
            if (players.GetState(1)->cell != *i) {
                blocked = true;  // 被移动中的餐车挡住了，重新找路
            }
        }
        if (!blocked) {
            return;
        }
    }
    assert(false);
}

// 走到工位相邻格，再朝它走半个像素，核对 A 的目标选择结果。
static void aim(GameSession& game, StationKind kind, IngredientKind ingredient = IngredientKind::None) {
    const auto& players = game.playerManager();
    const auto& map = *players.GetMap();
    for (const auto& station : map.stations) {
        if (station.kind != kind || (station.IsCrate() && station.providesIngredient != ingredient)) {
            continue;
        }
        for (auto offset : directions) {
            GridPos neighbor(station.cell.col + offset.col, station.cell.row + offset.row);
            if (!map.IsWalkable(neighbor.col, neighbor.row, players.GetElapsedSeconds())) {
                continue;
            }
            walk(game, neighbor);
            step(game, GridPos(-offset.col, -offset.row), 0.5);
            assert(players.GetTarget(1).station == station.id);
            game.setMovement(PlayerCommand());
            return;
        }
    }
    assert(false);
}

static CommandOutcome use(GameSession& game, bool repeat = false) {
    if (!repeat) game.advance(0.25);
    PlayerCommand cmd;
    cmd.player = 1;
    cmd.interactPressed = true;
    cmd.sequence = repeat ? sequence : ++sequence;
    return game.submit(cmd);
}


static void fillPlate(GameSession& game, const RecipeDef& recipe) {
    for (const auto& ingredient : recipe.ingredients) {
        aim(game, StationKind::kCrate, ingredient.ingredient);
        assert(use(game).action.success);
        if (ingredient.cutState == CutState::Chopped) {
            aim(game, StationKind::kCuttingBoard);
            assert(use(game).action.success);
            assert(use(game).action.actionReason == ActionDenialReason::kProcessing);
            game.advance(3);
            assert(use(game).action.success);
        } else if (ingredient.heatState == HeatState::Cooked) {
            // 肉饼上炉灶煎，面包胚进烤箱烤
            aim(game, ingredient.ingredient == IngredientKind::Bun
                ? StationKind::kOven : StationKind::kStove);
            assert(use(game).action.success);
            game.pause();
            game.advance(30);
            game.resume();
            assert(use(game).action.actionReason == ActionDenialReason::kProcessing);
            game.advance(5);
            assert(use(game).action.success);
        }
        aim(game, StationKind::kPlateStation);
        assert(use(game).action.success);
    }
    assert(use(game).action.success);
}

// 验证超长帧跨过煎熟与烧焦两个时间点。拒绝交付后，物品应仍在手里。
static void testBurnt(GameSession& game) {
    assert(game.startLevel(DefaultLevels().front()));
    aim(game, StationKind::kCrate, IngredientKind::Patty);
    assert(use(game).action.success);
    aim(game, StationKind::kStove);
    assert(use(game).action.success);
    game.advance(11);
    assert(use(game).action.success);
    aim(game, StationKind::kServingBin);
    assert(use(game).action.actionReason == ActionDenialReason::kBurnt);
    const auto s = game.snapshot();
    assert(s.score == 0 && s.items.size() == 1 && s.items.front().heatState == HeatState::Burnt);
    aim(game, StationKind::kTrash);
    assert(use(game).action.success && game.snapshot().items.empty());
}

static void testWrongOrder(GameSession& game) {
    auto level = DefaultLevels().front();
    level.schedule = {{kLettuceBurger, 0, 130, 25}};
    level.targetScore = 25;
    assert(game.startLevel(level));

    aim(game, StationKind::kPlateStation);
    assert(use(game).action.success);
    const ItemId plate = game.snapshot().players.front().heldItem;
    assert(use(game).action.success);
    fillPlate(game, *GetRecipe(kBasicBurger));
    aim(game, StationKind::kServingBin);
    assert(use(game).action.actionReason == ActionDenialReason::kWrongOrder);
    const auto state = game.snapshot();
    assert(state.players.front().heldItem == plate);
    assert(state.plates.size() == 1 && state.plates.front().contents.ingredients.size() == 2);
    assert(state.score == 0 && state.orders.front().status == OrderStatus::Active);
}

int main() {
    auto game = CreateGameSession();
    testBurnt(*game);
    testWrongOrder(*game);
    for (const auto& level : DefaultLevels()) {
        std::cout << level.displayName << std::endl;
        assert(game->startLevel(level));
        int points = 0;
        OrderId id = 0;
        ItemId previousPlate = kNoItem;
        for (const auto& row : level.schedule) {
            const double now = level.durationSeconds - game->snapshot().remainingSeconds;
            if (row.spawnAtSeconds > now) game->advance(row.spawnAtSeconds - now);
            assert(game->snapshot().players.front().IsHandEmpty());
            aim(*game, StationKind::kPlateStation);
            assert(use(*game).action.success);
            const auto plate = game->snapshot().players.front().heldItem;
            assert(plate != kNoItem && plate != previousPlate);
            previousPlate = plate;
            assert(use(*game).action.success);
            auto* recipe = GetRecipe(row.recipeId);
            assert(recipe);
            fillPlate(*game, *recipe);
            aim(*game, StationKind::kServingBin);
            const auto served = use(*game);
            ++id;
            // 连续出餐有奖励：scoreDelta = 本单分值 + 连击奖励
            points += row.points + served.comboBonus;
            std::cout << id << " " << recipe->name << " t="
                      << level.durationSeconds - game->snapshot().remainingSeconds
                      << " score=" << game->snapshot().score << std::endl;
            assert(served.completedOrder && served.completedOrderId == id);
            assert(served.scoreDelta == row.points + served.comboBonus);
            auto state = game->snapshot();
            assert(state.score == points);
            assert(state.players.front().IsHandEmpty());
            assert(state.items.empty() && state.plates.empty());
            const bool isLastOrder = id == static_cast<OrderId>(level.schedule.size());
            if (isLastOrder) {
                // 所有订单都做完后立即结算，不再空等剩余时间
                assert(state.phase == RoundPhase::Finished);
                RoundResult early;
                assert(game->tryGetResult(early) && early.reachedTarget &&
                       early.finalScore == points);
                assert(!use(*game).action.success);
            } else {
                assert(!use(*game,true).action.success);
                assert(use(*game).action.playerReason == PlayerDenialReason::kHandEmpty);
                assert(game->snapshot().score == points);
            }
        }
        game->advance(level.durationSeconds);
        RoundResult result;
        assert(game->tryGetResult(result) && result.reachedTarget && result.finalScore == points);
        assert(game->restartLevel());
        const auto fresh = game->snapshot();
        assert(fresh.score == 0 && fresh.items.empty() && fresh.plates.empty());
    }
}
