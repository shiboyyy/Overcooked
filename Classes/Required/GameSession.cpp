// 对局入口。startLevel 建立一局，advance 推进时间，submit 处理一次交互。
// 做菜和拿放交给 Kitchen，订单匹配交给 OrderSystem，只有这里累加总分。
#include "GameSession.h"
#include "GameSnapshot.h"
#include "Kitchen.h"
#include "LevelConfig.h"
#include "OrderSystem.h"
#include "PlayerManager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace overcooked {
namespace {

// 连击只根据成功交付的时间推进，快照读取不会改变连击状态。
class DeliveryCombo {
public:
    int countAt(double elapsed) const {
        return lastDelivery_ && elapsed - *lastDelivery_ <= kWindowSeconds ? count_ : 0;
    }

    void applyTo(CommandOutcome& result, double elapsed) {
        const int preceding = countAt(elapsed);
        count_ = preceding + 1;
        lastDelivery_ = elapsed;
        result.comboCount = count_;
        result.comboBonus = DeliveryComboBonus(static_cast<std::size_t>(preceding));
        result.scoreDelta += result.comboBonus;
    }

private:
    static constexpr double kWindowSeconds = 30.0;
    std::optional<double> lastDelivery_;
    int count_ = 0;
};

// 一局的所有可变数据随 Round 一起销毁，重开不会继承旧分数或旧食材。
struct Round {
    explicit Round(const LevelConfig& config)
        : level(config), movement(static_cast<std::size_t>(config.playerCount)) {
        orders->reset(level);
    }

    // 工位、玩家和订单都准备好后，外层才会用这局替换旧局。
    bool initialize() {
        const auto* map = GetMapDefinition(level.mapId);
        return map && kitchen.initialize(*map) && players.ResetPlayers(map, level.playerCount);
    }

    double remainingSeconds() const {
        return level.durationSeconds - elapsed;
    }

    void stopMovement() {
        std::fill(movement.begin(), movement.end(), PlayerCommand{});
    }

    void finishIfNeeded() {
        if (elapsed >= level.durationSeconds || orders->allOrdersFinished()) {
            phase = RoundPhase::Finished;
            stopMovement();
        }
    }

    // 只有厨房确认交单成功，才计算连击、累加分数并检查最后一单。
    void recordDelivery(CommandOutcome& result) {
        combo.applyTo(result, elapsed);
        score += result.scoreDelta;
        finishIfNeeded();
    }

    // 主机与客机各自编号。每位玩家只和自己的上一条交互指令比较。
    bool acceptInteraction(const PlayerCommand& command) {
        const auto sequence = command.sequence;
        auto& lastInteraction = lastInteractions[static_cast<std::size_t>(command.player - 1)];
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
    DeliveryCombo combo;
    std::array<std::uint32_t, kMaxPlayerCount> lastInteractions{};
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
        // 重开时传入的 level 可能属于旧局，替换前必须完成复制和初始化。
        auto next = std::make_unique<Round>(level);
        if (!next->initialize()) {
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
        // 单人旧调用用空指令停步，明确指定玩家的输入只更新自己的移动槽。
        const PlayerId player = command.player == kNoPlayer ? 1 : command.player;
        if (player < 1 || player > round_->level.playerCount) {
            return;
        }
        const auto index = static_cast<std::size_t>(player - 1);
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
        round.finishIfNeeded();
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
        if (!round.acceptInteraction(command)) {
            return CommandOutcome();  // 重复指令不操作，也不覆盖上一条界面提示。
        }
        const auto reason = round.players.CanInteractWith(command.player, player->target.station);
        if (reason != PlayerDenialReason::kNone) {
            return CommandOutcome::denied(reason);
        }
        auto result = round.kitchen.interact(*player, round.players, *round.orders);
        if (result.completedOrder) {
            round.recordDelivery(result);
        }
        return result;
    }

    void pause() override {
        if (isRunning()) {
            round_->stopMovement();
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
        state.comboCount = round.combo.countAt(round.elapsed);
        state.players = round.players.Players();
        state.orders = round.orders->orders();
        // 初始化时已验证地图。工位、加工进度和移动餐车坐标在同一次遍历中写入。
        round.kitchen.copyTo(state, *round.players.GetMap(), round.elapsed);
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
    return std::make_unique<LocalSession>();
}

}  // namespace overcooked
