// =============================================================================
// NetTest.cpp —— 联机协议与联机会话的测试
//   1. 序列化往返：快照、指令、操作结果、开局消息 编码再解码后内容不变
//   2. 回环联机：同一个进程里开一个主机和一个客户端，通过 127.0.0.1 真连一次，
//      验证开局、移动、交互反馈、暂停/继续、重开、退出 全流程
// =============================================================================
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "GameSession.h"
#include "GameSnapshot.h"
#include "LevelConfig.h"
#include "NetProtocol.h"
#include "NetSession.h"

using namespace overcooked;

static int g_failures = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_failures;
}

static void TestProtocol() {
    auto game = CreateGameSession();
    assert(game->startLevel(DefaultLevels()[2]));
    game->advance(1.5);
    const GameSnapshot state = game->snapshot();

    std::vector<std::uint8_t> bytes = net::EncodeSnapshot(state);
    Check(!bytes.empty() && bytes.size() < 8192, "快照编码成一条不太大的消息");
    GameSnapshot back;
    Check(net::DecodeSnapshot(bytes.data(), bytes.size(), back), "快照解码成功");
    Check(back.phase == state.phase && back.roundId == state.roundId &&
          back.levelId == state.levelId && back.mapId == state.mapId,
          "快照：阶段与编号一致");
    Check(std::fabs(back.remainingSeconds - state.remainingSeconds) < 1e-9 &&
          back.score == state.score && back.targetScore == state.targetScore &&
          back.comboCount == state.comboCount,
          "快照：时间、分数、连击一致");
    Check(back.players.size() == state.players.size() &&
          back.players[0].position.x == state.players[0].position.x &&
          back.players[0].heldItem == state.players[0].heldItem,
          "快照：玩家一致");
    Check(back.stations.size() == state.stations.size() &&
          back.stations[0].state.kind == state.stations[0].state.kind &&
          back.stations[0].cell == state.stations[0].cell &&
          back.stations[0].progress == state.stations[0].progress,
          "快照：工位一致");
    Check(back.items.size() == state.items.size() && back.plates.size() == state.plates.size() &&
          back.orders.size() == state.orders.size(), "快照：物品、餐盘、订单数量一致");

    // 指令
    PlayerCommand cmd;
    cmd.player = 2;
    cmd.move = MoveDir::kUpLeft;
    cmd.interactPressed = true;
    cmd.sequence = 42;
    auto cmdBytes = net::EncodeCommand(cmd, 11);
    PlayerCommand cmdBack;
    RoundId decodedRound = kNoRound;
    Check(net::DecodeCommand(cmdBytes.data(), cmdBytes.size(), cmdBack, decodedRound) &&
          decodedRound == 11 && cmdBack.player == 2 && cmdBack.move == MoveDir::kUpLeft &&
          cmdBack.interactPressed && cmdBack.sequence == 42, "指令编码往返一致");

    // 损坏的输入不能改写上次成功解析的命令，也不能触发一次交互。
    auto invalidInput = cmdBytes;
    invalidInput[12] = 2;  // 局号、玩家号、方向各 4 字节，下一字节是交互开关。
    Check(!net::DecodeCommand(invalidInput.data(), invalidInput.size(), cmdBack, decodedRound) &&
          cmdBack.sequence == 42 && decodedRound == 11, "非法交互开关被拒绝且保留原值");
    invalidInput = cmdBytes;
    invalidInput[11] = 99;
    Check(!net::DecodeCommand(invalidInput.data(), invalidInput.size(), cmdBack, decodedRound),
          "未知方向被拒绝");
    Check(!net::DecodeCommand(nullptr, cmdBytes.size(), cmdBack, decodedRound),
          "空指令缓冲区被拒绝");

    // 操作结果
    CommandOutcome outcome = CommandOutcome::denied(ActionDenialReason::kBurnt);
    outcome.completedOrder = true;
    outcome.completedOrderId = 3;
    outcome.scoreDelta = 25;
    outcome.comboCount = 2;
    outcome.comboBonus = 5;
    auto outBytes = net::EncodeOutcome(outcome);
    CommandOutcome outBack;
    Check(net::DecodeOutcome(outBytes.data(), outBytes.size(), outBack) &&
          !outBack.action.success && outBack.action.actionReason == ActionDenialReason::kBurnt &&
          outBack.completedOrder && outBack.completedOrderId == 3 &&
          outBack.scoreDelta == 25 && outBack.comboCount == 2 && outBack.comboBonus == 5,
          "操作结果编码往返一致");

    // 开局消息
    net::StartLevelInfo info;
    info.levelId = 3;
    info.mapId = 3;
    info.playerCount = 2;
    auto startBytes = net::EncodeStartLevel(info);
    net::StartLevelInfo infoBack;
    Check(net::DecodeStartLevel(startBytes.data(), startBytes.size(), infoBack) &&
          infoBack.levelId == 3 && infoBack.mapId == 3 && infoBack.playerCount == 2,
          "开局消息编码往返一致");

    // 坏数据：截断的消息要拒绝，不能崩
    GameSnapshot broken;
    Check(!net::DecodeSnapshot(bytes.data(), bytes.size() - 3, broken), "截断的快照被拒绝");
    Check(!net::DecodeSnapshot(bytes.data(), 2, broken), "太短的快照被拒绝");
    const std::uint8_t garbage[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    Check(!net::DecodeSnapshot(garbage, sizeof(garbage), broken), "乱码快照被拒绝");
}

#if defined(_WIN32)
static void Pump(NetHostSession& host, NetClientSession& client, int times, double dt = 0.016) {
    for (int i = 0; i < times; ++i) {
        host.advance(dt);
        client.advance(dt);
    }
}

static void TestLoopback() {
    const unsigned short port = 27123;
    NetHostSession host;
    Check(host.StartListening(port), "主机开始监听 27123 端口");

    NetClientSession client;
    Check(client.Connect("127.0.0.1", port), "客户端连上 127.0.0.1");
    for (int i = 0; i < 60 && !host.HasClient(); ++i) host.advance(0.016);
    Check(host.HasClient(), "主机接受了客户端连接");

    // 主机选第三关（烤箱关），联机固定两人
    const auto& level = DefaultLevels()[2];
    Check(host.startLevel(level), "主机开局成功");
    Check(host.snapshot().players.size() == 2, "联机局固定两名玩家");

    MapId mapId = kNoMap;
    bool started = false;
    for (int i = 0; i < 120 && !started; ++i) {
        client.advance(0.016);
        if (client.PollStartLevel(mapId)) started = true;
    }
    Check(started && mapId == level.mapId, "客户端收到开局消息，地图编号正确");

    // 客户端还没发送移动时，空指令也应归到 2 号，不能清掉房主的输入。
    const auto initialHost = host.snapshot().players.front().position;
    PlayerCommand hostMove;
    hostMove.player = 1;
    hostMove.move = MoveDir::kRight;
    host.setMovement(hostMove);
    Pump(host, client, 4, 0.05);
    Check(host.snapshot().players.front().position.x > initialHost.x,
          "客机还未移动时，房主仍能控制 1 号玩家");
    host.setMovement(PlayerCommand{1});

    // 客户端操作 2 号玩家往右走
    const float x0 = host.snapshot().players[1].position.x;
    PlayerCommand move;
    move.player = 2;
    move.move = MoveDir::kRight;
    client.setMovement(move);
    Pump(host, client, 20, 0.05);
    Check(host.snapshot().players[1].position.x > x0, "主机收到并执行了 2 号玩家的移动");

    // 客户端拿到的快照和主机一致
    client.advance(0.016);
    const auto cs = client.snapshot();
    const auto hs = host.snapshot();
    Check(std::fabs(cs.remainingSeconds - hs.remainingSeconds) < 0.5, "客户端倒计时跟主机一致");
    Check(cs.players.size() == 2 && cs.players[1].position.x == hs.players[1].position.x,
          "客户端看到的 2 号玩家位置与主机一致");

    // 移动和交互走不同入口。提交一条没有按交互键的命令不应产生回执。
    CommandOutcome outcome;
    client.submit(move);
    Pump(host, client, 8);
    Check(!client.takePendingOutcome(outcome), "普通移动不会误触发交互");

    // 客户端交互：结果由主机回传
    PlayerCommand inter;
    inter.player = 2;
    inter.interactPressed = true;
    inter.sequence = 7;
    client.submit(inter);
    bool gotOutcome = false;
    for (int i = 0; i < 60 && !gotOutcome; ++i) {
        host.advance(0.016);
        client.advance(0.016);
        if (client.takePendingOutcome(outcome)) gotOutcome = true;
    }
    Check(gotOutcome, "客户端收到主机回传的操作结果");
    Check(!client.takePendingOutcome(outcome), "同一回执只能读取一次");

    // 房主暂停后，客机此前的持续移动也应清除。
    host.pause();
    const auto frozen = host.snapshot();
    Pump(host, client, 16, 0.05);
    Check(client.snapshot().phase == RoundPhase::Paused &&
          client.snapshot().remainingSeconds == frozen.remainingSeconds,
          "主机暂停后客户端看到相同状态，剩余时间冻结");
    host.resume();
    Pump(host, client, 16, 0.05);
    Check(client.snapshot().phase == RoundPhase::Running, "主机继续时客户端收到运行状态");
    Check(host.snapshot().players[1].position.x == frozen.players[1].position.x,
          "继续时不会沿用客机暂停前的方向");

    // 客户端请求暂停 / 继续
    client.pause();
    for (int i = 0; i < 60 && host.snapshot().phase != RoundPhase::Paused; ++i) Pump(host, client, 1);
    Check(host.snapshot().phase == RoundPhase::Paused, "客户端请求暂停后主机暂停");
    client.resume();
    for (int i = 0; i < 60 && host.snapshot().phase != RoundPhase::Running; ++i) Pump(host, client, 1);
    Check(host.snapshot().phase == RoundPhase::Running, "客户端请求继续后主机继续");

    // 客户端请求重开
    const RoundId oldRound = client.snapshot().roundId;
    client.restartLevel();
    bool restarted = false;
    for (int i = 0; i < 120 && !restarted; ++i) {
        Pump(host, client, 1);
        if (client.snapshot().roundId != oldRound && client.snapshot().phase == RoundPhase::Running) {
            restarted = true;
        }
    }
    Check(restarted, "客户端请求重开后拿到新一局的快照");
    Check(host.snapshot().score == 0 && client.snapshot().score == 0, "重开后两边分数都清零");

    // 房主重开后，客机尚未收到新局号时发送的交互仍带旧局号。
    Check(host.restartLevel(), "主机可以重开");
    inter.sequence = 99;
    client.submit(inter);
    Pump(host, client, 16, 0.05);
    Check(!client.takePendingOutcome(outcome), "重开前一局的交互被丢弃");
    Check(client.snapshot().roundId == host.snapshot().roundId, "主机和客机使用同一新局号");

    // 客机在结算后才读取上一条交互回执。最后一次操作仍然属于本局。
    inter.sequence = 100;
    client.submit(inter);
    Pump(host, client, 8);
    host.advance(level.durationSeconds);
    Pump(host, client, 8);
    Check(client.snapshot().phase == RoundPhase::Finished &&
          client.takePendingOutcome(outcome) && !client.takePendingOutcome(outcome),
          "本局的最后一条回执到结算时仍能读一次");

    // 客户端退出：主机断开
    client.leaveLevel();
    for (int i = 0; i < 60 && host.HasClient(); ++i) host.advance(0.016);
    Check(!host.HasClient(), "客户端退出后主机断开连接");
    Check(!client.IsConnected(), "客户端标记为已断开");
    Check(!client.PollStartLevel(mapId) && client.snapshot().phase == RoundPhase::Idle,
          "退出后清空本局快照和开局通知");
}
#endif

int main() {
    TestProtocol();
#if defined(_WIN32)
    TestLoopback();
#endif
    std::printf("\n===== 失败数: %d =====\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
