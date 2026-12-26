#pragma once
// =============================================================================
// MapDefinition.h  —— 厨房地图的"说明书"
// 负责人：A
//
// 一张地图要回答四个问题：
//   1. 多大？（cols 列 x rows 行）
//   2. 哪些格子能走、哪些是墙？
//   3. 哪里有工位？是哪种工位、朝哪边？
//   4. 玩家从哪里出生？
//
// -----------------------------------------------------------------------------
// 【坐标规则 —— 这条要写进项目文档，答辩会问】
//
//   · 格子坐标用 (col, row)，左上角是 (0, 0)
//   · col 往右增加，row 往下增加（跟看屏幕的习惯一致）
//   · 地形数据按"行优先"存在一个一维数组里：
//         第 row 行第 col 列 = tiles[row * cols + col]
//     为什么要存成一维而不是二维？一维省内存、复制快，
//     而且换行顺序不会写错（二维数组的 [行][列] 顺序很容易搞反）。
//   · 每格边长 kTileSize 像素
//   · 格子中心换成屏幕像素（cocos2d 的原点在左下角，Y 轴朝上）：
//         pixelX = (col + 0.5) * kTileSize
//         pixelY = (rows - row - 0.5) * kTileSize
//     注意 row 必须翻转，因为格子坐标 row 往下增、屏幕 Y 往上增，
//     不翻转的话整张地图会上下颠倒。
//
// -----------------------------------------------------------------------------
// 【工位算什么】
//   工位占据的那一格是障碍物，角色走不进去，只能站在相邻格子上操作它。
//   判定交互时，按"角色面朝方向的相邻格子"去找工位（见 PlayerTypes.h）。
// =============================================================================

#include <cmath>
#include <string>
#include <vector>

#include "Ids.h"
#include "ItemTypes.h"  // B 提供 IngredientKind：取料点要说明自己出哪种食材
#include "Station.h"

namespace overcooked {

// -----------------------------------------------------------------------------
// 一、基本几何类型
//     （放在本文件里，是因为 PlayerTypes.h 会 include 本文件，两边都能用）
// -----------------------------------------------------------------------------

// 地面上的某一格
struct GridPos {
    int col = 0;
    int row = 0;

    GridPos() = default;
    GridPos(int c, int r) : col(c), row(r) {}
};

// 判断是不是同一格。C++ 不会自动给结构体生成 ==，要自己写。
inline bool operator==(const GridPos& a, const GridPos& b) {
    return a.col == b.col && a.row == b.row;
}
inline bool operator!=(const GridPos& a, const GridPos& b) {
    return !(a == b);
}

// 朝向：只有 4 个方向
// 为什么不是 8 个？因为交互判定是"我正面那一格是哪个工位"，
// 斜着的格子不算相邻。所以角色可以斜着走，但"面朝"只有上下左右。
enum class Facing : std::int32_t {
    kDown = 0,  // 朝下，相邻格是 (col, row + 1)
    kLeft,      // 朝左，相邻格是 (col - 1, row)
    kUp,        // 朝上，相邻格是 (col, row - 1)
    kRight,     // 朝右，相邻格是 (col + 1, row)
};

// 朝向 -> 相对自己脚下那一格的偏移量
inline GridPos FacingOffset(Facing facing) {
    switch (facing) {
        case Facing::kUp:    return GridPos(0, -1);
        case Facing::kDown:  return GridPos(0, 1);
        case Facing::kLeft:  return GridPos(-1, 0);
        case Facing::kRight: return GridPos(1, 0);
    }
    return GridPos(0, 0);
}

// -----------------------------------------------------------------------------
// 二、地形
// -----------------------------------------------------------------------------
enum class TileKind : std::int32_t {
    kFloor = 0,  // 地板，能走
    kWall  = 1,  // 墙，走不过去
};

// 每格多少像素。改这个数整张地图一起缩放。
constexpr float kTileSize = 64.0f;

// -----------------------------------------------------------------------------
// 三、地图上摆的一个工位
// -----------------------------------------------------------------------------
struct StationPlacement {
    StationId id = kNoStation;                // 在本图内唯一，重开一局也不变
    StationKind kind = StationKind::kNone;    // 哪种工位（这个类型由 B 定义）
    GridPos cell;                             // 占在哪一格
    Facing facing = Facing::kDown;            // 正面朝哪边（主要用于画图）

