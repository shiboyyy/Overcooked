// =============================================================================
// NetSession.cpp —— 联机主机 / 客户端的实现
// =============================================================================

#include "NetSession.h"

#include <utility>
#include <vector>

#include "GameSnapshot.h"
#include "LevelConfig.h"
#include "MapDefinition.h"
#include "PlayerManager.h"

namespace overcooked {

// =============================================================================
// NetHostSession
// =============================================================================
NetHostSession::NetHostSession() : inner_(CreateGameSession()) {}

NetHostSession::~NetHostSession() {
    DisconnectClient();
    listener_.Close();
}

bool NetHostSession::StartListening(unsigned short port) {
    return listener_.Listen(port);
}

bool NetHostSession::IsListening() const {
    return listener_.IsOpen();
}

void NetHostSession::DisconnectClient() {
    if (hasClient_) {
        client_.Send(static_cast<std::uint8_t>(net::MessageType::kBye), {});
        client_.Flush();
    }
    CloseClient();
}

void NetHostSession::CloseClient() {
    client_.Close();
    hasClient_ = false;
    // 对局已经为每位玩家保存方向。断线时只清掉客机那一格。
    inner_->setMovement(PlayerCommand{2});
}

void NetHostSession::PollNetwork() {
    if (!hasClient_) {
        if (!listener_.IsOpen() || !listener_.Accept(client_)) {
            return;
        }
        hasClient_ = true;
        SendStartLevel();
    }

    std::vector<net::TcpSocket::Message> inbox;
    if (!client_.Poll(inbox)) {
        // 客户端断开了：主机继续自己玩（2 号玩家停在原地）
        CloseClient();
        return;
    }
    for (const auto& message : inbox) {
        switch (static_cast<net::MessageType>(message.type)) {
            case net::MessageType::kHello:
                if (message.payload.size() != 2 ||
                    ((static_cast<unsigned int>(message.payload[0]) << 8) | message.payload[1])
                        != net::kProtocolVersion) {
                    DisconnectClient();
                    return;
                }
                break;
            case net::MessageType::kInput:
                HandleInput(message);
                break;
            case net::MessageType::kPauseRequest:
                pause();
                break;
            case net::MessageType::kResumeRequest:
                resume();
                break;
            case net::MessageType::kRestartRequest:
                restartLevel();
                break;
            case net::MessageType::kLeave:
                DisconnectClient();
                return;
            default:
                break;
        }
    }
}

void NetHostSession::HandleInput(const net::TcpSocket::Message& message) {
    PlayerCommand command;
    RoundId roundId = kNoRound;
    if (!net::DecodeCommand(message.payload.data(), message.payload.size(), command, roundId)) {
        return;
    }
    const auto state = inner_->snapshot();
    if (state.phase != RoundPhase::Running || state.roundId != roundId) {
        return;
    }

    // 移动持续到方向改变。交互只在收到按键的这一次触发。
    command.player = 2;
    inner_->setMovement(command);
    if (command.interactPressed) {
        SendOutcome(inner_->submit(command));
    }
}

void NetHostSession::SendStartLevel() {
    if (hasClient_ && startInfo_) {
        client_.Send(static_cast<std::uint8_t>(net::MessageType::kStartLevel),
                     net::EncodeStartLevel(*startInfo_));
    }
}

void NetHostSession::SendSnapshot() {
    if (!hasClient_) {
        return;
    }
    const GameSnapshot state = inner_->snapshot();
    client_.Send(static_cast<std::uint8_t>(net::MessageType::kSnapshot), net::EncodeSnapshot(state));
}

void NetHostSession::SendOutcome(const CommandOutcome& outcome) {
    if (!hasClient_) {
        return;
    }
    client_.Send(static_cast<std::uint8_t>(net::MessageType::kOutcome), net::EncodeOutcome(outcome));
}

bool NetHostSession::startLevel(const LevelConfig& level) {
    LevelConfig config = level;
    config.playerCount = 2;  // 联机固定两名玩家：1 号主机，2 号客户端
    if (!inner_->startLevel(config)) {
        return false;
    }
    startInfo_ = net::StartLevelInfo{config.levelId, config.mapId, config.playerCount};
    SendStartLevel();
    SendSnapshot();
    return true;
}

void NetHostSession::advance(double deltaSeconds) {
    PollNetwork();
    inner_->advance(deltaSeconds);
    SendSnapshot();
}

void NetHostSession::setMovement(const PlayerCommand& command) {
    inner_->setMovement(command);  // 主机自己的 1 号玩家
}

const PlayerManager& NetHostSession::playerManager() const {
    return inner_->playerManager();
}

CommandOutcome NetHostSession::submit(const PlayerCommand& command) {
    return inner_->submit(command);  // 主机自己的 1 号玩家
}

void NetHostSession::pause() {
    inner_->pause();
    SendSnapshot();
}

void NetHostSession::resume() {
    inner_->resume();
    SendSnapshot();
}

bool NetHostSession::restartLevel() {
    const bool ok = inner_->restartLevel();
    if (ok) {
        SendSnapshot();
    }
    return ok;
}

void NetHostSession::leaveLevel() {
    inner_->leaveLevel();
    startInfo_.reset();
    // 留着监听端口，房主返回大厅后仍能接收新连接。
    DisconnectClient();
}

GameSnapshot NetHostSession::snapshot() const {
    return inner_->snapshot();
}

bool NetHostSession::tryGetResult(RoundResult& out) const {
    return inner_->tryGetResult(out);
}

// =============================================================================
// NetClientSession
// =============================================================================
NetClientSession::NetClientSession() = default;

NetClientSession::~NetClientSession() {
    socket_.Close();
}

bool NetClientSession::Connect(const std::string& ip, unsigned short port, int timeoutMs) {
    // 重用同一个客户端时，清掉上一台主机的地图通知、输入与交互回执。
    leaveLevel();
    if (!socket_.Connect(ip, port, timeoutMs)) {
        return false;
    }
    connected_ = true;
    // 报到：带上协议版本，版本不一致主机可以拒绝
    std::vector<std::uint8_t> hello;
    hello.push_back(static_cast<std::uint8_t>((net::kProtocolVersion >> 8) & 0xFF));
    hello.push_back(static_cast<std::uint8_t>(net::kProtocolVersion & 0xFF));
    socket_.Send(static_cast<std::uint8_t>(net::MessageType::kHello), hello);
    return true;
}

void NetClientSession::HandleMessage(const net::TcpSocket::Message& message) {
    switch (static_cast<net::MessageType>(message.type)) {
        case net::MessageType::kStartLevel: {
            net::StartLevelInfo info;
            if (net::DecodeStartLevel(message.payload.data(), message.payload.size(), info)) {
                const auto* map = GetMapDefinition(info.mapId);
                if (map && info.playerCount == 2 && players_.ResetPlayers(map, info.playerCount)) {
                    pendingMap_ = info.mapId;
                }
            }
            break;
        }
        case net::MessageType::kSnapshot: {
            GameSnapshot state;
            if (net::DecodeSnapshot(message.payload.data(), message.payload.size(), state)) {
                const bool newRound = state.roundId != snapshot_.roundId;
                if (newRound || state.phase != RoundPhase::Running) {
                    ResetMovement();
                }
                // 结算快照可能紧跟最后一次交互回执。只有换局才丢弃旧回执。
                if (newRound) {
                    pendingOutcome_.reset();
                }
                snapshot_ = std::move(state);
            }
            break;
        }
        case net::MessageType::kOutcome: {
            CommandOutcome outcome;
            if (net::DecodeOutcome(message.payload.data(), message.payload.size(), outcome)) {
                pendingOutcome_ = outcome;
            }
            break;
        }
        case net::MessageType::kBye:
            CloseConnection();
            break;
        default:
            break;
    }
}

void NetClientSession::ResetMovement() {
    localMove_ = PlayerCommand{2};
    lastSentMove_ = MoveDir::kNone;
}

// 等待开局和正式游戏共用一个收包入口。离线后不再处理这一批里的剩余消息。
void NetClientSession::PollNetwork() {
    if (!connected_) {
        return;
    }
    std::vector<net::TcpSocket::Message> inbox;
    if (!socket_.Poll(inbox)) {
        CloseConnection();
        return;
    }
    for (const auto& message : inbox) {
        HandleMessage(message);
        if (!connected_) {
            return;
        }
    }
}

bool NetClientSession::PollStartLevel(MapId& mapId) {
    PollNetwork();
    if (!pendingMap_) {
        return false;
    }
    mapId = *pendingMap_;
    pendingMap_.reset();
    return true;
}

void NetClientSession::SendCommand(bool interact) {
    auto command = localMove_;
    command.player = 2;
    command.interactPressed = interact;
    lastSentMove_ = command.move;
    socket_.Send(static_cast<std::uint8_t>(net::MessageType::kInput), net::EncodeCommand(command, snapshot_.roundId));
}

bool NetClientSession::startLevel(const LevelConfig& /*level*/) {
    // 客户端不自己开局：等主机发 kStartLevel 消息，由大厅界面调用 PollStartLevel
    return false;
}

void NetClientSession::advance(double /*deltaSeconds*/) {
    // 客户端时钟来自快照，只在方向改变时额外发送移动指令。
    if (connected_ && snapshot_.phase == RoundPhase::Running && localMove_.move != lastSentMove_) {
        SendCommand(false);
    }
    PollNetwork();
}

void NetClientSession::setMovement(const PlayerCommand& command) {
    localMove_ = command;
}

const PlayerManager& NetClientSession::playerManager() const {
    return players_;
}

CommandOutcome NetClientSession::submit(const PlayerCommand& command) {
    if (!connected_ || snapshot_.phase != RoundPhase::Running) {
        return CommandOutcome::denied(ActionDenialReason::kGameNotRunning);
    }
    if (command.interactPressed) {
        localMove_.sequence = command.sequence;
        SendCommand(true);
    }
    // 先当作"没出提示"的成功；主机真正的结果随后通过 kOutcome 消息回来
    return CommandOutcome::success();
}

void NetClientSession::pause() {
    if (connected_) {
        socket_.Send(static_cast<std::uint8_t>(net::MessageType::kPauseRequest), {});
    }
}

void NetClientSession::resume() {
    if (connected_) {
        socket_.Send(static_cast<std::uint8_t>(net::MessageType::kResumeRequest), {});
    }
}

bool NetClientSession::restartLevel() {
    if (!connected_) {
        return false;
    }
    socket_.Send(static_cast<std::uint8_t>(net::MessageType::kRestartRequest), {});
    return true;
}

void NetClientSession::leaveLevel() {
    if (connected_) {
        socket_.Send(static_cast<std::uint8_t>(net::MessageType::kLeave), {});
        socket_.Flush();
    }
    CloseConnection();
}

void NetClientSession::CloseConnection() {
    socket_.Close();
    connected_ = false;
    snapshot_ = {};
    pendingMap_.reset();
    pendingOutcome_.reset();
    ResetMovement();
}

GameSnapshot NetClientSession::snapshot() const {
    return snapshot_;
}

bool NetClientSession::tryGetResult(RoundResult& out) const {
    if (snapshot_.phase != RoundPhase::Finished) {
        return false;
    }
    out.roundId = snapshot_.roundId;
    out.levelId = snapshot_.levelId;
    out.finalScore = snapshot_.score;
    out.targetScore = snapshot_.targetScore;
    out.reachedTarget = snapshot_.score >= snapshot_.targetScore;
    return true;
}

bool NetClientSession::takePendingOutcome(CommandOutcome& out) {
    if (!pendingOutcome_) {
        return false;
    }
    out = *pendingOutcome_;
    pendingOutcome_.reset();
    return true;
}

}  // namespace overcooked
