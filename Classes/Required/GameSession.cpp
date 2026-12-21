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
    std::uint32_t lastInteraction = 0;
    std::vector<PlayerCommand> movement{PlayerCommand()};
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
        if (!next->kitchen.initialize(*map) || !next->players.ResetPlayers(map, 1)) {
            return false;
        }
        next->id = ++lastRound_;
        round_.swap(next);
        return true;
    }

    void setMovement(const PlayerCommand& command) override {
        if (!isRunning()) {
            return;
        }
        // 空指令用于停步。其他玩家的输入不能覆盖当前玩家的移动。
        if (command.player != kNoPlayer && !round_->players.GetState(command.player)) {
            return;
        }
        auto& movement = round_->movement.front();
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
        // A 的移动按正常帧步长更新，卡顿补时间时避免角色穿过整张地图。
        constexpr double kMaxMovementStep = 0.1;
        const auto moveSeconds = static_cast<float>(std::min(step, kMaxMovementStep));
        round.players.Update(moveSeconds, round.movement);

        // 炉灶需要本帧经过的秒数，订单需要从开局起累计的秒数。
        // 最后一帧直接对齐关卡终点，避免结算时还显示剩余时间。
        round.elapsed = step >= remaining ? round.level.durationSeconds : round.elapsed + step;
        round.kitchen.advance(step);
        round.orders->advanceTo(round.elapsed);
        if (round.elapsed >= round.level.durationSeconds) {
            round.phase = RoundPhase::Finished;
            round.movement.assign(1, PlayerCommand());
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
        round.score += result.scoreDelta;
        return result;
    }

    void pause() override {
        if (isRunning()) {
            round_->movement.assign(1, PlayerCommand());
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
        state.players = round.players.Players();
        state.orders = round.orders->orders();
        round.kitchen.copyTo(state);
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
