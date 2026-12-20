// =============================================================================
// MapDefinition.cpp  —— 地图数据的实现
// 负责人：A
//
// 这个文件干两件事：
//   1. 用 ASCII 字符画出地图，再"翻译"成 MapDefinition 结构体
//   2. 提供按编号取地图的入口
//
// 【为什么用 ASCII 画地图】
//   如果直接手写"第 0 行是墙、第 1 行是地板……"几百个数字，一定会数错。
//   用字符画出来，一眼就能看出布局，改一格就改一个字符，几乎不可能错。
//
// 【图例】
//     #  墙            .  地板（能走）
//     B  砧板（切配）  S  炉灶（加热）
//     P  装盘台        V  出餐口
//     X  垃圾桶（清理/丢弃）
//     1  玩家 1 出生点 2  玩家 2 出生点
//
//  取料点（都是 kCrate 类型，靠字符区分出什么食材）：
//     c  面包胚  g  生菜  t  番茄  m  肉饼
//     C  取料点，但没配食材（保留给临时测试用；正式地图不该出现）
//
//   为什么不给每种食材造一个工位类型：四种取料点的行为完全一样，
//   只是出的食材不同，用同一个 kCrate + 一个食材字段就够了。
//
// 【注意】每一行的字符数必须完全一致（都是 cols 个），
//         否则这张图会错位。改动的时候数一数。
// =============================================================================

#include "MapDefinition.h"

#include <cstring>
#include <vector>

