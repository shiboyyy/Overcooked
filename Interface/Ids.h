#pragma once
// =============================================================================
// Ids.h  —— 全组共用的"编号"定义
// 负责人：A
//
// 【为什么必须有这个文件】
//   游戏里很多东西要互相指认，比如"1 号玩家手里拿着 7 号番茄"、
//   "7 号番茄在 3 号砧板上"。
//   如果每个人自己给东西编号，A 说的 7 号番茄和 B 说的 7 号番茄
//   可能根本不是同一个，就会出现"手里有一个番茄、砧板上又冒出一个"这种鬼 bug。
//   所以全组必须共用这一份定义，谁都不许另起一份。
//
// 【五条约定，改之前三个人要一起改】
//   1. 所有编号都是 32 位整数（std::int32_t），不用浮点数、不用字符串。
//   2. 编号 0 一律表示"没有"。
//        空手           = kNoItem     (0)
//        面前没有工位   = kNoStation  (0)
//        没有玩家/菜谱/订单 = 各自的 kNoXxx (0)
//      这样判断"有没有"只需要和 0 比，不需要额外的标志位。
//   3. 有效编号从 1 开始，不出现负数。
//   4. 每种编号的"作用范围"不一样，别搞混：
//        · 工位编号：在一张地图内唯一且固定，换一张图可以重复使用
//        · 物品编号：在一局游戏内唯一，重开一局会重新编号
//        · 玩家编号：一局内唯一，1 号永远是 1 号
//        · 地图编号 / 关卡编号：全局固定，直接写在代码里，不随机生成
//   5. using 只是给 int32_t 起个别名，编译器不会拦着你把 PlayerId
//      传给需要 ItemId 的参数（它们本质是同一种类型）。
//      防错靠命名和自觉，不要指望编译器帮你查。
// =============================================================================

#include <cstdint>

namespace overcooked {

// -----------------------------------------------------------------------------
// 一、编号类型
//     所有公共类型都放在 oc 命名空间里，避免和 cocos2d 的名字撞车。
//     使用的时候写 overcooked::PlayerId，或者在自己文件开头写 using namespace overcooked;
// -----------------------------------------------------------------------------
using PlayerId  = std::int32_t;  // 玩家：1 号玩家、2 号玩家
using MapId     = std::int32_t;  // 厨房地图：1 号图、2 号图
using LevelId   = std::int32_t;  // 关卡：关卡和地图是两回事，一个关卡会指定用哪张图
using StationId = std::int32_t;  // 工位：砧板、炉灶、出餐口……
using ItemId    = std::int32_t;  // 物品：一份番茄、一个盘子
using RecipeId  = std::int32_t;  // 菜谱：番茄汤、沙拉……
using OrderId   = std::int32_t;  // 订单：顾客要的那一单
using SessionId = std::int32_t;  // 一局游戏：从开局到结算算一局

// RoundId（对局编号）：C 的接口里用的是这个名字，指的就是同一件事——第几局。
// 这里用 using 起个别名，让两种写法都能用，C 的代码不用改。
using RoundId   = SessionId;

// -----------------------------------------------------------------------------
// 二、"没有"的统一表示（全部是 0）
// -----------------------------------------------------------------------------
constexpr PlayerId  kNoPlayer  = 0;  // 没有这个玩家
constexpr MapId     kNoMap     = 0;  // 没有这张地图
constexpr LevelId   kNoLevel   = 0;  // 没有这个关卡
constexpr StationId kNoStation = 0;  // 面前没有工位
constexpr ItemId    kNoItem    = 0;  // 空手（这是最重要的一个）
constexpr RecipeId  kNoRecipe  = 0;  // 不是任何菜
constexpr OrderId   kNoOrder   = 0;  // 不是任何订单
constexpr SessionId kNoSession = 0;  // 没有正在进行的一局
constexpr RoundId   kNoRound   = kNoSession;  // 同上，配合 RoundId 使用

// -----------------------------------------------------------------------------
// 三、编号的合法范围
//     超出这个范围，说明某处代码写错了（常见于数组越界、随机数写错）。
//     地图加载、开局初始化时可以拿这些数做个检查。
// -----------------------------------------------------------------------------
constexpr int        kMaxPlayerCount = 4;     // 最多 4 名玩家（基础版单人，选做双人）
constexpr MapId      kMinMapId       = 1;
constexpr MapId      kMaxMapId       = 99;    // 两张正式图足够，留足余量
constexpr LevelId    kMinLevelId     = 1;
constexpr LevelId    kMaxLevelId     = 99;
constexpr StationId  kMinStationId   = 1;
constexpr StationId  kMaxStationId   = 999;   // 一张地图内的工位数量上限
constexpr ItemId     kMinItemId      = 1;
constexpr ItemId     kMaxItemId      = 9999;  // 一局内的物品数量上限

// -----------------------------------------------------------------------------
// 四、判断"有没有"
//     因为所有编号类型本质都是 int32_t，写成 IsValid(PlayerId) 和
//     IsValid(ItemId) 两个函数会冲突（编译器认为它们是同一个参数类型），
//     所以这里用一次模板就够了。
// -----------------------------------------------------------------------------
template <typename IdType>
constexpr bool IsValidId(IdType id) {
    return id > 0;
}

}  // namespace overcooked
