#pragma once
// =============================================================================
// NetSession.h —— 局域网联机的两个"对局入口"
//
//   NetHostSession   ：主机。自己跑一份普通本地对局（2 名玩家），
//                      把 2 号玩家的操作从网络收进来，每帧把快照广播出去。
//   NetClientSession ：客户端。自己不跑规则，只把 2 号玩家的操作发出去，
//                      把主机发回来的快照当作对局状态来画。
//
// 两个类都实现 GameSession，所以界面（GameUi）和厨房场景（KitchenScene）
// 不用关心自己接的是本地对局还是联机对局 —— 这是"同一接口、不同实现"。
// =============================================================================

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "GameSession.h"
#include "NetProtocol.h"
#include "NetSocket.h"
#include "PlayerManager.h"

namespace overcooked {

// -----------------------------------------------------------------------------
// 主机
// -----------------------------------------------------------------------------
class NetHostSession : public GameSession {
public:
    NetHostSession();
    ~NetHostSession() override;

    // 开始在 port 上监听，等一个客户端连进来。端口被占用等原因失败返回 false。
    bool StartListening(unsigned short port = net::kDefaultPort);
    bool IsListening() const;
    // 是否已经有客户端连上
    bool HasClient() const { return hasClient_; }
    // 踢掉当前客户端（继续监听，等下一个）
    void DisconnectClient();
    // 本机可用的 IP（显示给房主看）
    static std::string LocalAddresses() { return net::LocalIPv4Addresses(); }

    // ---- GameSession ----
    bool startLevel(const LevelConfig& level) override;
    void advance(double deltaSeconds) override;
    void setMovement(const PlayerCommand& command) override;
    const PlayerManager& playerManager() const override;
    CommandOutcome submit(const PlayerCommand& command) override;
    void pause() override;
    void resume() override;
    bool restartLevel() override;
    void leaveLevel() override;
    GameSnapshot snapshot() const override;
    bool tryGetResult(RoundResult& out) const override;

private:
    void CloseClient();
    void PollNetwork();
    void HandleInput(const net::TcpSocket::Message& message);
    void SendStartLevel();
    void SendSnapshot();
    void SendOutcome(const CommandOutcome& outcome);

    std::unique_ptr<GameSession> inner_;  // 真正跑规则的那一局（本地对局）
    net::TcpSocket listener_;
    net::TcpSocket client_;
    bool hasClient_ = false;
    std::optional<net::StartLevelInfo> startInfo_;  // 已开局时，新加入的客机也能拿到地图。
};

// -----------------------------------------------------------------------------
// 客户端
// -----------------------------------------------------------------------------
class NetClientSession : public GameSession {
public:
    NetClientSession();
    ~NetClientSession() override;

    // 连接主机，最多等 timeoutMs 毫秒。成功后自动向主机报到。
    bool Connect(const std::string& ip, unsigned short port = net::kDefaultPort, int timeoutMs = 3000);
    bool IsConnected() const { return connected_; }

    // 大厅里每帧调用：收到主机发来的"开局"消息就返回 true，并填好地图编号。
    bool PollStartLevel(MapId& mapId);

    // ---- GameSession ----
    bool startLevel(const LevelConfig& level) override;
    void advance(double deltaSeconds) override;
    void setMovement(const PlayerCommand& command) override;
    const PlayerManager& playerManager() const override;
    CommandOutcome submit(const PlayerCommand& command) override;
    void pause() override;
    void resume() override;
    bool restartLevel() override;
    void leaveLevel() override;
    GameSnapshot snapshot() const override;
    bool tryGetResult(RoundResult& out) const override;
    bool takePendingOutcome(CommandOutcome& out) override;

private:
    void PollNetwork();
    void CloseConnection();
    void ResetMovement();
    void HandleMessage(const net::TcpSocket::Message& message);
    void SendCommand(bool interact);

    net::TcpSocket socket_;
    PlayerManager players_;      // 只用来给 KitchenScene 提供"当前地图"指针
    GameSnapshot snapshot_;      // 主机发来的最新快照
    bool connected_ = false;
    std::optional<MapId> pendingMap_;             // 大厅只消费一次开局通知。
    std::optional<CommandOutcome> pendingOutcome_;  // 每帧最多展示最近一次回执。
    PlayerCommand localMove_;    // 本机这一帧的移动方向
    MoveDir lastSentMove_ = MoveDir::kNone;
};

}  // namespace overcooked
