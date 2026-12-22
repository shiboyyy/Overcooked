// 对局入口。startLevel 建立一局，advance 推进时间，submit 处理一次交互。
// 做菜和拿放交给 Kitchen，订单匹配交给 OrderSystem，只有这里累加总分。
#include "GameSession.h"
#include "GameSnapshot.h"
#include "Kitchen.h"
#include "LevelConfig.h"
#include "OrderSystem.h"
#include "PlayerManager.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace overcooked {
namespace {

// 连续出餐奖励：距离上一次成功交付不超过 30 秒就算连击。
// 第 2 连 +5，第 3 连 +10，第 4 连 +15，第 5 连起封顶 +20。
constexpr double kComboWindowSeconds = 30.0;
constexpr int kComboBonusStep = 5;
constexpr int kMaxComboBonusSteps = 4;

// 一局的所有可变数据随 Round 一起销毁，重开不会继承旧分数或旧食材。
struct Round {
    explicit Round(const LevelConfig& config) : level(config) {
        orders->reset(level);
    }

    double remainingSeconds() const {
        return level.durationSeconds - elapsed;
    }

    // 序号 0 代表未编号。编号指令只认第一次，即使当时距离太远也不能重放。
    bool acceptSequence(std::uint32_t sequence) {
        if (sequence == 0) {
            return true;
        }
        if (sequence <= lastInteraction) {
            return false;
        }
        lastInteraction = sequence;
        return true;
    }

    const LevelConfig level;
    Kitchen kitchen;
    RoundId id = kNoRound;
    RoundPhase phase = RoundPhase::Running;
    double elapsed = 0.0;
    int score = 0;
    int comboCount = 0;                 // 连续交付计数：1 = 刚开头，2 = 两连……
    double lastDeliveryElapsed = -1e9;  // 上一次交付成功时的局内秒数
    std::uint32_t lastInteraction = 0;
    std::vector<PlayerCommand> movement;  // 每名玩家一格，按玩家编号顺序
    PlayerManager players;
    std::unique_ptr<OrderSystem> orders = CreateOrderSystem();
};

class LocalSession final : public GameSession {
public:
    bool startLevel(const LevelConfig& level) override {
        if (!IsValidLevel(level) || lastRound_ == std::numeric_limits<RoundId>::max()) {
            return false;
        }
        const auto* map = GetMapDefinition(level.mapId);
        if (!map) {
            return false;
        }
        // 先准备新局，初始化成功后再替换旧局。重开时 level 可能就来自旧局。
        auto next = std::unique_ptr<Round>(new Round(level));
        // 玩家数来自关卡配置：1 单人，2 同屏双人或联机
        const int playerCount = (level.playerCount > 0) ? level.playerCount : 1;
        if (!next->kitchen.initialize(*map) || !next->players.ResetPlayers(map, playerCount)) {
            return false;
        }
        next->movement.assign(static_cast<std::size_t>(playerCount), PlayerCommand());
        next->id = ++lastRound_;
        round_.swap(next);
        return true;
    }

    void setMovement(const PlayerCommand& command) override {
        if (!isRunning()) {
            return;
        }
        // 空指令用于停步。不存在的玩家号直接忽略，不能覆盖别人的移动。
        if (command.player != kNoPlayer && !round_->players.GetState(command.player)) {
            return;
        }
        // 按玩家编号放进各自的移动槽：1 号玩家 -> 第 0 格，2 号玩家 -> 第 1 格
        const std::size_t index = (command.player == kNoPlayer)
            ? 0 : static_cast<std::size_t>(command.player - 1);
        if (index >= round_->movement.size()) {
            return;
        }
        auto& movement = round_->movement[index];
        movement = command;
        movement.interactPressed = false;  // 空格仅由 submit 处理一次。
    }

    const PlayerManager& playerManager() const override {
        static const PlayerManager empty;
        return round_ ? round_->players : empty;
    }

    void advance(double delta) override {
        if (!isRunning() || !std::isfinite(delta) || delta <= 0.0) {
            return;
        }
        auto& round = *round_;
        const double remaining = round.remainingSeconds();
        const double step = std::min(delta, remaining);
        // 最后一帧直接对齐关卡终点，避免结算时还显示剩余时间。
        round.elapsed = step >= remaining ? round.level.durationSeconds : round.elapsed + step;

        // 会移动的工位（动态工位）按这一帧的时刻算位置，移动碰撞和交互目标都用它。
        round.players.SetElapsedSeconds(round.elapsed);

        // A 的移动按正常帧步长更新，卡顿补时间时避免角色穿过整张地图。
        constexpr double kMaxMovementStep = 0.1;
        const auto moveSeconds = static_cast<float>(std::min(step, kMaxMovementStep));
        round.players.Update(moveSeconds, round.movement);

        // 炉灶需要本帧经过的秒数，订单需要从开局起累计的秒数。
        round.kitchen.advance(step);
        round.orders->advanceTo(round.elapsed);
        // 时间到、或者订单栏已经清空（全部交付 / 全部超时，也没有新单等着出）：
        // 已经没有事情可做了，直接结算，不再让玩家对着空厨房空等倒计时。
        if (round.elapsed >= round.level.durationSeconds || round.orders->allOrdersFinished()) {
            round.phase = RoundPhase::Finished;
            round.movement.assign(round.movement.size(), PlayerCommand());
        }
    }