    // ---- 取料点的食材配置 ----
    // 为什么加这个字段：
    //   一张图需要好几种食材（面包胚、生菜、番茄、肉饼）。
    //   如果给每种食材都新造一个工位类型（kCrateBun、kCrateLettuce……），
    //   工位类型会越加越多，而 B 处理"从取料点拿东西"的逻辑是完全一样的，
    //   只是出的食材不同。所以保留统一的 kCrate，用这个字段说明它出什么。
    //
    // 怎么用（给 B）：玩家从取料点拿东西时，读这个字段，
    //   调 ItemManager::CreateIngredient(取料点.providesIngredient) 生成物品。
    //
    // 其他工位填 IngredientKind::None（默认值），表示这个字段对它没有意义。
    IngredientKind providesIngredient = IngredientKind::None;

    // 这个工位是不是取料点
    bool IsCrate() const { return kind == StationKind::kCrate; }

    // 取料点有没有配置食材；不是取料点或没配置都返回 false。
    // 地图加载完可以拿它检查一遍：取料点必须配置，否则玩家站上去拿不到东西。
    bool ProvidesIngredient() const {
        return IsCrate() && providesIngredient != IngredientKind::None;
    }

    // ---- 动态工位（会移动的工位）----
    // 大部分工位固定不动。moves = true 的工位会在 cell 和 patrolCell 两格之间
    // 来回移动：前半个周期在 cell，后半个周期在 patrolCell（一个来回共 movePeriod 秒）。
    // 移动前后工位编号不变，放在上面的物品和加工进度跟着编号走。
    // 位置完全由"本局已进行的秒数"算出来，所以本地、主机、联机客户端算出的位置一致。
    bool moves = false;
    GridPos patrolCell;          // 第二个位置（moves 为 true 时有效）
    float movePeriod = 8.0f;     // 一个来回的秒数

    // 第 elapsedSeconds 秒时这个工位在哪一格
    GridPos CellAt(double elapsedSeconds) const {
        if (!moves || movePeriod <= 0.0f) {
            return cell;
        }
        double phase = std::fmod(elapsedSeconds, static_cast<double>(movePeriod));
        if (phase < 0.0) {
            phase += static_cast<double>(movePeriod);
        }
        return (phase < static_cast<double>(movePeriod) * 0.5) ? cell : patrolCell;
    }

    // 说明：朝向目前只影响画面表现。交互判定按"上下左右四邻"算，
    //       不做严格朝向限制——否则玩家会被迫绕来绕去，手感很差。
    //       如果以后想改成严格朝向，只要在 KitchenScene 的判定里加一个
    //       facing 比较就行，其他模块不用动。
};

// -----------------------------------------------------------------------------
// 四、一张完整的地图
// -----------------------------------------------------------------------------
struct MapDefinition {
    MapId id = kNoMap;
    std::string name;

    int cols = 0;  // 宽（多少列）
    int rows = 0;  // 高（多少行）

    // 地形数据。长度必须正好是 cols * rows，否则下面所有查询都会错位。
    std::vector<TileKind> tiles;

    // 本图所有的工位
    std::vector<StationPlacement> stations;

    // 出生点。单人只取第 0 个；双人按玩家编号顺序取（选做才用得上）。
    std::vector<GridPos> spawnPoints;

    // ------- 只读查询（不改地图状态，任何模块都可以调用）-------

    bool IsInside(int col, int row) const {
        return col >= 0 && col < cols && row >= 0 && row < rows;
    }

