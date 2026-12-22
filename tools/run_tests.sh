#!/usr/bin/env bash
# 用 g++ 编译并运行全部单元测试（不依赖引擎，也不用开窗口）
# 用法：在仓库根目录执行  bash tools/run_tests.sh
# 一共 13 套：player_manager / item_manager / recipe / station / gameplay /
#            kitchen_flow / single_cook / food_delivery / recovery / duo /
#            enhancement / level_editor / net
set -e
cd "$(dirname "$0")/.."
GXX="D:/MinGW/mingw64/bin/g++.exe"
[ -x "$GXX" ] || GXX=g++
FLAGS="-std=c++17 -I tests/stub -I Interface -I Classes -I Classes/Required"
CORE="Classes/PlayerManager.cpp Classes/MapDefinition.cpp Classes/ItemManager.cpp Classes/Recipe.cpp Classes/StationManager.cpp Classes/Required/LevelConfig.cpp Classes/Required/OrderSystem.cpp Classes/Required/Kitchen.cpp Classes/Required/GameSession.cpp Classes/FoodPresentation.cpp"

run_one() {
  local name="$1"; shift
  local out="/tmp/oc_test_$name.exe"
  rm -f "$out"
  if ! $GXX $FLAGS "$@" -o "$out" 2> "/tmp/oc_err_$name.txt"; then
    echo "❌ $name 编译失败"; head -12 "/tmp/oc_err_$name.txt"; return 1
  fi
  local log
  local rc=0
  log=$("$out" 2>&1) || rc=$?
  local summary
  summary=$(echo "$log" | tail -4 | tr '\n' ' ')
  if [ $rc -eq 0 ]; then echo "✅ $name  $summary"; else echo "❌ $name 运行失败: $summary"; echo "$log" | tail -15; return "$rc"; fi
}

run_one player_manager tests/test_player_manager.cpp Classes/PlayerManager.cpp Classes/MapDefinition.cpp
run_one item_manager   tests/ItemManagerTest.cpp Classes/ItemManager.cpp
run_one recipe         tests/RecipeTest.cpp Classes/Recipe.cpp Classes/ItemManager.cpp
run_one station        tests/StationManagerTest.cpp Classes/StationManager.cpp Classes/ItemManager.cpp Classes/MapDefinition.cpp Classes/Recipe.cpp
run_one gameplay       tests/test_gameplay.cpp $CORE
run_one kitchen_flow   tests/test_kitchen_flow.cpp $CORE
run_one single_cook    tests/SinglePlayerCookingTest.cpp $CORE
run_one food_delivery  tests/FoodDeliveryTest.cpp $CORE
run_one recovery       tests/CookingRecoveryTest.cpp $CORE
run_one duo            tests/DuoSessionTest.cpp $CORE
run_one enhancement    tests/EnhancementTest.cpp $CORE
run_one level_editor  tests/LevelEditorTest.cpp $CORE Classes/Required/LevelFile.cpp
run_one net            tests/NetTest.cpp $CORE Classes/NetProtocol.cpp Classes/NetSocket.cpp Classes/NetSession.cpp -lws2_32
