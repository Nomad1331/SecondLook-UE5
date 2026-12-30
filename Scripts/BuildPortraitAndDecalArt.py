"""
Second Look — Portrait Look-Away Variant, Night Window & Mirror Grime Builder
===============================================================================
Uses the museum-grade oil canvases generated in the session artifact directory for
portrait_calm & portrait_landscape, creates a realistic scratched/gouged defaced variant
from portrait_calm for HallA_Portrait_Anomaly_0, plus frost-dirty night window glass & mirror grime.
"""
import math
import os
import random
from PIL import Image, ImageDraw, ImageFilter

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(PROJECT_ROOT, "RawAssets", "Downloads", "CC0", "CustomArt")
os.makedirs(OUT_DIR, exist_ok=True)

CALM_SRC = r"C:\Users\Ahmed\.gemini\antigravity-cli\brain\d11211e7-339e-4f4f-9cac-d30da5ea1ff4\portrait_calm_diff_1798596520543.jpg"
LAND_SRC = r"C:\Users\Ahmed\.gemini\antigravity-cli\brain\d11211e7-339e-4f4f-9cac-d30da5ea1ff4\portrait_landscape_diff_1798596528882.jpg"


def export_clean_portraits():
    calm = Image.open(CALM_SRC).convert("RGB").resize((768, 1152), Image.Resampling.LANCZOS)
    calm_path = os.path.join(OUT_DIR, "portrait_calm_diff.png")
    calm.save(calm_path)
    print(f"SL_CUSTOM_ART: {calm_path}")

    land = Image.open(LAND_SRC).convert("RGB").resize((768, 1152), Image.Resampling.LANCZOS)
    land_path = os.path.join(OUT_DIR, "portrait_landscape_diff.png")
    land.save(land_path)
    print(f"SL_CUSTOM_ART: {land_path}")

    # Create eerie defaced variant directly from calm portrait so body/clothing remain recognizable when returning gaze!
    defaced = calm.copy()
    w, h = defaced.size
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    odraw = ImageDraw.Draw(overlay)
    rng = random.Random(42)

    # Dark gouged charcoal/oil smear concentrated over eyes/nose/mouth (approx face region x=[0.40..0.60], y=[0.18..0.38])
    fx0, fy0, fx1, fy1 = int(w * 0.40), int(h * 0.19), int(w * 0.61), int(h * 0.37)
    for _ in range(95):
        x0 = rng.randint(fx0 - 15, fx1 + 15)
        y0 = rng.randint(fy0 - 10, fy1 + 20)
        x1 = x0 + rng.randint(-65, 65)
        y1 = y0 + rng.randint(-35, 55)
        alpha = rng.randint(90, 200)
        odraw.line([(x0, y0), (x1, y1)], fill=(12, 11, 10, alpha), width=rng.randint(4, 16))
    # Deepen eye sockets asymmetrically with dark blotches + vertical tear drips
    odraw.ellipse([int(w * 0.425), int(h * 0.230), int(w * 0.490), int(h * 0.268)], fill=(8, 7, 7, 235))
    odraw.ellipse([int(w * 0.515), int(h * 0.226), int(w * 0.578), int(h * 0.265)], fill=(8, 7, 7, 235))
    odraw.ellipse([int(w * 0.455), int(h * 0.295), int(w * 0.545), int(h * 0.328)], fill=(10, 9, 8, 220))
    for _ in range(14):
        sx = rng.randint(int(w * 0.41), int(w * 0.59))
        sy = rng.randint(int(h * 0.23), int(h * 0.34))
        odraw.line([(sx, sy), (sx + rng.randint(-4, 4), sy + rng.randint(45, 165))], fill=(14, 12, 11, rng.randint(90, 175)), width=rng.randint(2, 5))

    overlay = overlay.filter(ImageFilter.GaussianBlur(radius=2.6))
    defaced = Image.alpha_composite(defaced.convert("RGBA"), overlay).convert("RGB")
    # Slightly darken overall defaced canvas patina
    px = defaced.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            px[x, y] = (int(r * 0.86), int(g * 0.86), int(b * 0.84))
    def_path = os.path.join(OUT_DIR, "portrait_defaced_diff.png")
    defaced.save(def_path)
    print(f"SL_CUSTOM_ART: {def_path}")


def generate_night_window():
    w, h = 512, 768
    rng = random.Random(99)
    img = Image.new("RGB", (w, h), (18, 30, 48))
    px = img.load()
    for y in range(h):
        t = y / float(h)
        for x in range(w):
            cond = math.sin(x * 0.03) * math.cos(y * 0.04) * 5.0 + rng.randint(-4, 4)
            vig = max(0.35, 1.0 - (((x / w - 0.5) * 1.35) ** 2 + ((y / h - 0.45) * 1.25) ** 2))
            r = int((18 + 20 * (1.0 - t) + cond) * vig)
            g = int((30 + 30 * (1.0 - t) + cond) * vig)
            b = int((48 + 44 * (1.0 - t) + cond) * vig)
            px[x, y] = (max(6, min(200, r)), max(8, min(210, g)), max(12, min(230, b)))
    img = img.filter(ImageFilter.GaussianBlur(radius=2.0))
    draw = ImageDraw.Draw(img)
    draw.rectangle([0, 0, w - 1, h - 1], outline=(14, 16, 15), width=24)
    draw.line([(w // 2, 0), (w // 2, h)], fill=(16, 18, 16), width=16)
    draw.line([(0, h // 2), (w, h // 2)], fill=(16, 18, 16), width=16)
    out_p = os.path.join(OUT_DIR, "window_night_diff.png")
    img.save(out_p)
    print(f"SL_CUSTOM_ART: {out_p}")


def generate_mirror_grime_roughness():
    w, h = 512, 512
    rng = random.Random(77)
    img = Image.new("L", (w, h), 18)
    px = img.load()
    for y in range(h):
        for x in range(w):
            dx = abs(x / w - 0.5) * 2.0
            dy = abs(y / h - 0.5) * 2.0
            edge = max(0.0, (dx ** 2 + dy ** 2 - 0.42)) * 90.0
            streak = max(0.0, math.sin(x * 0.14 + y * 0.02)) * 22.0
            speck = rng.randint(0, 48) if rng.random() > 0.94 else rng.randint(0, 12)
            px[x, y] = max(10, min(200, int(14 + edge + streak + speck)))
    img = img.filter(ImageFilter.GaussianBlur(radius=0.8))
    out_p = os.path.join(OUT_DIR, "mirror_grime_rough.png")
    img.save(out_p)
    print(f"SL_CUSTOM_ART: {out_p}")


if __name__ == "__main__":
    export_clean_portraits()
    generate_night_window()
    generate_mirror_grime_roughness()