namespace overcooked {
namespace {

// -----------------------------------------------------------------------------
// 一号测试图：工位沿一条直线排开，最容易调试
// 16 列 x 9 行
// -----------------------------------------------------------------------------
const char* const kMapTest01Lines[] = {
    "################",
    "#..............#",
    "#..c..g..t..m..#",
    "#..............#",
    "#..B..S..P..V..#",
    "#..............#",
    "#..1........X..#",
    "#..............#",
    "################",
};
const int kMapTest01LineCount = 9;

// -----------------------------------------------------------------------------
// 二号图：工位分散摆放，和一号图有明显区别
// （作业要求至少 2 张原创地图，且两张图在工位布局上有可演示的差异）
// 16 列 x 9 行
// -----------------------------------------------------------------------------
const char* const kMapTest02Lines[] = {
    "################",
    "#..............#",
    "#.c..g..t..m...#",
    "#..B........P..#",
    "#..............#",
    "#..S........V..#",
    "#....1....2....#",
    "#.......X......#",
    "################",
};
const int kMapTest02LineCount = 9;

// -----------------------------------------------------------------------------
// 猜一个工位的朝向：看它上下左右哪一个方向是能走的地板，就朝那边。
// 为什么不写死"一律朝下"？因为朝上的工位画出来是倒的，很难看。
// -----------------------------------------------------------------------------
Facing GuessStationFacing(const std::vector<TileKind>& tiles,
                          int cols,
                          int rows,
                          GridPos cell) {
    // 检查顺序：下、上、左、右。哪个方向先能走就朝哪。
    const int offsetCol[4] = {0, 0, -1, 1};
    const int offsetRow[4] = {1, -1, 0, 0};
    const Facing directions[4] = {Facing::kDown, Facing::kUp, Facing::kLeft, Facing::kRight};

    for (int i = 0; i < 4; ++i) {
        const int col = cell.col + offsetCol[i];
        const int row = cell.row + offsetRow[i];
        if (col < 0 || col >= cols || row < 0 || row >= rows) {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(row * cols + col);
        if (tiles[index] == TileKind::kFloor) {
            return directions[i];
        }
    }
    return Facing::kDown;  // 四面都是墙（不该出现），给个默认值
}

// -----------------------------------------------------------------------------
// 把 ASCII 图翻译成 MapDefinition
// -----------------------------------------------------------------------------
MapDefinition BuildFromAscii(MapId id,
                             const char* name,
                             const char* const* lines,
                             int lineCount) {
    MapDefinition map;
    map.id = id;
    map.name = name;
    map.rows = lineCount;
    map.cols = (lineCount > 0) ? static_cast<int>(std::strlen(lines[0])) : 0;

    if (map.cols <= 0 || map.rows <= 0) {
        return map;  // 空图，直接返回
    }

    // 先全部填成地板，再按字符一个个改。
    map.tiles.assign(static_cast<std::size_t>(map.cols * map.rows), TileKind::kFloor);

    StationId nextStationId = kMinStationId;  // 工位编号从 1 开始，本图内唯一

    for (int row = 0; row < map.rows; ++row) {
        const int lineLength = static_cast<int>(std::strlen(lines[row]));
        for (int col = 0; col < map.cols; ++col) {
            if (col >= lineLength) {
                continue;  // 这一行比别的行短，剩下的格子保持地板，程序不会崩
            }

            const std::size_t index = static_cast<std::size_t>(row * map.cols + col);
            const char ch = lines[row][col];

            StationKind kind = StationKind::kNone;
            IngredientKind ingredient = IngredientKind::None;

            switch (ch) {
                case '#':
                    map.tiles[index] = TileKind::kWall;
                    continue;
                case '.':
                    continue;  // 已经是地板了
                case '1':
                    map.spawnPoints.push_back(GridPos(col, row));
                    continue;
                case '2':
                    map.spawnPoints.push_back(GridPos(col, row));
                    continue;
                // 取料点：四个字符共用 kCrate 类型，靠 providesIngredient 区分食材
                case 'C': kind = StationKind::kCrate;        break;
                case 'c': kind = StationKind::kCrate;        ingredient = IngredientKind::Bun;     break;
                case 'g': kind = StationKind::kCrate;        ingredient = IngredientKind::Lettuce; break;
                case 't': kind = StationKind::kCrate;        ingredient = IngredientKind::Tomato;  break;
                case 'm': kind = StationKind::kCrate;        ingredient = IngredientKind::Patty;   break;
                case 'B': kind = StationKind::kCuttingBoard; break;
                case 'S': kind = StationKind::kStove;        break;
                case 'P': kind = StationKind::kPlateStation; break;
                case 'V': kind = StationKind::kServingBin;   break;
                case 'X': kind = StationKind::kTrash;        break;
                default:  continue;  // 不认识的字符直接忽略
            }

            StationPlacement placement;
            placement.id = nextStationId;
            placement.kind = kind;
            placement.cell = GridPos(col, row);
            placement.providesIngredient = ingredient;
            map.stations.push_back(placement);

            ++nextStationId;
        }
    }

    // 第二遍再算朝向。必须等墙和地板都填完，否则算不准。
    for (std::size_t i = 0; i < map.stations.size(); ++i) {
        map.stations[i].facing =
            GuessStationFacing(map.tiles, map.cols, map.rows, map.stations[i].cell);
    }

    return map;
}

// -----------------------------------------------------------------------------
// 所有地图，第一次用到的时候才构建（只构建一次，之后一直复用）
// 以后要加新地图，就在这里再 push_back 一个，并在上面的图例里加符号。
// -----------------------------------------------------------------------------
const std::vector<MapDefinition>& AllMaps() {
    static const std::vector<MapDefinition> kMaps = []() {
        std::vector<MapDefinition> maps;
        maps.push_back(BuildFromAscii(1, "TestKitchen01", kMapTest01Lines, kMapTest01LineCount));
        maps.push_back(BuildFromAscii(2, "TestKitchen02", kMapTest02Lines, kMapTest02LineCount));
        return maps;
    }();
    return kMaps;
}

}  // namespace

// -----------------------------------------------------------------------------
// 对外接口
// -----------------------------------------------------------------------------

const MapDefinition* GetMapDefinition(MapId id) {
    const std::vector<MapDefinition>& maps = AllMaps();
    for (std::size_t i = 0; i < maps.size(); ++i) {
        if (maps[i].id == id) {
            return &maps[i];
        }
    }
    return nullptr;  // 没有这张图。调用方必须判空！
}

std::vector<MapId> ListMapIds() {
    std::vector<MapId> ids;
    const std::vector<MapDefinition>& maps = AllMaps();
    for (std::size_t i = 0; i < maps.size(); ++i) {
        ids.push_back(maps[i].id);
    }
    return ids;
}

}  // namespace overcooked
