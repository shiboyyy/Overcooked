#pragma once

/**
 * 文件名称：Station.h
 * 负责人：B
 * 文件功能：定义游戏中的工位类型、加工阶段及运行状态，
 * 包括食材箱、切菜台、炉灶、装盘台、出餐口、
 * 垃圾桶和普通台面，为地图管理、工位管理及
 * 游戏界面提供统一的工位数据类型。
 */

#include <cstdint>
#include "Ids.h"
#include "ItemTypes.h"

namespace overcooked 
{

    // 工位类型
    enum class StationKind : std::int32_t
    {
        kNone = 0,       // 无工位，占位使用
        kCrate,          // 食材箱
        kCuttingBoard,   // 切菜台
        kStove,          // 炉灶
        kPlateStation,   // 装盘台
        kServingBin,     // 出餐口
        kTrash,          // 垃圾桶
        kCounter         // 普通台面
    };

    // 工位枚举值总数，包含kNone
    constexpr int kStationKindCount = 8;

    // 获取工位类型对应的英文名称
    inline const char* StationKindName(StationKind kind)
    {
        switch (kind)
        {
            case StationKind::kNone:
                return "--";

            case StationKind::kCrate:
                return "Crate";

            case StationKind::kCuttingBoard:
                return "CuttingBoard";

            case StationKind::kStove:
                return "Stove";

            case StationKind::kPlateStation:
                return "PlateStation";

            case StationKind::kServingBin:
                return "ServingBin";

            case StationKind::kTrash:
                return "Trash";

            case StationKind::kCounter:
                return "Counter";

            default:
                return "Unknown";
        }
    }

    // 工位加工阶段
    enum class StationProcessState 
    {
        Idle,           // 未进行加工
        Processing,     // 正在加工
        Finished,       // 加工完成
        Burnt           // 已经烧焦
    };

  
    // 食材加工时间常量
    static const float kChopTime;
    static const float kCookTime;
    static const float kBurnTime;

    // 工位运行状态
    struct StationState
    {
        // 工位编号
        StationId id = kNoStation;

        // 工位类型
        StationKind kind = StationKind::kNone;

        // 食材箱供应的食材种类
        IngredientKind supplyIngredient = IngredientKind::None;

        // 工位上当前存放的物品编号
        ItemId itemId = kNoItem;

        // 当前加工阶段
        StationProcessState processState = StationProcessState::Idle;

        // 已累计的加工时间，单位为秒
        float elapsedTime = 0.0f;

        // 判断工位是否为空
        bool IsEmpty() const
        {
            return itemId == kNoItem;
        }
    };

} // namespace overcooked