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
//     O  烤箱（烤面包胚）  P  装盘台
//     V  出餐口        X  垃圾桶（清理/丢弃）
//     =  普通台面（空着能放餐盘 / 食材，也可以把餐盘放在这里再往上装食材）
//     1  玩家 1 出生点 2  玩家 2 出生点
//
//  取料点（都是 kCrate 类型，靠字符区分出什么食材）：
//     c  面包胚  g  生菜  t  番茄  m  肉饼  z  芝士
//     C  取料点，但没配食材（保留给临时测试用；正式地图不该出现）
//
//  动态工位（会移动的普通台面，像一辆来回推的小餐车）：
//     M  小餐车的第一个位置   n  小餐车的第二个位置（两个字符配成一对）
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
    "#..1.......2X..#",
    "#.=..=..=......#",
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
    "#.=..=..X..=...#",
    "################",
};
const int kMapTest02LineCount = 9;

// -----------------------------------------------------------------------------
// 三号图：烤箱厨房。多了烤箱 O 和芝士箱 z，中间还有一辆来回移动的小餐车 M/n。
// 18 列 x 10 行
// -----------------------------------------------------------------------------
const char* const kMapTest03Lines[] = {
    "##################",
    "#................#",
    "#..c..g..t..m..z.#",
    "#................#",
    "#..B..S..O..P..V.#",
    "#....M..n........#",
    "#..1.......2.....#",
    "#................#",
    "#..=..=..X..=....#",
    "##################",
};
const int kMapTest03LineCount = 10;

// -----------------------------------------------------------------------------
// 四号图：大厨房。两条加工线（两个砧板、两个炉灶），加一台烤箱和一辆小餐车。
// 18 列 x 10 行
// -----------------------------------------------------------------------------
const char* const kMapTest04Lines[] = {
    "##################",
    "#.c..g..t..m..z..#",
    "#................#",
    "#..B..S..O..P..V.#",
    "#................#",
    "#..B..S..P.......#",
    "#....M..n........#",
    "#..1.........2...#",
    "#..=..=.X..=.....#",
    "##################",
};
const int kMapTest04LineCount = 10;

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
    int lastMovingIndex = -1;                 // 还没配对到终点的小餐车（'M'）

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
            bool moving = false;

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
                case 'z': kind = StationKind::kCrate;        ingredient = IngredientKind::Cheese;  break;
                case 'B': kind = StationKind::kCuttingBoard; break;
                case 'S': kind = StationKind::kStove;        break;
                case 'O': kind = StationKind::kOven;         break;
                case 'P': kind = StationKind::kPlateStation; break;
                case 'V': kind = StationKind::kServingBin;   break;
                case 'X': kind = StationKind::kTrash;        break;
                case '=': kind = StationKind::kCounter;      break;  // 静止的普通台面
                case 'M': kind = StationKind::kCounter;      moving = true; break;
                case 'n':
                {
                    // 小餐车的第二个位置：把最近一个还没配对的 M 的巡逻点设在这里
                    if (lastMovingIndex >= 0) {
                        map.stations[static_cast<std::size_t>(lastMovingIndex)].patrolCell =
                            GridPos(col, row);
                        lastMovingIndex = -1;
                    }
                    continue;
                }
                default:  continue;  // 不认识的字符直接忽略
            }

            StationPlacement placement;
            placement.id = nextStationId;
            placement.kind = kind;
            placement.cell = GridPos(col, row);
            placement.providesIngredient = ingredient;
            placement.moves = moving;
            map.stations.push_back(placement);

            if (moving) {
                lastMovingIndex = static_cast<int>(map.stations.size()) - 1;
            }

            ++nextStationId;
        }
    }

    // 第二遍再算朝向。必须等墙和地板都填完，否则算不准。
    // 动态工位要同时避开起点和巡逻点两个格子，免得把朝向算到另一头去。
    for (std::size_t i = 0; i < map.stations.size(); ++i) {
        StationPlacement& station = map.stations[i];
        station.facing =
            GuessStationFacing(map.tiles, map.cols, map.rows, station.cell);
        if (station.moves && station.patrolCell == station.cell) {
            station.moves = false;  // 没配到终点（漏写 n）就当作普通台面
        }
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
        maps.push_back(BuildFromAscii(3, "OvenKitchen", kMapTest03Lines, kMapTest03LineCount));
        maps.push_back(BuildFromAscii(4, "GrandKitchen", kMapTest04Lines, kMapTest04LineCount));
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
