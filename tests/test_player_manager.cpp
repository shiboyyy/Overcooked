#include <cstdio>
#include <set>
#include <vector>
#include "PlayerManager.h"

using namespace overcooked;

int failures = 0;
void Check(bool cond, const char* what) {
    std::printf("%s  %s\n", cond ? "[PASS]" : "[FAIL]", what);
    if (!cond) ++failures;
}

// 模拟按住某个方向走 duration 秒（每帧 1/60 秒）
void Walk(PlayerManager& pm, MoveDir dir, float seconds) {
    const float dt = 1.0f / 60.0f;
    int frames = static_cast<int>(seconds / dt);
    for (int i = 0; i < frames; ++i) {
        PlayerCommand cmd;
        cmd.player = 1;
        cmd.move = dir;
        pm.Update(dt, std::vector<PlayerCommand>(1, cmd));
    }
}

int main() {
    const MapDefinition* map = GetMapDefinition(1);
    Check(map != nullptr, "地图 1 存在");

    PlayerManager pm;
    Check(pm.ResetPlayers(map, 1), "ResetPlayers 成功");
    const PlayerState* st = pm.GetState(1);
    Check(st != nullptr, "拿到玩家 1 的状态");
    std::printf("     出生格 = (%d,%d)，位置 = (%.1f, %.1f)\n",
                st->cell.col, st->cell.row, st->position.x, st->position.y);
    Check(st->cell.col == 3 && st->cell.row == 6, "出生在 (3,6)");
    Check(st->heldItem == kNoItem, "开局空手");

    // ---- 移动 ----
    float x0 = st->position.x;
    Walk(pm, MoveDir::kRight, 0.5f);
    st = pm.GetState(1);
    std::printf("     向右 0.5 秒后 x: %.1f -> %.1f，格 = (%d,%d)\n",
                x0, st->position.x, st->cell.col, st->cell.row);
    Check(st->position.x > x0, "向右走位置变大");
    Check(st->facing == Facing::kRight, "朝向变成右");

    // ---- 撞墙：一路向左冲 3 秒，应该停在墙前 ----
    Walk(pm, MoveDir::kLeft, 3.0f);
    st = pm.GetState(1);
    std::printf("     向左冲 3 秒后格 = (%d,%d)，x = %.1f\n",
                st->cell.col, st->cell.row, st->position.x);
    Check(st->cell.col >= 1, "没穿进左墙（col >= 1）");
    Check(st->position.x > 0.0f, "x 没跑到地图外");

    // ---- 撞地图边界：一路向上冲 3 秒 ----
    Walk(pm, MoveDir::kUp, 3.0f);
    st = pm.GetState(1);
    std::printf("     向上冲 3 秒后格 = (%d,%d)\n", st->cell.col, st->cell.row);
    Check(st->cell.row >= 1, "没穿过上边界");

    // ---- 交互目标 ----
    pm.ResetPlayers(map, 1);
    st = pm.GetState(1);
    std::printf("     重置后格 = (%d,%d)，目标工位 = %d\n",
                st->cell.col, st->cell.row, static_cast<int>(st->target.station));
    // 出生 (3,4)，工位 1 在 (3,2)，隔两格，够不着
    Check(!pm.IsInRange(1, 1), "出生点够不到工位 1");

    // 往上走到 (3,3)，工位 1 就在正上方一格
    Walk(pm, MoveDir::kUp, 0.5f);
    st = pm.GetState(1);
    std::printf("     上移后格 = (%d,%d)，目标 = %d，inRange = %d\n",
                st->cell.col, st->cell.row,
                static_cast<int>(st->target.station), st->target.inRange ? 1 : 0);
    Check(pm.IsInRange(1, 5), "走到 (3,5) 后够得到砧板（工位 5）");
    Check(st->target.station == 5, "目标自动指向砧板（工位 5）");
    Check(pm.CanInteractWith(1, 5) == PlayerDenialReason::kNone, "CanInteractWith 返回可以操作");
    Check(pm.CanInteractWith(1, 8) == PlayerDenialReason::kOutOfRange, "远处的出餐口（工位 8）返回太远");
    Check(pm.CanInteractWith(1, 999) == PlayerDenialReason::kNoTarget, "不存在的工位返回没有目标");

    // ---- 手持槽：一次只能一件 ----
    Check(pm.GetHeldItem(1) == kNoItem, "一开始空手");
    Check(pm.SetHeldItem(1, 7) == true, "拿起物品 7 成功");
    Check(pm.GetHeldItem(1) == 7, "手里现在是 7");
    Check(pm.SetHeldItem(1, 8) == false, "拿第二件（物品 8）被拒绝");
    Check(pm.GetHeldItem(1) == 7, "拒绝后手里还是 7");
    Check(pm.SetHeldItem(1, kNoItem) == true, "清空手成功");
    Check(pm.GetHeldItem(1) == kNoItem, "现在空手");
    Check(pm.SetHeldItem(99, 1) == false, "给不存在的玩家设置手持被拒绝");

    // ---- 第二张地图 ----
    const MapDefinition* map2 = GetMapDefinition(2);
    Check(map2 != nullptr, "地图 2 存在");
    Check(pm.ResetPlayers(map2, 1), "切换到地图 2 成功");
    st = pm.GetState(1);
    std::printf("     地图2 出生格 = (%d,%d)\n", st->cell.col, st->cell.row);
    Check(st->cell.col == 5 && st->cell.row == 6, "地图2 出生在 (5,6)");

    // ---- 双人 ----
    Check(pm.ResetPlayers(map2, 2), "双人开局成功");
    Check(pm.PlayerCount() == 2, "有 2 名玩家");
    const PlayerState* p2 = pm.GetState(2);
    Check(p2 != nullptr, "拿到玩家 2");
    std::printf("     玩家2 出生格 = (%d,%d)\n", p2 ? p2->cell.col : -1, p2 ? p2->cell.row : -1);
    Check(p2 != nullptr && p2->cell.col == 10 && p2->cell.row == 6, "玩家2 出生在 (10,6)");

    // ---- 异常输入 ----
    Check(pm.ResetPlayers(nullptr, 1) == false, "传空地图被拒绝");
    PlayerManager empty;
    Check(empty.GetState(1) == nullptr, "没初始化时查玩家返回空指针");
    Check(empty.SetHeldItem(1, 5) == false, "没初始化时设置手持被拒绝");

    // ---- 取料点的食材配置（B 提出的需求）----
    std::printf("\n-- 取料点食材配置 --\n");
    for (MapId mid = 1; mid <= 2; ++mid) {
        const MapDefinition* m = GetMapDefinition(mid);
        std::vector<const StationPlacement*> crates = m->FindCrates();
        std::printf("     地图 %d 有 %d 个取料点\n", mid, static_cast<int>(crates.size()));
        Check(crates.size() == 4, "每张图有 4 个取料点");
        Check(m->AllCratesConfigured(), "所有取料点都配了食材");

        std::set<int> kinds;
        for (std::size_t i = 0; i < crates.size(); ++i) {
            kinds.insert(static_cast<int>(crates[i]->providesIngredient));
            std::printf("       工位%d 格(%2d,%d) 食材=%d\n", crates[i]->id,
                        crates[i]->cell.col, crates[i]->cell.row,
                        static_cast<int>(crates[i]->providesIngredient));
        }
        Check(kinds.size() == 4, "四种食材各不相同");
        Check(kinds.count(static_cast<int>(IngredientKind::None)) == 0,
              "没有取料点漏配食材");

        for (std::size_t i = 0; i < crates.size(); ++i) {
            Check(crates[i]->kind == StationKind::kCrate, "取料点类型统一是 kCrate");
            Check(crates[i]->IsCrate(), "IsCrate() 判断正确");
            Check(crates[i]->ProvidesIngredient(), "ProvidesIngredient() 判断正确");
        }
    }

    // 非取料工位不该有食材配置
    const MapDefinition* m1 = GetMapDefinition(1);
    for (std::size_t i = 0; i < m1->stations.size(); ++i) {
        const StationPlacement& st2 = m1->stations[i];
        if (st2.kind != StationKind::kCrate) {
            Check(st2.providesIngredient == IngredientKind::None, "非取料工位没有食材配置");
            Check(!st2.IsCrate(), "非取料点 IsCrate() 为假");
        }
    }

    // 取料点旁边必须有能站的格子，否则玩家拿不到东西
    const std::vector<const StationPlacement*> crates1 = m1->FindCrates();
    for (std::size_t i = 0; i < crates1.size(); ++i) {
        const GridPos c = crates1[i]->cell;
        const bool reachable = m1->IsWalkable(c.col, c.row + 1) ||
                               m1->IsWalkable(c.col, c.row - 1) ||
                               m1->IsWalkable(c.col - 1, c.row) ||
                               m1->IsWalkable(c.col + 1, c.row);
        Check(reachable, "取料点旁边有能站的格子");
    }

    std::printf("\n===== 失败数: %d =====\n", failures);
    return failures == 0 ? 0 : 1;
}
