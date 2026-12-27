// =============================================================================
// NetProtocol.cpp —— 联机消息的序列化实现
// =============================================================================

#include "NetProtocol.h"

#include <cstring>
#include <utility>

namespace overcooked {
namespace net {
namespace {

// 写字节流的小工具：只管往里塞，不管顺序问题（顺序由调用双方约定）
class Writer {
public:
    void U8(std::uint8_t value) { bytes_.push_back(value); }
    void U32(std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8) {
            bytes_.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
        }
    }
    void I32(std::int32_t value) { U32(static_cast<std::uint32_t>(value)); }
    void F32(float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        U32(bits);
    }
    void F64(double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        U32(static_cast<std::uint32_t>(bits >> 32));
        U32(static_cast<std::uint32_t>(bits & 0xFFFFFFFFu));
    }

    std::vector<std::uint8_t> Take() { return std::move(bytes_); }

private:
    std::vector<std::uint8_t> bytes_;
};

// 读字节流的小工具。任何一次读越界都会把 ok_ 置为 false，后面的读全部返回 0。
class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}

    bool Ok() const { return ok_; }
    bool AtEnd() const { return pos_ == size_; }

    std::uint8_t U8() {
        if (!Need(1)) return 0;
        return data_[pos_++];
    }
    // 协议中的开关只能写 0 或 1，损坏的按键值不能触发一次交互。
    bool Flag() {
        const auto value = U8();
        if (value > 1) {
            ok_ = false;
        }
        return value == 1;
    }
    std::uint32_t U32() {
        if (!Need(4)) return 0;
        std::uint32_t value = (static_cast<std::uint32_t>(data_[pos_]) << 24) |
                              (static_cast<std::uint32_t>(data_[pos_ + 1]) << 16) |
                              (static_cast<std::uint32_t>(data_[pos_ + 2]) << 8) |
                              static_cast<std::uint32_t>(data_[pos_ + 3]);
        pos_ += 4;
        return value;
    }
    std::int32_t I32() { return static_cast<std::int32_t>(U32()); }
    float F32() {
        const std::uint32_t bits = U32();
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    double F64() {
        const std::uint64_t hi = U32();
        const std::uint64_t lo = U32();
        const std::uint64_t bits = (hi << 32) | lo;
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    // 读一个数量上限，防止坏数据让我们分配几 GB 内存
    bool Count(std::uint32_t& out, std::uint32_t limit) {
        out = U32();
        if (!ok_ || out > limit) {
            ok_ = false;
            return false;
        }
        return true;
    }

private:
    bool Need(std::size_t n) {
        if (!ok_ || !data_ || n > size_ - pos_) {
            ok_ = false;
            return false;
        }
        return true;
    }

    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_ = 0;
    bool ok_ = true;
};

// 各字段的数量上限（防止坏数据撑爆内存）
constexpr std::uint32_t kMaxPlayers = 8;
constexpr std::uint32_t kMaxStations = 1024;
constexpr std::uint32_t kMaxItems = 4096;
constexpr std::uint32_t kMaxPlates = 1024;
constexpr std::uint32_t kMaxOrders = 512;
constexpr std::uint32_t kMaxPlateIngredients = 64;

void WritePlayer(Writer& w, const PlayerState& p) {
    w.I32(p.player);
    w.F32(p.position.x);
    w.F32(p.position.y);
    w.I32(p.cell.col);
    w.I32(p.cell.row);
    w.I32(static_cast<std::int32_t>(p.facing));
    w.I32(p.heldItem);
    w.F32(p.moveSpeed);
    w.I32(p.target.station);
    w.I32(p.target.cell.col);
    w.I32(p.target.cell.row);
    w.U8(p.target.inRange ? 1 : 0);
}

bool ReadPlayer(Reader& r, PlayerState& p) {
    p.player = r.I32();
    p.position.x = r.F32();
    p.position.y = r.F32();
    p.cell.col = r.I32();
    p.cell.row = r.I32();
    p.facing = static_cast<Facing>(r.I32());
    p.heldItem = r.I32();
    p.moveSpeed = r.F32();
    p.target.station = r.I32();
    p.target.cell.col = r.I32();
    p.target.cell.row = r.I32();
    p.target.inRange = r.Flag();
    return r.Ok();
}

}  // namespace

// -----------------------------------------------------------------------------
// 开局消息
// -----------------------------------------------------------------------------
std::vector<std::uint8_t> EncodeStartLevel(const StartLevelInfo& info) {
    Writer w;
    w.U32(kProtocolVersion);
    w.I32(info.levelId);
    w.I32(info.mapId);
    w.I32(info.playerCount);
    return w.Take();
}

bool DecodeStartLevel(const std::uint8_t* data, std::size_t size, StartLevelInfo& out) {
    Reader r(data, size);
    const std::uint32_t version = r.U32();
    StartLevelInfo info;
    info.levelId = r.I32();
    info.mapId = r.I32();
    info.playerCount = r.I32();
    if (!r.Ok() || !r.AtEnd() || version != kProtocolVersion) {
        return false;
    }
    out = info;
    return true;
}

// -----------------------------------------------------------------------------
// 玩家命令
// -----------------------------------------------------------------------------
std::vector<std::uint8_t> EncodeCommand(const PlayerCommand& command, RoundId roundId) {
    Writer w;
    w.I32(roundId);
    w.I32(command.player);
    w.I32(static_cast<std::int32_t>(command.move));
    w.U8(command.interactPressed ? 1 : 0);
    w.U32(command.sequence);
    return w.Take();
}

bool DecodeCommand(const std::uint8_t* data, std::size_t size, PlayerCommand& out, RoundId& roundId) {
    Reader r(data, size);
    const RoundId receivedRound = r.I32();
    PlayerCommand command;
    command.player = r.I32();
    command.move = static_cast<MoveDir>(r.I32());
    command.interactPressed = r.Flag();
    command.sequence = r.U32();
    if (!r.Ok() || !r.AtEnd() || !IsValidId(receivedRound) ||
        command.move < MoveDir::kNone || command.move > MoveDir::kDownRight) {
        return false;
    }
    out = command;
    roundId = receivedRound;
    return true;
}

// -----------------------------------------------------------------------------
// 操作结果
// -----------------------------------------------------------------------------
std::vector<std::uint8_t> EncodeOutcome(const CommandOutcome& outcome) {
    Writer w;
    w.U8(outcome.action.success ? 1 : 0);
    w.I32(static_cast<std::int32_t>(outcome.action.playerReason));
    w.I32(static_cast<std::int32_t>(outcome.action.actionReason));
    w.U8(outcome.completedOrder ? 1 : 0);
    w.I32(outcome.completedOrderId);
    w.I32(outcome.scoreDelta);
    w.I32(outcome.comboCount);
    w.I32(outcome.comboBonus);
    return w.Take();
}

bool DecodeOutcome(const std::uint8_t* data, std::size_t size, CommandOutcome& out) {
    Reader r(data, size);
    CommandOutcome outcome;
    outcome.action.success = r.Flag();
    outcome.action.playerReason = static_cast<PlayerDenialReason>(r.I32());
    outcome.action.actionReason = static_cast<ActionDenialReason>(r.I32());
    outcome.completedOrder = r.Flag();
    outcome.completedOrderId = r.I32();
    outcome.scoreDelta = r.I32();
    outcome.comboCount = r.I32();
    outcome.comboBonus = r.I32();
    if (!r.Ok() || !r.AtEnd()) {
        return false;
    }
    out = outcome;
    return true;
}

// -----------------------------------------------------------------------------
// 对局快照（最大的一条消息：玩家、工位、物品、餐盘、订单全在里面）
// -----------------------------------------------------------------------------
std::vector<std::uint8_t> EncodeSnapshot(const GameSnapshot& state) {
    Writer w;
    w.U8(static_cast<std::uint8_t>(state.phase));
    w.I32(state.roundId);
    w.I32(state.levelId);
    w.I32(state.mapId);
    w.F64(state.remainingSeconds);
    w.I32(state.score);
    w.I32(state.targetScore);
    w.I32(state.comboCount);

    w.U32(static_cast<std::uint32_t>(state.players.size()));
    for (const auto& player : state.players) {
        WritePlayer(w, player);
    }

    w.U32(static_cast<std::uint32_t>(state.stations.size()));
    for (const auto& view : state.stations) {
        w.I32(view.state.id);
        w.I32(static_cast<std::int32_t>(view.state.kind));
        w.I32(static_cast<std::int32_t>(view.state.supplyIngredient));
        w.I32(view.state.itemId);
        w.I32(static_cast<std::int32_t>(view.state.processState));
        w.F32(view.state.elapsedTime);
        w.F32(view.progress);
        w.I32(view.cell.col);
        w.I32(view.cell.row);
    }

    w.U32(static_cast<std::uint32_t>(state.items.size()));
    for (const auto& item : state.items) {
        w.I32(item.id);
        w.I32(static_cast<std::int32_t>(item.kind));
        w.I32(static_cast<std::int32_t>(item.ingredient));
        w.I32(static_cast<std::int32_t>(item.cutState));
        w.I32(static_cast<std::int32_t>(item.heatState));
    }

    w.U32(static_cast<std::uint32_t>(state.plates.size()));
    for (const auto& plate : state.plates) {
        w.I32(plate.plateId);
        w.I32(plate.contents.plateId);
        w.U32(static_cast<std::uint32_t>(plate.contents.ingredients.size()));
        for (ItemId ingredient : plate.contents.ingredients) {
            w.I32(ingredient);
        }
    }

    w.U32(static_cast<std::uint32_t>(state.orders.size()));
    for (const auto& order : state.orders) {
        w.I32(order.orderId);
        w.I32(order.recipeId);
        w.U32(order.creationSequence);
        w.F64(order.remainingSeconds);
        w.I32(order.points);
        w.I32(static_cast<std::int32_t>(order.status));
        w.U8(order.requiresPackaging ? 1 : 0);
    }
    return w.Take();
}

bool DecodeSnapshot(const std::uint8_t* data, std::size_t size, GameSnapshot& out) {
    Reader r(data, size);
    GameSnapshot state;
    state.phase = static_cast<RoundPhase>(r.U8());
    state.roundId = r.I32();
    state.levelId = r.I32();
    state.mapId = r.I32();
    state.remainingSeconds = r.F64();
    state.score = r.I32();
    state.targetScore = r.I32();
    state.comboCount = r.I32();

    std::uint32_t count = 0;
    if (!r.Count(count, kMaxPlayers)) return false;
    state.players.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (!ReadPlayer(r, state.players[i])) return false;
    }

