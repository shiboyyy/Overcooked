# =============================================================================
# package_release.ps1 —— 打一个“拷给别人就能玩”的发布包
#
# 用法（在任意 PowerShell 里，仓库根目录或别处都行）：
#   powershell -ExecutionPolicy Bypass -File tools\package_release.ps1
#   powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 -SkipBuild   # 不重新编译，只打包
#
# 它做四件事：
#   1. 编译 Release 版 Overcooked.exe（Release 版只用系统自带的运行库，别人电脑才跑得起来；
#      Debug 版依赖调试版运行库，别人电脑上没有，会打不开）
#   2. 把 Release 能跑起来真正需要的文件拼进 dist\胡闹厨房-Windows版\ ：
#        Overcooked.exe、glew32.dll、zlib1.dll、Resources\（图片等）、
#        MSVCP140.dll、VCRUNTIME140.dll（VC++ 运行库，微软允许随程序一起发）
#      其他 DLL（OpenAL32、libcurl、uv 等）游戏根本不会加载，就不带了
#   3. 写一份《使用说明.txt》放在包里
#   4. 压缩成 dist\胡闹厨房-Windows版.zip
#
# 打包完可以直接把 zip 发给别人：对方解压后双击 Overcooked.exe 就能玩。
# =============================================================================
param(
  [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

$root = Split-Path $PSScriptRoot -Parent
$build = Join-Path $root "win32-build"
$releaseDir = Join-Path $build "bin\Overcooked\Release"
$distRoot = Join-Path $root "dist"
$distName = "胡闹厨房-Windows版"
$distDir = Join-Path $distRoot $distName
$zipPath = Join-Path $distRoot ($distName + ".zip")

# 1) 找 cmake
if (-not $SkipBuild) {
  $cmake = "D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
  if (-not (Test-Path $cmake)) {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { $cmake = $cmd.Source } else { throw "找不到 cmake，请先装 CMake 或把 -SkipBuild 打开" }
  }
  Write-Host "正在编译 Release 版……"
  & $cmake --build $build --config Release --target Overcooked --parallel 8
  if ($LASTEXITCODE -ne 0) { throw "Release 编译失败，看上面的报错" }
}

$exe = Join-Path $releaseDir "Overcooked.exe"
if (-not (Test-Path $exe)) { throw "找不到 $exe，先编译 Release 版" }

# 2) 拼发布目录
if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
Copy-Item $exe $distDir
foreach ($dll in @("glew32.dll", "zlib1.dll")) {
  Copy-Item (Join-Path $releaseDir $dll) (Join-Path $distDir $dll)
}
Copy-Item (Join-Path $releaseDir "Resources") (Join-Path $distDir "Resources") -Recurse

# VC 运行库（x86 版）：从 Visual Studio 的 Redist 目录里拿，跟 exe 放一起就能用
$redist = Get-ChildItem "D:\VisualStudio\VC\Redist\MSVC\*\x86\Microsoft.VC*.CRT" -Directory -ErrorAction SilentlyContinue |
  Sort-Object FullName -Descending | Select-Object -First 1
if ($redist) {
  foreach ($dll in @("msvcp140.dll", "vcruntime140.dll")) {
    $src = Join-Path $redist.FullName $dll
    if (Test-Path $src) { Copy-Item $src $distDir } else { Write-Host "警告：Redist 里没有 $dll" }
  }
} else {
  Write-Host "警告：没找到 VC Redist 目录，包里将不带 MSVCP140.dll / VCRUNTIME140.dll（对方电脑需要装过 VC++ 2015-2022 运行库）"
}

# 3) 使用说明
$readme = @"
胡闹厨房（Overcooked）Windows 版 —— 玩之前看这里
=====================================================

【怎么玩】
1. 先把整个压缩包"解压"出来（右键压缩包 -> 全部解压缩），不要在压缩包里直接双击。
2. 打开解压后的文件夹，双击 Overcooked.exe 就能玩。
   注意：Overcooked.exe 必须和 Resources 文件夹、几个 .dll 在同一个文件夹里，不要只把 exe 拖走。

【系统要求】
- Windows 10 或 Windows 11（64 位系统也能跑，这是 32 位程序）
- 能玩普通 3D 小游戏的电脑就行（需要 OpenGL 2.0 的显卡驱动）

【第一次打开被拦住了怎么办】
- 弹出蓝色的"Windows 已保护你的电脑"：点"更多信息" -> "仍要运行"。
- 杀毒软件报未知程序：选"允许运行 / 添加信任"。（这个小程序没有买数字签名，第一次打开难免会被问一下。）
- 如果提示缺少 MSVCP140.dll 或 VCRUNTIME140.dll：说明文件没解压全，把整个压缩包重新完整解压一次。

【操作】
- 1 号玩家（蓝色厨师）：W A S D 移动，空格 交互（拿 / 放 / 切 / 装盘 / 出餐）
- 2 号玩家（橙色厨师，同屏双人时）：方向键移动，回车 交互
- 右下角"暂停"按钮：继续游戏 / 重新开始本局 / 选择关卡
- 按 WASD 没反应？先把输入法切成英文（按一下 Shift 或 Win+空格），再点一下游戏窗口。

【怎么玩（一句话）】
在倒计时结束前，从食材箱拿食材 -> 加工（切菜台切、炉灶煎、烤箱烤）-> 装盘台装盘 -> 拿到出餐口交给订单，攒够目标分就赢。
右侧列表是订单：菜名、分数、剩余时间、需要的食材。30 秒内连着交单有连击加分（+5 / +10 / +15 / +20）。
装盘台的空盘拿不完；端着盘子可以直接去炉灶 / 切菜台 / 食材箱把东西装进盘子。

【两个人一起玩】
- 同一台电脑双人：主菜单"开始游戏" -> 选关界面点"双人同屏" -> 点一张关卡卡片。
- 两台电脑联机（同一个 Wi-Fi / 局域网）：
    主机：主菜单"局域网联机" -> "创建房间（你是 1 号玩家）"，把屏幕上的 IP 地址告诉对方（端口 27420）；
    对方：主菜单"局域网联机" -> "加入房间（你是 2 号玩家）"，输入主机的 IP，按回车或点"连接"；
    然后主机点一张关卡卡片，两边一起进厨房。主机 WASD+空格，对方方向键+回车。
    第一次联机时 Windows 防火墙会弹窗，点"允许访问"。
    同一台电脑测试：开两个游戏窗口，一个创建房间，另一个直接点"连接"（默认 127.0.0.1 就是本机）。

【4 个关卡】
1. 新手厨房（150 秒，目标 40 分）：基础汉堡、生菜汉堡、番茄汉堡
2. 晚餐高峰（240 秒，目标 70 分）：多了豪华汉堡
3. 烤箱特辑（210 秒，目标 80 分）：烤箱 + 芝士 + 3 道新菜 + 会动的小餐车
4. 豪华盛宴（300 秒，目标 120 分）：大厨房，两条流水线

【素材来源】
- 界面 / 工位小图标来自 Twemoji（CC-BY 4.0）；界面贴图和部分食物图是本项目用脚本原创生成的。
- 本项目为课程作业，仅供学习交流。
"@
[System.IO.File]::WriteAllText((Join-Path $distDir "使用说明.txt"), $readme, (New-Object System.Text.UTF8Encoding($true)))

# 4) 压缩（Compress-Archive 会把中文文件名按 UTF-8 写进 zip，Windows 自带解压认）
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
Compress-Archive -Path $distDir -DestinationPath $zipPath -Force

$size = [math]::Round((Get-Item $zipPath).Length / 1MB, 1)
Write-Host ""
Write-Host "打包好了："
Write-Host ("  文件夹：" + $distDir)
Write-Host ("  压缩包：" + $zipPath + "  (" + $size + " MB)")
Write-Host "把这个压缩包发给别人，对方解压后双击 Overcooked.exe 就能玩。"
