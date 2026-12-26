// =============================================================================
// PlayerManager.cpp  —— 玩家管理员的实现
// 负责人：A
//
// 这里干三件最核心的事：
//   1. 移动 + 碰撞（撞墙、撞工位、撞地图边界都过不去）
//   2. 算朝向（决定"正面那一格"是哪一格）
//   3. 算交互目标（正面/四邻里有没有工位）
// =============================================================================

#include "PlayerManager.h"

#include <cmath>

namespace overcooked {
namespace {

// 斜着走要乘以这个数（= 1 / √2 ≈ 0.7071）。
// 不乘的话，斜着走会比直着走快 1.41 倍，玩家会觉得"斜着跑特别快"，很怪。
constexpr float kDiagonalScale = 0.70710678f;

// 角色中心离格子中心最多允许多少像素。
// 用途：碰撞时判断"新位置那一格能不能站"。
// 这里没用到，留作以后做"卡边修正"时用，避免角色贴墙抖动。
// constexpr float kEdgeTolerance = 4.0f;

}  // namespace

// -----------------------------------------------------------------------------
// 一、开局 / 重开
// -----------------------------------------------------------------------------
bool PlayerManager::ResetPlayers(const MapDefinition* map, int playerCount) {
    if (map == nullptr || map->spawnPoints.empty()) {
        return false;  // 没有地图或没有出生点，什么都不改
    }
    if (playerCount <= 0) {
        return false;
    }
    if (playerCount > kMaxPlayerCount) {
        playerCount = kMaxPlayerCount;  // 超过上限就截断，不要崩
    }

    map_ = map;
    elapsedSeconds_ = 0.0;
    players_.clear();

    for (int i = 0; i < playerCount; ++i) {
        PlayerState state;
        state.player = static_cast<PlayerId>(i + 1);  // 玩家编号从 1 开始

        // 出生点不够时轮流用，保证每个人都有地方站
        const std::size_t spawnIndex = static_cast<std::size_t>(i) % map->spawnPoints.size();
        const GridPos spawn = map->spawnPoints[spawnIndex];

        state.cell = spawn;
        state.position.x = map->CellCenterPixelX(spawn.col);
        state.position.y = map->CellCenterPixelY(spawn.row);
        state.facing = Facing::kDown;
        state.heldItem = kNoItem;                     // 空手开局
        state.moveSpeed = 220.0f;                     // 像素/秒
        state.target = InteractionTarget();

        players_.push_back(state);
    }

    // 开局先把目标算一次，免得第一帧高亮是空的
    for (std::size_t i = 0; i < players_.size(); ++i) {
        RefreshTarget(players_[i]);
    }
    return true;
}

void PlayerManager::ClearAllHeldItems() {
    for (std::size_t i = 0; i < players_.size(); ++i) {
        players_[i].heldItem = kNoItem;
    }
}

// -----------------------------------------------------------------------------
// 二、每帧更新
// -----------------------------------------------------------------------------
void PlayerManager::Update(float dtSeconds, const std::vector<PlayerCommand>& commands) {
    if (map_ == nullptr || dtSeconds <= 0.0f) {
        return;  // 没地图或时间没走，直接不更新
    }

    // 先处理所有移动命令
    for (std::size_t i = 0; i < commands.size(); ++i) {
        UpdateOne(dtSeconds, commands[i]);
    }

    // 再统一重算目标。
    // 为什么移动完才统一算？因为要避免"边走边算"导致同一帧里目标忽有忽无。
    for (std::size_t i = 0; i < players_.size(); ++i) {
        RefreshTarget(players_[i]);
    }
}

void PlayerManager::UpdateOne(float dtSeconds, const PlayerCommand& command) {
    if (map_ == nullptr) {
        return;
    }
    PlayerState* state = FindState(command.player);
    if (state == nullptr) {
        return;  // 命令里的玩家不存在，忽略
    }
    MoveOne(*state, command.move, dtSeconds);
}

// -----------------------------------------------------------------------------
// 三、移动与碰撞
// -----------------------------------------------------------------------------
void PlayerManager::MoveOne(PlayerState& state, MoveDir dir, float dtSeconds) {
    if (map_ == nullptr || dir == MoveDir::kNone || dtSeconds <= 0.0f) {
        return;
    }

    int axisX = 0;
    int axisY = 0;
    MoveDirToAxis(dir, &axisX, &axisY);
    if (axisX == 0 && axisY == 0) {
        return;
    }

    // 斜着走要减速，保证斜向总速度不超过直向速度
    float dirX = static_cast<float>(axisX);
    float dirY = static_cast<float>(axisY);
    if (axisX != 0 && axisY != 0) {
        dirX *= kDiagonalScale;
        dirY *= kDiagonalScale;
    }

    const float step = state.moveSpeed * dtSeconds;

    // ★ 关键：X 和 Y 分开判、分开走。
    //   如果一起判，角色贴着墙斜着走时会整个被卡住（因为"斜着的目标格"是墙）。
    //   分开判的话，X 走不了但 Y 还能走，贴墙时会自然"滑"过去，手感才好。
    if (dirX != 0.0f) {
        const float nextX = state.position.x + dirX * step;
        const GridPos cellX = map_->CellFromPixel(nextX, state.position.y);
        if (IsCellWalkable(cellX.col, cellX.row)) {
            state.position.x = nextX;
        }
    }
    if (dirY != 0.0f) {
        const float nextY = state.position.y + dirY * step;
        const GridPos cellY = map_->CellFromPixel(state.position.x, nextY);
        if (IsCellWalkable(cellY.col, cellY.row)) {
            state.position.y = nextY;
        }
    }

    // 走完同步格子坐标
    state.cell = map_->CellFromPixel(state.position.x, state.position.y);

    // 更新朝向：斜着走时取"分量大的那个轴"，一样大就算上下。
    // 朝向只影响高亮优先看哪一格，不影响能不能操作。
    if (axisY > 0) {
        state.facing = Facing::kUp;
    } else if (axisY < 0) {
        state.facing = Facing::kDown;
    } else if (axisX > 0) {
        state.facing = Facing::kRight;
    } else if (axisX < 0) {
        state.facing = Facing::kLeft;
    }
}

// -----------------------------------------------------------------------------
// 四、算交互目标
// -----------------------------------------------------------------------------
void PlayerManager::RefreshTarget(PlayerState& state) {
    state.target = InteractionTarget();
    if (map_ == nullptr) {
        return;
    }

    // 先看"正面那一格"（朝向决定），这是玩家最直观的预期
    const GridPos offset = FacingOffset(state.facing);
    const GridPos front(state.cell.col + offset.col, state.cell.row + offset.row);
    // 会移动的工位按当前时间所在的那一格来找
    const StationPlacement* station = map_->FindStationAt(front, elapsedSeconds_);

    // 正面没有，再看另外三面。
    // 为什么允许四邻都算？因为严格限定"必须正对"的话，玩家要绕来绕去，
    // 手感很差。作业只要求"站得够近就能操作"，四邻都算更符合预期。
    if (station == nullptr) {
        const GridPos neighbors[4] = {
            GridPos(0, 1),   // 下
            GridPos(-1, 0),  // 左
            GridPos(0, -1),  // 上
            GridPos(1, 0),   // 右
        };
        for (int i = 0; i < 4; ++i) {
            const GridPos cell(state.cell.col + neighbors[i].col,
                               state.cell.row + neighbors[i].row);
            station = map_->FindStationAt(cell, elapsedSeconds_);
            if (station != nullptr) {
                break;
            }
        }
    }

    if (station != nullptr) {
        state.target.station = station->id;
        // 动态工位（小餐车）要用它此刻所在的格子，否则高亮和操作提示会留在原地
        state.target.cell = station->CellAt(elapsedSeconds_);
        state.target.inRange = true;  // 四邻之内，一定够得着
    }
}

// -----------------------------------------------------------------------------
// 五、读取
// -----------------------------------------------------------------------------
const PlayerState* PlayerManager::GetState(PlayerId player) const {
    return FindState(player);
}

ItemId PlayerManager::GetHeldItem(PlayerId player) const {
    const PlayerState* state = FindState(player);
    return (state == nullptr) ? kNoItem : state->heldItem;
}

InteractionTarget PlayerManager::GetTarget(PlayerId player) const {
    const PlayerState* state = FindState(player);
    return (state == nullptr) ? InteractionTarget() : state->target;
}

GridPos PlayerManager::StationCell(StationId station) const {
    if (map_ == nullptr) {
        return GridPos();
    }
    const StationPlacement* placement = map_->FindStationById(station);
    return (placement == nullptr) ? GridPos() : placement->cell;
}

// -----------------------------------------------------------------------------
// 六、手持槽
// -----------------------------------------------------------------------------
bool PlayerManager::SetHeldItem(PlayerId player, ItemId item) {
    PlayerState* state = FindState(player);
    if (state == nullptr) {
        return false;
    }

    // 清空手：任何时候都允许（B 清盘、C 交付后收走都要用它）
    if (item == kNoItem) {
        state->heldItem = kNoItem;
        return true;
    }

    // 手里已经有东西了，不能再拿第二件 —— 这是"一次只能拿一件"的保证
    if (state->heldItem != kNoItem && state->heldItem != item) {
        return false;
    }

    state->heldItem = item;
    return true;
}

// -----------------------------------------------------------------------------
// 七、交互资格
// -----------------------------------------------------------------------------
bool PlayerManager::IsInRange(PlayerId player, StationId station) const {
    if (map_ == nullptr || station == kNoStation) {
        return false;
    }
    const PlayerState* state = FindState(player);
    if (state == nullptr) {
        return false;
    }
    const StationPlacement* placement = map_->FindStationById(station);
    if (placement == nullptr) {
        return false;
    }

    // 上下左右各差一格（曼哈顿距离为 1）才算够得着。
    // 动态工位按它此刻所在的格子算，而不是地图上记录的初始格。
    const GridPos current = placement->CellAt(elapsedSeconds_);
    const int deltaCol = current.col - state->cell.col;
    const int deltaRow = current.row - state->cell.row;
    const int distance = std::abs(deltaCol) + std::abs(deltaRow);
    return distance == 1;
}

PlayerDenialReason PlayerManager::CanInteractWith(PlayerId player, StationId station) const {
    if (map_ == nullptr) {
        return PlayerDenialReason::kNoPlayer;
    }
    const PlayerState* state = FindState(player);
    if (state == nullptr) {
        return PlayerDenialReason::kNoPlayer;
    }
    if (station == kNoStation) {
        return PlayerDenialReason::kNoTarget;  // 面前什么都没有
    }
    if (map_->FindStationById(station) == nullptr) {
        return PlayerDenialReason::kNoTarget;  // 这个工位规划里不存在
    }
    if (!IsInRange(player, station)) {
        return PlayerDenialReason::kOutOfRange;  // 太远
    }
    return PlayerDenialReason::kNone;
}

// -----------------------------------------------------------------------------
// 八、内部工具
// -----------------------------------------------------------------------------
bool PlayerManager::IsCellWalkable(int col, int row) const {
    if (map_ == nullptr) {
        return false;
    }
    if (!map_->IsWalkable(col, row)) {
        return false;
    }
    // 动态工位：这一格现在有没有被它占着
    return map_->FindStationAt(GridPos(col, row), elapsedSeconds_) == nullptr;
}

PlayerState* PlayerManager::FindState(PlayerId player) {
    for (std::size_t i = 0; i < players_.size(); ++i) {
        if (players_[i].player == player) {
            return &players_[i];
        }
    }
    return nullptr;
}

const PlayerState* PlayerManager::FindState(PlayerId player) const {
    for (std::size_t i = 0; i < players_.size(); ++i) {
        if (players_[i].player == player) {
            return &players_[i];
        }
    }
    return nullptr;
}

}  // namespace overcooked
