// =============================================================================
// NetSession.cpp —— 联机主机 / 客户端的实现
// =============================================================================

#include "NetSession.h"

#include <algorithm>
#include <cstdio>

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
    client_.Close();
    hasClient_ = false;
    remoteMove_ = PlayerCommand();
    remoteMove_.player = 2;
    inner_->setMovement(remoteMove_);
}

void NetHostSession::PollNetwork() {
    // 1. 还没有客户端时，看看有没有人连进来
    if (!hasClient_ && listener_.IsOpen()) {
        if (listener_.Accept(client_)) {
            hasClient_ = true;
            remoteMove_ = PlayerCommand();
            // 如果主机已经在某一局里了（例如客户端中途加入），把开局信息补发一次
            if (hasStartInfo_) {
                client_.Send(static_cast<std::uint8_t>(net::MessageType::kStartLevel),
                             net::EncodeStartLevel(startInfo_));
            }
            SendSnapshot();
        }
    }
    if (!hasClient_) {
        return;
    }

    // 2. 读客户端发来的消息
    std::vector<net::TcpSocket::Message> inbox;
    if (!client_.Poll(inbox)) {
        // 客户端断开了：主机继续自己玩（2 号玩家停在原地）
        client_.Close();
        hasClient_ = false;
        remoteMove_ = PlayerCommand();
        remoteMove_.player = 2;
        inner_->setMovement(remoteMove_);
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
            case net::MessageType::kInput: {
                PlayerCommand command;
                RoundId roundId = kNoRound;
                if (!net::DecodeCommand(message.payload.data(), message.payload.size(), command, roundId)) {
                    break;
                }
                const auto state = inner_->snapshot();
                if (state.phase != RoundPhase::Running || state.roundId != roundId) break;
                command.player = 2;  // 客户端永远操作 2 号玩家
                remoteMove_ = command;
                remoteMove_.interactPressed = false;
                if (command.interactPressed) {
                    // 和主机自己的操作走同一个入口 submit，规则完全一致
                    const CommandOutcome outcome = inner_->submit(command);
                    SendOutcome(outcome);
                }
                break;
            }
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
    startInfo_.levelId = config.levelId;
    startInfo_.mapId = config.mapId;
    startInfo_.playerCount = 2;
    hasStartInfo_ = true;
    remoteMove_ = PlayerCommand();

    if (hasClient_) {
        client_.Send(static_cast<std::uint8_t>(net::MessageType::kStartLevel),
                     net::EncodeStartLevel(startInfo_));
    }
    SendSnapshot();
    return true;
}

void NetHostSession::advance(double deltaSeconds) {
    PollNetwork();
    if (hasClient_) {
        // 客户端的方向是"持续输入"：没发新方向就一直保持上次的
        inner_->setMovement(remoteMove_);
    }
    inner_->advance(deltaSeconds);
    if (hasClient_) {
        SendSnapshot();
    }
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
    remoteMove_ = PlayerCommand();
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
        remoteMove_ = PlayerCommand();
        SendSnapshot();
    }
    return ok;
}

void NetHostSession::leaveLevel() {
    inner_->leaveLevel();
    hasStartInfo_ = false;
    if (hasClient_) {
        client_.Send(static_cast<std::uint8_t>(net::MessageType::kBye), {});
        client_.Flush();
    }
    // 不断开监听：主机可以回选关界面再开一局
    client_.Close();
    hasClient_ = false;
    remoteMove_ = PlayerCommand();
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
    if (!socket_.Connect(ip, port, timeoutMs)) {
        return false;
    }
    connected_ = true;
    startReceived_ = false;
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
                startInfo_ = info;
                startReceived_ = true;
                if (const auto* map = GetMapDefinition(info.mapId)) {
                    // 让 KitchenScene::createForSession 能通过 playerManager().GetMap() 拿到地图
                    players_.ResetPlayers(map, info.playerCount);
                }
            }
            break;
        }
        case net::MessageType::kSnapshot: {
            GameSnapshot state;
            if (net::DecodeSnapshot(message.payload.data(), message.payload.size(), state)) {
                if (state.phase != RoundPhase::Running || state.roundId != snapshot_.roundId) {
                    localMove_ = PlayerCommand();
                    lastSentMove_ = MoveDir::kNone;
                    hasPendingOutcome_ = false;
                }
                snapshot_ = std::move(state);
            }
            break;
        }
        case net::MessageType::kOutcome: {
            CommandOutcome outcome;
            if (net::DecodeOutcome(message.payload.data(), message.payload.size(), outcome)) {
                pendingOutcome_ = outcome;
                hasPendingOutcome_ = true;
            }
            break;
        }
        case net::MessageType::kBye:
            connected_ = false;
            snapshot_.phase = RoundPhase::Idle;
            break;
        default:
            break;
    }
}

bool NetClientSession::PollStartLevel(MapId& mapId) {
    if (!connected_) {
        return false;
    }
    std::vector<net::TcpSocket::Message> inbox;
    if (!socket_.Poll(inbox)) {
        connected_ = false;
        return false;
    }
    for (const auto& message : inbox) {
        HandleMessage(message);
    }
    if (!startReceived_) {
        return false;
    }
    startReceived_ = false;
    mapId = startInfo_.mapId;
    return true;
}

void NetClientSession::SendCommand(bool interact) {
    PlayerCommand command;
    command.player = 2;  // 客户端固定是 2 号玩家
    command.move = localMove_.move;
    command.interactPressed = interact;
    command.sequence = localMove_.sequence;
    socket_.Send(static_cast<std::uint8_t>(net::MessageType::kInput), net::EncodeCommand(command, snapshot_.roundId));
}

bool NetClientSession::startLevel(const LevelConfig& /*level*/) {
    // 客户端不自己开局：等主机发 kStartLevel 消息，由大厅界面调用 PollStartLevel
    return false;
}

void NetClientSession::advance(double deltaSeconds) {
    (void)deltaSeconds;  // 客户端没有自己的时钟：时间来自主机的快照
    if (!connected_) {
        return;
    }
    // 移动方向变了才发，避免每帧都发重复的数据
    if (snapshot_.phase == RoundPhase::Running && localMove_.move != lastSentMove_) {
        lastSentMove_ = localMove_.move;
        SendCommand(false);
    }
    std::vector<net::TcpSocket::Message> inbox;
    if (!socket_.Poll(inbox)) {
        connected_ = false;
        snapshot_.phase = RoundPhase::Idle;
        return;
    }
    for (const auto& message : inbox) {
        HandleMessage(message);
    }
}

void NetClientSession::setMovement(const PlayerCommand& command) {
    localMove_ = command;
    localMove_.player = 2;
}

const PlayerManager& NetClientSession::playerManager() const {
    return players_;
}

CommandOutcome NetClientSession::submit(const PlayerCommand& command) {
    if (!connected_ || snapshot_.phase != RoundPhase::Running) {
        return CommandOutcome::denied(ActionDenialReason::kGameNotRunning);
    }
    localMove_.sequence = command.sequence;
    SendCommand(true);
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
    socket_.Close();
    connected_ = false;
    snapshot_ = GameSnapshot();
    hasPendingOutcome_ = false;
    lastSentMove_ = MoveDir::kNone;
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
    if (!hasPendingOutcome_) {
        return false;
    }
    hasPendingOutcome_ = false;
    out = pendingOutcome_;
    return true;
}

}  // namespace overcooked
