# =============================================================================
# lan_smoke_test.ps1 —— 局域网联机双窗口冒烟测试（自动点菜单 + 自动按方向键）
#
# 用法（先编译好 Debug 版，然后任意 PowerShell 里执行）：
#   powershell -ExecutionPolicy Bypass -File tools\lan_smoke_test.ps1
#
# 它做这些事：
#   1. 开两个游戏窗口：左边当主机，右边当客户端
#   2. 主机点 LAN Multiplayer -> Host a game；客户端点 LAN Multiplayer -> Join a game -> Connect
#   3. 主机在选关界面点第一关 Training Kitchen，两边进入厨房
#   4. 客户端按住方向键右，再按回车交互（2 号玩家）
#   5. 每一步都截图，存到 %TEMP%\overcooked_lan_smoke\ 里，人眼看一眼就知道联机通没通
#
# 注意：脚本会先关掉已经在运行的 Overcooked.exe，免得抢窗口。
# 坐标说明：下面的点击坐标是游戏"设计坐标"（960x640，原点左下、y 向上），
#           脚本会自己换算成屏幕坐标，所以窗口放在哪、多大都没关系。
# =============================================================================
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class LanCtl {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdcBlt, uint nFlags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hWnd, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hWnd, ref POINT p);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hWnd, int x, int y, int w, int h, bool repaint);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);
  public struct RECT { public int Left, Top, Right, Bottom; }
  public struct POINT { public int X, Y; }
}
"@

$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root "win32-build\bin\Overcooked\Debug\Overcooked.exe"
if (-not (Test-Path $exe)) {
  Write-Host "找不到游戏程序：$exe"
  Write-Host "请先按 README 的步骤编译 Debug 版。"
  exit 1
}
$work = Split-Path $exe -Parent
$outDir = Join-Path $env:TEMP "overcooked_lan_smoke"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

Get-Process Overcooked -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500

function LaunchWindow([int]$x, [int]$y, [int]$w, [int]$h) {
  $p = Start-Process -FilePath $exe -WorkingDirectory $work -PassThru
  Start-Sleep -Seconds 5
  $p.Refresh()
  $hwnd = $p.MainWindowHandle
  [LanCtl]::MoveWindow($hwnd, $x, $y, $w, $h, $true) | Out-Null
  Start-Sleep -Milliseconds 800
  return @{ proc = $p; hwnd = $hwnd }
}

function Shot($win, $name) {
  $wr = New-Object LanCtl+RECT
  [LanCtl]::GetWindowRect($win.hwnd, [ref]$wr) | Out-Null
  $w = [int]($wr.Right - $wr.Left) * 2
  $hgt = [int]($wr.Bottom - $wr.Top) * 2
  $bmp = New-Object System.Drawing.Bitmap $w, $hgt
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $hdc = $g.GetHdc()
  [LanCtl]::PrintWindow($win.hwnd, $hdc, 2) | Out-Null
  $g.ReleaseHdc($hdc)
  $small = New-Object System.Drawing.Bitmap 960, ([int]($hgt * 960 / $w))
  $g2 = [System.Drawing.Graphics]::FromImage($small)
  $g2.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $g2.DrawImage($bmp, 0, 0, $small.Width, $small.Height)
  $path = Join-Path $outDir $name
  $small.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose(); $g2.Dispose(); $bmp.Dispose(); $small.Dispose()
  Write-Host "截图: $path"
}

function ClickDesign($win, [double]$dx, [double]$dy) {
  # 先把窗口切到前台：不在前台的窗口，第一次点击会被系统拿去激活窗口，游戏收不到
  [LanCtl]::SetForegroundWindow($win.hwnd) | Out-Null
  Start-Sleep -Milliseconds 120
  $cr = New-Object LanCtl+RECT
  [LanCtl]::GetClientRect($win.hwnd, [ref]$cr) | Out-Null
  $cw = [double]($cr.Right - $cr.Left)
  $ch = [double]($cr.Bottom - $cr.Top)
  $scale = [Math]::Min($cw / 960.0, $ch / 640.0)
  $xoff = ($cw - 960.0 * $scale) / 2
  $yoff = ($ch - 640.0 * $scale) / 2
  $origin = New-Object LanCtl+POINT
  $origin.X = 0; $origin.Y = 0
  [LanCtl]::ClientToScreen($win.hwnd, [ref]$origin) | Out-Null
  $sx = [int]($origin.X + $xoff + $dx * $scale)
  $sy = [int]($origin.Y + $ch - ($yoff + $dy * $scale))
  [LanCtl]::SetCursorPos($sx, $sy) | Out-Null
  Start-Sleep -Milliseconds 150
  [LanCtl]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 80
  [LanCtl]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 900
}

function HoldKey($win, [int]$vk, [int]$scan, [int]$ms, [bool]$extended) {
  $ext = 0
  if ($extended) { $ext = 1 -shl 24 }
  $lpDown = [IntPtr]((($scan -band 0xFF) -shl 16) -bor $ext -bor 1)
  $lpUp = [IntPtr]((($scan -band 0xFF) -shl 16) -bor $ext -bor 1 -bor (1 -shl 30) -bor ([Int64]1 -shl 31))
  [LanCtl]::PostMessage($win.hwnd, 0x0100, [IntPtr]$vk, $lpDown) | Out-Null
  Start-Sleep -Milliseconds $ms
  [LanCtl]::PostMessage($win.hwnd, 0x0101, [IntPtr]$vk, $lpUp) | Out-Null
  Start-Sleep -Milliseconds 300
}

# 两个窗口：主机在左（0,0 起 700x450），客户端在右（720,0 起 700x450）
$hostWin = LaunchWindow 0 0 700 450
$clientWin = LaunchWindow 720 0 700 450

# 主菜单 -> LAN Multiplayer -> Host a game
ClickDesign $hostWin 480 256
ClickDesign $hostWin 480 358
Shot $hostWin "1_host_lobby.png"

# 主菜单 -> LAN Multiplayer -> Join a game -> Connect（默认填好 127.0.0.1，同机测试用）
ClickDesign $clientWin 480 256
ClickDesign $clientWin 480 282
Shot $clientWin "2_client_join_screen.png"
ClickDesign $clientWin 480 240
Shot $clientWin "3_client_lobby.png"

# 主机此时已经看到选关界面：点第一张卡片 Training Kitchen
Start-Sleep -Seconds 1
Shot $hostWin "4_host_level_select.png"
ClickDesign $hostWin 259 372
Start-Sleep -Seconds 2
Shot $hostWin "5_host_kitchen_before.png"
Shot $clientWin "6_client_kitchen_before.png"

# 客户端按住方向键右 0.7 秒：2 号玩家往右走一格
HoldKey $clientWin 0x27 0x4D 700 $true
Start-Sleep -Milliseconds 500
Shot $hostWin "7_host_kitchen_after_move.png"
Shot $clientWin "8_client_kitchen_after_move.png"

# 客户端按回车交互：空手时应该显示 "Your hands are empty"
HoldKey $clientWin 0x0D 0x1C 100 $false
Start-Sleep -Milliseconds 500
Shot $clientWin "9_client_after_interact.png"

$hostWin.proc.Kill()
$clientWin.proc.Kill()
Write-Host "联机冒烟测试结束，截图目录：$outDir"
