#pragma once
// =============================================================================
// NetProtocol.h —— 局域网联机的消息格式与序列化
//
// 【联机怎么分工】
//   主机（Host）负责真正跑游戏：它就是一份普通的本地对局，只是多了一个 2 号玩家，
//   这个 2 号玩家的操作来自网络。
//   客户端（Client）自己不跑游戏规则，只做两件事：
//     1. 把本机的按键（2 号玩家）发给主机
//     2. 把主机发回来的"对局快照"画出来
//   这样两边看到的一定是同一个世界，不会出现"你这边菜熟了、我这边还没熟"。
//
// 【一条消息长什么样】
//   网络层在每条消息前面加 4 字节长度和 1 字节类型，本文件只管"类型 + 内容"。
//   所有数字都按大端序（高位在前）写，浮点用 IEEE-754 原始位模式。
// =============================================================================

#include <cstdint>
#include <vector>

#include "GameSnapshot.h"
#include "OrderTypes.h"
#include "PlayerTypes.h"

namespace overcooked {
namespace net {

constexpr std::uint16_t kProtocolVersion = 2;
// 27015 常被苹果手机助手类软件占用，这里换一个不常用的端口
constexpr unsigned short kDefaultPort = 27420;

// 消息类型
enum class MessageType : std::uint8_t {
    kHello = 1,           // 客户端 -> 主机：报到（协议版本）
    kStartLevel = 2,      // 主机 -> 客户端：开局了（关卡、地图、玩家数）
    kInput = 3,           // 客户端 -> 主机：2 号玩家的操作
    kSnapshot = 4,        // 主机 -> 客户端：这一帧的对局快照
    kOutcome = 5,         // 主机 -> 客户端：一次操作的结果（成功/失败/加分）
    kPauseRequest = 6,    // 客户端 -> 主机：请暂停
    kResumeRequest = 7,   // 客户端 -> 主机：请继续
    kRestartRequest = 8,  // 客户端 -> 主机：请重开
    kLeave = 9,           // 客户端 -> 主机：我退出
    kBye = 10,            // 主机 -> 客户端：对局结束/主机离开
};

// 开局消息的内容
struct StartLevelInfo {
    LevelId levelId = kNoLevel;
    MapId mapId = kNoMap;
    int playerCount = 2;
};

// 下面几个函数把结构体写成字节流 / 从字节流读回来。
// Decode 失败（长度不对、数据坏了）时返回 false，out 保持原样。
std::vector<std::uint8_t> EncodeStartLevel(const StartLevelInfo& info);
bool DecodeStartLevel(const std::uint8_t* data, std::size_t size, StartLevelInfo& out);

std::vector<std::uint8_t> EncodeSnapshot(const GameSnapshot& state);
bool DecodeSnapshot(const std::uint8_t* data, std::size_t size, GameSnapshot& out);

// 版本 2 把局号放进输入消息。解析成功时同时写出指令和局号。
std::vector<std::uint8_t> EncodeCommand(const PlayerCommand& command, RoundId roundId);
bool DecodeCommand(const std::uint8_t* data, std::size_t size, PlayerCommand& out, RoundId& roundId);

std::vector<std::uint8_t> EncodeOutcome(const CommandOutcome& outcome);
bool DecodeOutcome(const std::uint8_t* data, std::size_t size, CommandOutcome& out);

}  // namespace net
}  // namespace overcooked
