#pragma once
// =============================================================================
// Station.h  —— 工位（砧板、炉灶、出餐口……）的类型定义
// 负责人：B        ← 注意：这个文件最终归 B，不是 A 的地盘
//
// 【为什么 A 先放了这一份占位】
//   A 的地图数据必须写清楚"这一格是哪种工位"。
//   如果地图里没有 StationKind 这个东西，MapDefinition.h 就编译不过，
//   A 连第一张测试图都交不出来。
//   所以 A 先写了最小的一份，让地图能编译、能跑起来。
//
// 【给 B 的话 —— 请务必看完】
//   1. 请直接在本文件里扩充（加 StationState、加工阶段、操作入口等），
//      不要另建新文件再定义一份 StationKind。
//   2. 一旦存在两份 StationKind，地图里写的 kStove 和工位里的 kStove
//      就是两个不同的东西，比较永远不相等，会变成极难查的 bug。
//   3. 下面的枚举值只是 A 按作业要求列的"建议清单"，B 按实际设计增删都行，
//      只要保持"一份定义"这个原则。改完记得同步 StationKindCount。
//   4. 作业要求至少有 3 类加工/装盘工位（切配、加热、装盘），
//      另有取料口和出餐口，这 5 个都在下面的清单里。
// =============================================================================

#include <cstdint>
#include "Ids.h"
#include "ItemTypes.h"

namespace overcooked {

// 工位类型
enum class StationKind : std::int32_t {
    kNone = 0,       // 没有工位（占位用，正常地图里不该出现在工位列表里）
    kCrate,          // 取料点：按一下拿到一份生食材
    kCuttingBoard,   // 砧板：切配
    kStove,          // 炉灶：加热（有进度条，久了会烧焦）
    kPlateStation,   // 装盘台：把食材放到盘子上
    kServingBin,     // 出餐口：把做好的盘子交出去
    kTrash,          // 垃圾桶：清理/丢弃烧焦的成品
    kCounter         // 普通台面
};

// 工位类型有几种。B 增删枚举时记得同步改这个数。
constexpr int kStationKindCount = 8;

// 工位类型 -> 给人看的名字
// 说明：这里暂时用英文，是为了避免不同电脑的源文件编码不一致导致文字乱码。
//       等 B 定下界面文字怎么存（写死在代码里 / 读资源文件），再统一改。
inline const char* StationKindName(StationKind kind) {
    switch (kind) {
        case StationKind::kNone:         return "--";
        case StationKind::kCrate:        return "Crate";
        case StationKind::kCuttingBoard: return "CuttingBoard";
        case StationKind::kStove:        return "Stove";
        case StationKind::kPlateStation: return "PlateStation";
        case StationKind::kServingBin:   return "ServingBin";
        case StationKind::kTrash:        return "Trash";
        case StationKind::kCounter:      return "Counter";
    }
    return "Unknown";
}

// 工位加工阶段
enum class StationProcessState {
    Idle,        // 未进行加工
    Processing,  // 正在加工
    Finished,    // 加工完成
    Burnt        // 已经烧焦
};

// 食材加工时间，单位为秒
constexpr float kChopDuration = 3.0f;
constexpr float kCookDuration = 5.0f;
constexpr float kBurnDuration = 10.0f;//从开始加热到烧焦的总时间

// 工位运行状态
struct StationState {
    // 工位编号
    StationId id = kNoStation;

    // 工位类型
    StationKind kind = StationKind::kNone;

    // 食材箱供应的食材种类
    IngredientKind supplyIngredient = IngredientKind::None;

    // 工位上当前存放的物品
    ItemId itemId = kNoItem;

    // 当前加工阶段
    StationProcessState processState = StationProcessState::Idle;

    // 已累计的加工时间
    float elapsedTime = 0.0f;

    // 判断工位是否存放物品
    bool IsEmpty() const
    {
        return itemId == kNoItem;
    }
};

}  // namespace overcooked