    if (!r.Count(count, kMaxStations)) return false;
    state.stations.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& view = state.stations[i];
        view.state.id = r.I32();
        view.state.kind = static_cast<StationKind>(r.I32());
        view.state.supplyIngredient = static_cast<IngredientKind>(r.I32());
        view.state.itemId = r.I32();
        view.state.processState = static_cast<StationProcessState>(r.I32());
        view.state.elapsedTime = r.F32();
        view.progress = r.F32();
        view.cell.col = r.I32();
        view.cell.row = r.I32();
    }

    if (!r.Count(count, kMaxItems)) return false;
    state.items.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& item = state.items[i];
        item.id = r.I32();
        item.kind = static_cast<ItemKind>(r.I32());
        item.ingredient = static_cast<IngredientKind>(r.I32());
        item.cutState = static_cast<CutState>(r.I32());
        item.heatState = static_cast<HeatState>(r.I32());
    }

    if (!r.Count(count, kMaxPlates)) return false;
    state.plates.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& plate = state.plates[i];
        plate.plateId = r.I32();
        plate.contents.plateId = r.I32();
        std::uint32_t ingredientCount = 0;
        if (!r.Count(ingredientCount, kMaxPlateIngredients)) return false;
        plate.contents.ingredients.resize(ingredientCount);
        for (std::uint32_t j = 0; j < ingredientCount; ++j) {
            plate.contents.ingredients[j] = r.I32();
        }
    }

    if (!r.Count(count, kMaxOrders)) return false;
    state.orders.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& order = state.orders[i];
        order.orderId = r.I32();
        order.recipeId = r.I32();
        order.creationSequence = r.U32();
        order.remainingSeconds = r.F64();
        order.points = r.I32();
        order.status = static_cast<OrderStatus>(r.I32());
        order.requiresPackaging = r.Flag();
    }

    if (!r.Ok() || !r.AtEnd()) {
        return false;
    }
    out = std::move(state);
    return true;
}

}  // namespace net
}  // namespace overcooked