    CommandOutcome submit(const PlayerCommand& command) override {
        if (round_ && round_->phase == RoundPhase::Paused) {
            return CommandOutcome::denied(PlayerDenialReason::kPaused);
        }
        if (!isRunning()) {
            return CommandOutcome::denied(ActionDenialReason::kGameNotRunning);
        }
        if (!command.interactPressed) {
            return CommandOutcome::success();
        }

        auto& round = *round_;
        const auto* player = round.players.GetState(command.player);
        if (!player) {
            return CommandOutcome::denied(PlayerDenialReason::kNoPlayer);
        }
        if (!round.acceptSequence(command.sequence)) {
            return CommandOutcome();  // 重复指令不操作，也不覆盖上一条界面提示。
        }
        const auto reason = round.players.CanInteractWith(command.player, player->target.station);
        if (reason != PlayerDenialReason::kNone) {
            return CommandOutcome::denied(reason);
        }
        auto result = round.kitchen.interact(*player, round.players, *round.orders);
        // 唯一加分入口。餐盘消费失败、错单和普通拿放的 scoreDelta 都是 0。
        if (result.completedOrder) {
            // 连续出餐奖励：距离上一次成功交付不超过 kComboWindowSeconds 秒就算连击
            if (round.elapsed - round.lastDeliveryElapsed <= kComboWindowSeconds) {
                round.comboCount += 1;
            } else {
                round.comboCount = 1;
            }
            round.lastDeliveryElapsed = round.elapsed;
            const int extra = std::min(round.comboCount - 1, kMaxComboBonusSteps) * kComboBonusStep;
            result.comboCount = round.comboCount;
            result.comboBonus = extra;
            result.scoreDelta += extra;
        }
        round.score += result.scoreDelta;
        // 刚交完的是最后一张单：这一下就结束，不用等下一帧。
        if (round.orders->allOrdersFinished()) {
            round.phase = RoundPhase::Finished;
            round.movement.assign(round.movement.size(), PlayerCommand());
        }
        return result;
    }

    void pause() override {
        if (isRunning()) {
            round_->movement.assign(round_->movement.size(), PlayerCommand());
            round_->phase = RoundPhase::Paused;
        }
    }

    void resume() override {
        if (round_ && round_->phase == RoundPhase::Paused) {
            round_->phase = RoundPhase::Running;
        }
    }

    bool restartLevel() override {
        return round_ && startLevel(round_->level);
    }

    void leaveLevel() override {
        round_.reset();
    }

    // 先复制玩家，再由厨房按手持编号收集物品。顺序颠倒时快照会漏掉手里的东西。
    GameSnapshot snapshot() const override {
        GameSnapshot state;
        if (!round_) {
            return state;
        }
        const auto& round = *round_;
        state.phase = round.phase;
        state.roundId = round.id;
        state.levelId = round.level.levelId;
        state.mapId = round.level.mapId;
        state.remainingSeconds = round.remainingSeconds();
        state.score = round.score;
        state.targetScore = round.level.targetScore;
        // 连击只在时间窗口内显示；超时没再交单就归零
        state.comboCount = (round.elapsed - round.lastDeliveryElapsed <= kComboWindowSeconds)
            ? round.comboCount : 0;
        state.players = round.players.Players();
        state.orders = round.orders->orders();
        round.kitchen.copyTo(state);

        // 会移动的工位：按本局已过的秒数填上此刻所在的格子
        const auto* map = GetMapDefinition(round.level.mapId);
        if (map) {
            for (auto& view : state.stations) {
                if (const auto* placement = map->FindStationById(view.state.id)) {
                    view.cell = placement->CellAt(round.elapsed);
                }
            }
        }
        return state;
    }

    bool tryGetResult(RoundResult& out) const override {
        if (!round_ || round_->phase != RoundPhase::Finished) {
            return false;
        }
        out.roundId = round_->id;
        out.levelId = round_->level.levelId;
        out.finalScore = round_->score;
        out.targetScore = round_->level.targetScore;
        out.reachedTarget = out.finalScore >= out.targetScore;
        return true;
    }

private:
    bool isRunning() const {
        return round_ && round_->phase == RoundPhase::Running;
    }

    std::unique_ptr<Round> round_;
    RoundId lastRound_ = kNoRound;
};

}  // namespace

std::unique_ptr<GameSession> CreateGameSession() {
    return std::unique_ptr<GameSession>(new LocalSession());
}

}  // namespace overcooked
