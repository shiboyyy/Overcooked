# -*- coding: utf-8 -*-
"""用 Twemoji 图标合成新增食材和菜品的 192x192 图标，风格与 food/ 下其他图标尺寸一致。

怎么跑（在仓库根目录，或任意目录都行，脚本会自己找路径）：
    pip install pillow
    python tools/make_food_icons.py

它读取 Resources/icons/ 下的原始表情图标，写出 Resources/food/ 下的：
    cheese.png  toasted_bun.png  burnt_bun.png
    cheese_burger.png  toasted_burger.png  toasted_deluxe.png
改图只要改下面的尺寸、角标位置，再重新跑一遍就行。
"""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON = os.path.join(ROOT, "Resources", "icons")
FOOD = os.path.join(ROOT, "Resources", "food")
SIZE = 192


def load(name, box=SIZE):
    im = Image.open(os.path.join(ICON, name + ".png")).convert("RGBA")
    return im.resize((box, box), Image.LANCZOS)


def paste_center(canvas, im, cx, cy, scale=1.0):
    if scale != 1.0:
        w, h = im.size
        im = im.resize((int(w * scale), int(h * scale)), Image.LANCZOS)
    canvas.alpha_composite(im, (int(cx - im.size[0] / 2), int(cy - im.size[1] / 2)))


def badge(canvas, name, cx, cy, box):
    im = load(name, box)
    # 白色描边，让角标在复杂底色上也能看清
    outline = Image.new("RGBA", (box + 8, box + 8), (0, 0, 0, 0))
    d = ImageDraw.Draw(outline)
    d.ellipse((0, 0, box + 7, box + 7), fill=(255, 255, 255, 235))
    outline.alpha_composite(im, (4, 4))
    canvas.alpha_composite(outline, (int(cx - outline.size[0] / 2), int(cy - outline.size[1] / 2)))


def save(canvas, name):
    canvas.save(os.path.join(FOOD, name + ".png"))
    print("写出", name)


# 芝士：直接用 Twemoji 芝士
save(load("cheese"), "cheese")

# 烤香的面包胚：面包 + 小火苗角标
c = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
paste_center(c, load("bread", 168), SIZE / 2, SIZE / 2)
badge(c, "fire", 150, 150, 54)
save(c, "toasted_bun")

# 烤焦的面包胚：面包压暗 + 深色焦斑
c = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
bread = load("bread", 168)
r, g, b, a = bread.split()
r = r.point(lambda v: int(v * 0.42))
g = g.point(lambda v: int(v * 0.36))
b = b.point(lambda v: int(v * 0.34))
bread = Image.merge("RGBA", (r, g, b, a))
c.alpha_composite(bread, (12, 12))
d = ImageDraw.Draw(c)
for (x, y, rr) in [(70, 70, 16), (118, 92, 12), (92, 118, 14), (128, 128, 10)]:
    d.ellipse((x - rr, y - rr, x + rr, y + rr), fill=(28, 20, 16, 210))
save(c, "burnt_bun")

# 芝士汉堡：汉堡 + 芝士角标
c = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
paste_center(c, load("burger", 176), SIZE / 2, SIZE / 2)
badge(c, "cheese", 148, 142, 56)
save(c, "cheese_burger")

# 烤面包汉堡：汉堡 + 火苗角标
c = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
paste_center(c, load("burger", 176), SIZE / 2, SIZE / 2)
badge(c, "fire", 148, 142, 54)
save(c, "toasted_burger")

# 豪华烤堡：汉堡 + 火苗 + 生菜 + 番茄 四个角标
c = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
paste_center(c, load("burger", 152), SIZE / 2, SIZE / 2)
badge(c, "fire", 150, 44, 48)
badge(c, "lettuce", 42, 44, 48)
badge(c, "tomato", 44, 148, 48)
save(c, "toasted_deluxe")