    TileKind TileAt(int col, int row) const {
        if (!IsInside(col, row)) {
            return TileKind::kWall;  // 越界当成墙，防止角色走出地图
        }
        return tiles[static_cast<std::size_t>(row * cols + col)];
    }

    // 找这一格上的工位。没有就返回 nullptr。
    const StationPlacement* FindStationAt(GridPos cell) const {
        for (const StationPlacement& station : stations) {
            if (station.cell == cell) {
                return &station;
            }
        }
        return nullptr;
    }

    // 找第 elapsedSeconds 秒时占着这一格的工位（动态工位按当时的位置算）。
    const StationPlacement* FindStationAt(GridPos cell, double elapsedSeconds) const {
        for (const StationPlacement& station : stations) {
            if (station.CellAt(elapsedSeconds) == cell) {
                return &station;
            }
        }
        return nullptr;
    }

    // 按工位编号找。没有就返回 nullptr。
    const StationPlacement* FindStationById(StationId id) const {
        for (const StationPlacement& station : stations) {
            if (station.id == id) {
                return &station;
            }
        }
        return nullptr;
    }

    // 找出所有取料点。给 B 初始化用：开局时按这张表知道每个取料点出什么食材。
    std::vector<const StationPlacement*> FindCrates() const {
        std::vector<const StationPlacement*> crates;
        for (const StationPlacement& station : stations) {
            if (station.kind == StationKind::kCrate) {
                crates.push_back(&station);
            }
        }
        return crates;
    }

    // 检查取料点是否都配置了食材。返回 false 表示有取料点会拿不出东西。
    bool AllCratesConfigured() const {
        for (const StationPlacement& station : stations) {
            if (station.kind == StationKind::kCrate &&
                station.providesIngredient == IngredientKind::None) {
                return false;
            }
        }
        return true;
    }

    // 这一格能不能站人：地图内 + 是地板 + 上面没有工位
    bool IsWalkable(int col, int row) const {
        if (!IsInside(col, row)) {
            return false;
        }
        if (TileAt(col, row) != TileKind::kFloor) {
            return false;
        }
        return FindStationAt(GridPos(col, row)) == nullptr;
    }

    // 同上，但动态工位按第 elapsedSeconds 秒时的位置判断
    bool IsWalkable(int col, int row, double elapsedSeconds) const {
        if (!IsInside(col, row)) {
            return false;
        }
        if (TileAt(col, row) != TileKind::kFloor) {
            return false;
        }
        return FindStationAt(GridPos(col, row), elapsedSeconds) == nullptr;
    }

    // ------- 格子 <-> 像素 换算（规则见文件开头的注释）-------

    float CellCenterPixelX(int col) const {
        return (static_cast<float>(col) + 0.5f) * kTileSize;
    }

    float CellCenterPixelY(int row) const {
        return (static_cast<float>(rows - row) - 0.5f) * kTileSize;
    }

    // 反向换算：像素坐标 -> 在哪一格
    // 角色是连续移动的，位置落在两格之间，用它求出"脚下是哪一格"。
    GridPos CellFromPixel(float pixelX, float pixelY) const {
        // 用 std::floor 而不是直接强转 int：负数强转会向 0 截断，
        // 例如 -0.5 会变成 0，于是屏幕外一点点的位置被误判成"第 0 格"，
        // 角色就能钻出地图了。floor(-0.5) = -1，越界能被正确识别。
        const int col = static_cast<int>(std::floor(pixelX / kTileSize));
        const int row = rows - 1 - static_cast<int>(std::floor(pixelY / kTileSize));
        return GridPos(col, row);
    }
};

// -----------------------------------------------------------------------------
// 五、按编号读取地图
//     找不到返回 nullptr，调用方一定要判空（别直接解引用，会崩）。
// -----------------------------------------------------------------------------
const MapDefinition* GetMapDefinition(MapId id);

// 目前有哪些地图。C 做关卡选择界面时用它列出所有可玩地图。
std::vector<MapId> ListMapIds();

}  // namespace overcooked
