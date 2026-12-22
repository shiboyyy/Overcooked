# -*- coding: utf-8 -*-
"""用 Pillow 画出游戏界面需要的原创 UI 素材（背景、按钮、卡片、地砖、工位底座等）。

所有图形都只由本脚本里的几何绘制 + 渐变计算得到，不包含任何受版权保护的第三方美术资源。
怎么跑（在仓库根目录）：
    pip install pillow numpy
    python tools/make_ui_assets.py
脚本会写出 Resources/ui/ 下的 PNG。想换配色，改下面的色表重新跑一遍即可。

9 宫格素材（给 cocos2d::ui::Scale9Sprite 用）的尺寸与拉伸边距（capInsets，像素）：
    card.png / card_paper.png      64x64   边距 16
    btn_*.png                      64x64   边距 18
    dialog.png                     96x96   边距 30
    pill.png                       64x32   边距 16
"""
import math
import os
import random

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Resources", "ui")
os.makedirs(OUT, exist_ok=True)


# ----------------------------------------------------------------------------
# 小工具
# ----------------------------------------------------------------------------
def save(img, name, scale=1):
    if scale != 1:
        img = img.resize((img.width // scale, img.height // scale), Image.LANCZOS)
    img.save(os.path.join(OUT, name + ".png"))
    print("写出 %-22s %s" % (name + ".png", img.size))


def vgrad(w, h, top, bottom):
    """竖直方向的线性渐变（RGBA）。top / bottom 为 4 元组。"""
    t = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
    top = np.array(top, dtype=np.float32)
    bottom = np.array(bottom, dtype=np.float32)
    col = top[None, :] * (1.0 - t) + bottom[None, :] * t  # h x 4
    arr = np.repeat(col[:, None, :], w, axis=1)
    return Image.fromarray(np.clip(arr + 0.5, 0, 255).astype(np.uint8), "RGBA")


def new_layer(size):
    return Image.new("RGBA", size, (0, 0, 0, 0))


def panel(w, h, radius, border, border_col, top_col, bottom_col, inner=None, S=4):
    """圆角面板：外圈描边色 + 内部竖直渐变 + 可选内高光线。返回超采样后的图。"""
    W, H = w * S, h * S
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = radius * S
    d.rounded_rectangle((0, 0, W - 1, H - 1), radius=r, fill=border_col)
    b = border * S
    mask = Image.new("L", (W, H), 0)
    ImageDraw.Draw(mask).rounded_rectangle((b, b, W - 1 - b, H - 1 - b), radius=max(r - b, 0), fill=255)
    img.paste(vgrad(W, H, top_col, bottom_col), (0, 0), mask)
    if inner is not None:
        col, inset, width = inner
        ov = new_layer((W, H))
        od = ImageDraw.Draw(ov)
        i = b + inset * S
        od.rounded_rectangle((i, i, W - 1 - i, H - 1 - i), radius=max(r - i, 0), outline=col, width=width * S)
        # 只保留上半圈当作顶部高光
        arr = np.array(ov)
        arr[H // 2:, :, 3] = 0
        img.alpha_composite(Image.fromarray(arr, "RGBA"))
    return img


def clip_alpha(layer, mask):
    layer.putalpha(ImageChops.multiply(layer.getchannel("A"), mask))
    return layer


# ----------------------------------------------------------------------------
# 1. 全屏背景
# ----------------------------------------------------------------------------
def make_background(name, top, bottom, glow, blobs, pattern=5.0, vignette=0.42):
    w, h = 960, 640
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = (yy / (h - 1))[..., None]
    arr = np.array(top, np.float32) * (1 - t) + np.array(bottom, np.float32) * t

    gx, gy, gr, gcol, ga = glow
    d2 = ((xx - gx) ** 2 + (yy - gy) ** 2) / (gr * gr)
    a = (np.exp(-d2 * 1.5) * ga)[..., None]
    arr = arr * (1 - a) + np.array(gcol, np.float32) * a
    for (bx, by, br, bcol, ba) in blobs:
        d2 = ((xx - bx) ** 2 + (yy - by) ** 2) / (br * br)
        a = (np.clip(1 - d2, 0, 1) ** 2 * ba)[..., None]
        arr = arr * (1 - a) + np.array(bcol, np.float32) * a

    # 很淡的斜条纹
    stripe = (np.sin((xx * 0.55 + yy) * 0.09) * 0.5 + 0.5) ** 2
    arr = arr + stripe[..., None] * 5.0

    # 细小圆点纹理
    cell = 40.0
    px = (xx % cell) - cell / 2
    py = (yy % cell) - cell / 2
    dot = np.clip(1.0 - np.sqrt(px * px + py * py) / 2.4, 0, 1)[..., None]
    arr = arr + dot * pattern

    # 暗角
    dv = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2) / 1.41421356
    v = np.clip((dv - 0.40) / 0.60, 0, 1) ** 1.6
    arr = arr * (1 - vignette * v[..., None])
    arr = np.clip(arr + 0.5, 0, 255).astype(np.uint8)
    img = Image.fromarray(arr, "RGB").convert("RGBA")
    save(img, name)
    return img


bg_menu = make_background(
    "bg_menu",
    top=(20, 46, 72),
    bottom=(8, 18, 32),
    glow=(480, 150, 400, (255, 170, 84), 0.34),
    blobs=[(90, 560, 300, (40, 170, 170), 0.22), (880, 480, 260, (120, 80, 200), 0.16)],
)

bg_select = make_background(
    "bg_select",
    top=(14, 34, 56),
    bottom=(6, 14, 26),
    glow=(480, 40, 420, (90, 190, 220), 0.22),
    blobs=[(100, 90, 280, (255, 150, 70), 0.14), (860, 560, 300, (60, 190, 170), 0.14)],
    pattern=4.0,
    vignette=0.36,
)
# 选关页顶部标题带：稍微压暗 + 底部一条发光细线
band = bg_select.copy()
ov = new_layer(band.size)
od = ImageDraw.Draw(ov)
od.rectangle((0, 0, 960, 106), fill=(6, 14, 26, 90))
od.rectangle((0, 106, 960, 108), fill=(96, 216, 204, 110))
od.rectangle((0, 108, 960, 112), fill=(96, 216, 204, 30))
band.alpha_composite(ov)
band.save(os.path.join(OUT, "bg_select.png"))


# ----------------------------------------------------------------------------
# 2. 9 宫格素材
# ----------------------------------------------------------------------------
CARD = panel(64, 64, 11, 2, (92, 138, 180, 235), (42, 66, 96, 240), (24, 40, 60, 240),
             inner=((255, 255, 255, 34), 3, 1))
save(CARD, "card", 4)

PAPER = panel(64, 64, 11, 2, (154, 100, 44, 255), (255, 247, 226, 255), (243, 224, 186, 255),
              inner=((255, 255, 255, 150), 3, 1))
save(PAPER, "card_paper", 4)

DIALOG = panel(96, 96, 22, 3, (232, 180, 88, 255), (42, 68, 100, 252), (22, 36, 58, 252),
               inner=((255, 255, 255, 40), 5, 1), S=4)
save(DIALOG, "dialog", 4)

PILL = panel(64, 32, 15, 1, (255, 255, 255, 50), (12, 22, 36, 205), (8, 14, 24, 205))
save(PILL, "pill", 4)


def button(name, border_col, top_col, bottom_col, S=4):
    img = panel(64, 64, 14, 2, border_col, top_col, bottom_col, inner=((255, 255, 255, 60), 3, 1), S=S)
    # 底部一点压暗，做出“厚度”
    ov = new_layer(img.size)
    od = ImageDraw.Draw(ov)
    W, H = img.size
    od.rounded_rectangle((2 * S, H - 14 * S, W - 1 - 2 * S, H - 1 - 2 * S), radius=12 * S, fill=(0, 0, 0, 46))
    arr = np.array(ov)
    arr[: H - 16 * S, :, 3] = 0
    img.alpha_composite(Image.fromarray(arr, "RGBA"))
    save(img, name, S)


button("btn_orange", (112, 52, 10, 255), (255, 196, 84, 255), (240, 126, 26, 255))
button("btn_orange_pressed", (92, 40, 6, 255), (216, 124, 36, 255), (180, 88, 18, 255))
button("btn_teal", (8, 70, 68, 255), (78, 216, 192, 255), (26, 148, 134, 255))
button("btn_teal_pressed", (6, 54, 52, 255), (38, 158, 142, 255), (18, 112, 102, 255))
button("btn_slate", (12, 22, 36, 255), (72, 100, 134, 255), (36, 54, 80, 255))
button("btn_slate_pressed", (8, 16, 26, 255), (42, 60, 86, 255), (24, 38, 56, 255))


# 选关页的整张关卡卡片（400x112），正常态 / 高亮态
def level_card(name, top_col, bottom_col, border_col, glow_col=None):
    w, h, S = 400, 112, 4
    img = panel(w, h, 18, 2, border_col, top_col, bottom_col, inner=((255, 255, 255, 34), 4, 1), S=S)
    if glow_col is not None:
        # 顶部一条暖色亮边 + 左侧一个小圆点装饰
        ov = new_layer(img.size)
        od = ImageDraw.Draw(ov)
        od.rounded_rectangle((3 * S, 3 * S, w * S - 1 - 3 * S, 26 * S), radius=15 * S, fill=glow_col)
        arr = np.array(ov)
        arr[30 * S:, :, 3] = 0
        grad = np.linspace(1.0, 0.0, arr.shape[0], dtype=np.float32)[:, None]
        arr[..., 3] = (arr[..., 3] * np.clip((30 * S - np.arange(arr.shape[0])[:, None]) / (27.0 * S), 0, 1)).astype(np.uint8)
        img.alpha_composite(Image.fromarray(arr, "RGBA"))
    save(img, name, S)


level_card("card_level", (34, 56, 84, 245), (20, 34, 54, 245), (84, 128, 170, 235))
level_card("card_level_hl", (58, 86, 112, 250), (28, 46, 70, 250), (255, 190, 84, 255), glow_col=(255, 170, 70, 70))


# ----------------------------------------------------------------------------
# 3. 地砖 / 墙砖（64x64，正好一格）
# ----------------------------------------------------------------------------
def tile_floor(name, top_col, bottom_col, grout_col, seed, S=4):
    W = 64 * S
    img = Image.new("RGBA", (W, W), grout_col)
    m = 2 * S
    mask = Image.new("L", (W, W), 0)
    ImageDraw.Draw(mask).rounded_rectangle((m, m, W - 1 - m, W - 1 - m), radius=6 * S, fill=255)
    img.paste(vgrad(W, W, top_col, bottom_col), (0, 0), mask)

    ov = new_layer((W, W))
    od = ImageDraw.Draw(ov)
    od.line((9 * S, m + 2 * S, W - 9 * S, m + 2 * S), fill=(255, 255, 255, 90), width=S)
    od.line((m + 3 * S, 10 * S, m + 3 * S, W - 10 * S), fill=(255, 255, 255, 50), width=S)
    rng = random.Random(seed)
    for _ in range(12):
        x = rng.randint(10 * S, (64 - 10) * S)
        y = rng.randint(10 * S, (64 - 10) * S)
        r = rng.randint(1, 2) * S
        if rng.random() < 0.5:
            col = (255, 255, 255, rng.randint(16, 34))
        else:
            col = (120, 98, 66, rng.randint(10, 24))
        od.ellipse((x - r, y - r, x + r, y + r), fill=col)
    img.alpha_composite(clip_alpha(ov, mask))
    save(img, name, S)


tile_floor("tile_floor_a", (246, 238, 218, 255), (222, 210, 184, 255), (150, 134, 108, 255), seed=11)
tile_floor("tile_floor_b", (232, 220, 196, 255), (206, 192, 164, 255), (138, 122, 98, 255), seed=29)


def tile_wall(name, S=4):
    W = 64 * S
    img = Image.new("RGBA", (W, W), (24, 30, 44, 255))
    bricks = [
        (0, 0, 30, 30), (34, 0, 64, 30),
        (0, 34, 14, 64), (18, 34, 46, 64), (50, 34, 64, 64),
    ]
    for (x0, y0, x1, y1) in bricks:
        mask = Image.new("L", (W, W), 0)
        ImageDraw.Draw(mask).rounded_rectangle((x0 * S, y0 * S, x1 * S - 1, y1 * S - 1), radius=3 * S, fill=255)
        brick = vgrad(W, W, (84, 98, 126, 255), (54, 66, 92, 255))
        img.paste(brick, (0, 0), mask)
        ov = new_layer((W, W))
        od = ImageDraw.Draw(ov)
        od.line(((x0 + 3) * S, (y0 + 2) * S, (x1 - 3) * S, (y0 + 2) * S), fill=(255, 255, 255, 60), width=S)
        img.alpha_composite(clip_alpha(ov, mask))
    save(img, name, S)


tile_wall("tile_wall")


# ----------------------------------------------------------------------------
# 4. 工位底座（60x60，放在一格中央）
# ----------------------------------------------------------------------------
def station_base(name, top_col, bottom_col, border_col, deco=None, S=6):
    W = 60 * S
    img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = 13 * S
    d.rounded_rectangle((0, 0, W - 1, W - 1), radius=r, fill=border_col)
    b = 2 * S
    mask = Image.new("L", (W, W), 0)
    ImageDraw.Draw(mask).rounded_rectangle((b, b, W - 1 - b, W - 1 - b), radius=r - b, fill=255)
    img.paste(vgrad(W, W, top_col, bottom_col), (0, 0), mask)

    ov = new_layer((W, W))
    od = ImageDraw.Draw(ov)
    ins = b + 3 * S
    od.rounded_rectangle((ins, ins, W - 1 - ins, W - 1 - ins), radius=max(r - ins, 0),
                         outline=(255, 255, 255, 50), width=S)
    # 底部压暗
    od.rounded_rectangle((ins, W - 1 - ins - 9 * S, W - 1 - ins, W - 1 - ins), radius=8 * S, fill=(0, 0, 0, 34))
    if deco is not None:
        deco(od, S, W)
    img.alpha_composite(clip_alpha(ov, mask))
    save(img, name, S)


def deco_lines(ys, col, width=1):
    def fn(od, S, W):
        for y in ys:
            od.line((12 * S, y * S, (60 - 12) * S, y * S), fill=col, width=width * S)
    return fn


def deco_crate(od, S, W):
    od.line((11 * S, 20 * S, 49 * S, 20 * S), fill=(70, 42, 16, 120), width=S)
    od.line((11 * S, 40 * S, 49 * S, 40 * S), fill=(70, 42, 16, 120), width=S)
    od.rectangle((9 * S, 8 * S, 13 * S, 52 * S), fill=(70, 42, 16, 70))
    od.rectangle((47 * S, 8 * S, 51 * S, 52 * S), fill=(70, 42, 16, 70))


def deco_cutting(od, S, W):
    for x in (17, 28, 39, 46):
        od.line((x * S, 10 * S, (x + 3) * S, 50 * S), fill=(120, 78, 30, 40), width=S)


def deco_stove(od, S, W):
    for cx in (17, 43):
        od.ellipse(((cx - 10) * S, 34 * S, (cx + 10) * S, 54 * S), fill=(26, 24, 30, 170))
        od.ellipse(((cx - 7) * S, 38 * S, (cx + 7) * S, 50 * S), outline=(255, 128, 40, 180), width=S)


def deco_oven(od, S, W):
    od.rounded_rectangle((16 * S, 24 * S, 44 * S, 52 * S), radius=8 * S, fill=(26, 14, 10, 190))
    od.rounded_rectangle((20 * S, 30 * S, 40 * S, 48 * S), radius=6 * S, fill=(255, 132, 36, 120))
    od.rounded_rectangle((20 * S, 37 * S, 40 * S, 48 * S), radius=5 * S, fill=(255, 200, 90, 110))


def deco_plate(od, S, W):
    od.ellipse((8 * S, 8 * S, 52 * S, 52 * S), outline=(255, 255, 255, 110), width=S)
    od.arc((14 * S, 14 * S, 46 * S, 46 * S), 200, 260, fill=(120, 140, 170, 120), width=S)


def deco_serving(od, S, W):
    od.line((12 * S, 49 * S, 48 * S, 49 * S), fill=(255, 214, 110, 170), width=2 * S)
    od.ellipse((27 * S, 44 * S, 33 * S, 50 * S), fill=(255, 214, 110, 200))


def deco_trash(od, S, W):
    for x in (16, 24, 36, 44):
        od.line((x * S, 12 * S, x * S, 48 * S), fill=(30, 34, 44, 90), width=2 * S)


def deco_counter(od, S, W):
    od.rounded_rectangle((14 * S, 18 * S, 46 * S, 40 * S), radius=3 * S, outline=(20, 18, 34, 130), width=S)
    od.ellipse((27 * S, 34 * S, 33 * S, 40 * S), fill=(20, 18, 34, 150))


def deco_cart(od, S, W):
    od.line((10 * S, 22 * S, 50 * S, 22 * S), fill=(80, 48, 20, 110), width=S)
    for cx in (14, 46):
        od.ellipse(((cx - 7) * S, 47 * S, (cx + 7) * S, 61 * S), fill=(26, 18, 12, 255))
        od.ellipse(((cx - 2) * S, 52 * S, (cx + 2) * S, 56 * S), fill=(160, 120, 80, 255))


station_base("station_crate", (206, 156, 92, 255), (152, 104, 54, 255), (86, 52, 22, 255), deco_crate)
station_base("station_cutting", (240, 212, 158, 255), (204, 164, 104, 255), (122, 78, 36, 255), deco_cutting)
station_base("station_stove", (112, 120, 136, 255), (62, 68, 84, 255), (28, 32, 44, 255), deco_stove)
station_base("station_oven", (154, 88, 70, 255), (106, 56, 46, 255), (58, 26, 22, 255), deco_oven)
station_base("station_plate", (218, 230, 240, 255), (164, 180, 200, 255), (80, 98, 122, 255), deco_plate)
station_base("station_serving", (78, 182, 176, 255), (32, 122, 122, 255), (12, 62, 64, 255), deco_serving)
station_base("station_trash", (140, 148, 162, 255), (90, 98, 112, 255), (44, 50, 64, 255), deco_trash)
station_base("station_counter", (128, 124, 156, 255), (80, 76, 106, 255), (40, 38, 62, 255), deco_counter)
station_base("station_cart", (212, 166, 100, 255), (152, 106, 56, 255), (88, 54, 24, 255), deco_cart)


# ----------------------------------------------------------------------------
# 5. 角色阴影、圆环、目标高亮、进度条
# ----------------------------------------------------------------------------
def soft_ellipse(name, w, h, color, max_alpha, power=1.4, S=3):
    W, H = w * S, h * S
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dx = (xx - (W - 1) / 2) / (W / 2)
    dy = (yy - (H - 1) / 2) / (H / 2)
    r = np.sqrt(dx * dx + dy * dy)
    a = np.clip(1 - r, 0, 1) ** power * max_alpha
    arr = np.zeros((H, W, 4), np.uint8)
    arr[..., 0], arr[..., 1], arr[..., 2] = color
    arr[..., 3] = np.clip(a + 0.5, 0, 255).astype(np.uint8)
    save(Image.fromarray(arr, "RGBA"), name, S)


soft_ellipse("shadow", 52, 20, (0, 0, 0), 120, power=1.1)


def actor_ring(name, S=4):
    size = 56
    W = size * S
    mask = Image.new("L", (W, W), 0)
    d = ImageDraw.Draw(mask)
    d.ellipse((1 * S, 1 * S, (size - 1) * S - 1, (size - 1) * S - 1), fill=255)
    d.ellipse((5 * S, 5 * S, (size - 5) * S - 1, (size - 5) * S - 1), fill=0)
    arr = np.zeros((W, W, 4), np.uint8)
    arr[..., :3] = 255
    arr[..., 3] = np.array(mask)
    save(Image.fromarray(arr, "RGBA"), name, S)


actor_ring("actor_ring")


def highlight(name, S=4):
    size = 72
    W = size * S
    mask = Image.new("L", (W, W), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle((3 * S, 3 * S, (size - 3) * S - 1, (size - 3) * S - 1), radius=14 * S, fill=255)
    d.rounded_rectangle((9 * S, 9 * S, (size - 9) * S - 1, (size - 9) * S - 1), radius=9 * S, fill=0)
    glow = mask.filter(ImageFilter.GaussianBlur(3 * S))
    g = (np.array(glow).astype(np.float32) * 0.55).astype(np.uint8)
    a = np.maximum(np.array(mask), g)
    arr = np.zeros((W, W, 4), np.uint8)
    arr[..., :3] = 255
    arr[..., 3] = a
    save(Image.fromarray(arr, "RGBA"), name, S)


highlight("highlight")


def bar_bg(name, S=6):
    w, h = 52, 10
    img = panel(w, h, 5, 1, (10, 8, 14, 235), (34, 30, 38, 235), (20, 18, 24, 235), S=S)
    save(img, name, S)


bar_bg("bar_bg")

fill = Image.new("RGBA", (44 * 6, 6 * 6), (0, 0, 0, 0))
ImageDraw.Draw(fill).rounded_rectangle((0, 0, 44 * 6 - 1, 6 * 6 - 1), radius=3 * 6, fill=(255, 255, 255, 255))
save(fill, "bar_fill", 6)

# 很柔的圆形光晕，给需要“发光”的地方用（例如结算图标背后）
soft_ellipse("glow", 160, 160, (255, 236, 190), 150, power=1.8, S=2)


# 右侧订单栏的整块底板（238x640，正好等于 kSidebarWidth），整张不拉伸。
def sidebar(name):
    w, h = 238, 640
    base = np.array(vgrad(w, h, (32, 52, 76, 242), (11, 20, 34, 248)), dtype=np.float32)
    xs = np.arange(w, dtype=np.float32)[None, :, None]
    glow = np.clip(1.0 - xs / 28.0, 0, 1) ** 2  # 贴近左边缘的柔光
    base[..., :3] = base[..., :3] + glow * np.array([30, 88, 84], np.float32)
    img = Image.fromarray(np.clip(base + 0.5, 0, 255).astype(np.uint8), "RGBA")
    d = ImageDraw.Draw(img)
    d.line([(0, 0), (0, h - 1)], fill=(120, 232, 214, 215), width=2)
    d.line([(2, 0), (2, h - 1)], fill=(120, 232, 214, 55), width=1)
    ov = new_layer((w, h))
    ImageDraw.Draw(ov).rectangle((0, 0, w, 82), fill=(255, 176, 88, 26))
    img.alpha_composite(ov)
    img.save(os.path.join(OUT, name + ".png"))
    print("写出 %-22s %s" % (name + ".png", img.size))


sidebar("sidebar")

print("全部完成：", OUT)
