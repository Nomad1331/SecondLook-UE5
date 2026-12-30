"""
Second Look — Phase 7 Quantitative Photorealism & Shadow-Floor Gate (-SelfTest / Full Audit)
===========================================================================================
Verifies that all Phase 7 rendered PNGs satisfy:
  1. Correct resolution (1920x1080) and non-degenerate dynamic range (std_luma > 0.04)
  2. Non-zero CMOS shadow floor: 5th-percentile dark-corner linear luminance >= 0.004
     (catches pure #000000 crushed black geometry)
  3. Desaturated analog color temperature (no oversaturated neon/orange color washes)
  4. KNOWN-BAD-RED: a flat black #000000 image OR blown-out pure orange image MUST FAIL.
"""
import argparse
import glob
import os
import sys

try:
    from PIL import Image
except ImportError:
    print("FATAL: Pillow required for VerifyPhase7Realism.py", file=sys.stderr)
    sys.exit(2)


def analyze_image(img: Image.Image) -> dict:
    rgb = img.convert("RGB").resize((320, 180))
    pixels = list(rgb.getdata())
    lumas = []
    sats = []
    for r, g, b in pixels:
        rf, gf, bf = r / 255.0, g / 255.0, b / 255.0
        luma = 0.2126 * rf + 0.7152 * gf + 0.0722 * bf
        mx = max(rf, gf, bf)
        mn = min(rf, gf, bf)
        sat = (mx - mn) / mx if mx > 0.01 else 0.0
        lumas.append(luma)
        sats.append(sat)

    lumas_sorted = sorted(lumas)
    n = len(lumas_sorted)
    p05 = lumas_sorted[int(0.05 * n)]
    p50 = lumas_sorted[int(0.50 * n)]
    p95 = lumas_sorted[int(0.95 * n)]
    mean_luma = sum(lumas) / n
    var_luma = sum((x - mean_luma) ** 2 for x in lumas) / n
    std_luma = var_luma ** 0.5
    mean_sat = sum(sats) / n
    return {
        "p05_luma": p05,
        "p50_luma": p50,
        "p95_luma": p95,
        "std_luma": std_luma,
        "mean_sat": mean_sat,
    }


def check_realism(img: Image.Image, label: str = "frame", allow_green_dvr: bool = False) -> tuple[bool, str, dict]:
    m = analyze_image(img)
    reasons = []
    if m["p05_luma"] < 0.008:
        reasons.append(f"crushed #000 black shadow floor (p05_luma={m['p05_luma']:.4f} < 0.008)")
    if m["std_luma"] < 0.035:
        reasons.append(f"flat contrast (std_luma={m['std_luma']:.4f} < 0.035)")
    if m["p95_luma"] < 0.14:
        reasons.append(f"too dark overall (p95_luma={m['p95_luma']:.4f} < 0.14)")
    sat_cap = 0.55 if allow_green_dvr else 0.36
    if m["mean_sat"] > sat_cap:
        reasons.append(f"oversaturated cartoon palette (mean_sat={m['mean_sat']:.3f} > {sat_cap})")
    ok = len(reasons) == 0
    return ok, "; ".join(reasons) if reasons else "OK", m


def run_selftest() -> int:
    black = Image.new("RGB", (1920, 1080), (0, 0, 0))
    ok_b, msg_b, _ = check_realism(black, "KNOWN_BAD_BLACK")
    if ok_b:
        print("SELF_TEST_FAIL: Black image unexpectedly passed!")
        return 1

    orange = Image.new("RGB", (1920, 1080), (255, 140, 20))
    ok_o, msg_o, _ = check_realism(orange, "KNOWN_BAD_ORANGE")
    if ok_o:
        print("SELF_TEST_FAIL: Saturated orange wash unexpectedly passed!")
        return 1

    print(f"SL_P7_VERIFY_SELFTEST_OK=1 (black rejected: {msg_b} | orange rejected: {msg_o})")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("-SelfTest", action="store_true")
    ap.add_argument("--dir", default=os.path.join("Saved", "Screenshots", "Phase7"))
    args = ap.parse_args()
    if args.SelfTest:
        return run_selftest()

    rc = run_selftest()
    if rc != 0:
        return rc

    pngs = sorted(glob.glob(os.path.join(args.dir, "P7_*.png")))
    if not pngs:
        print(f"FAIL: No P7_*.png screenshots found in {args.dir}", file=sys.stderr)
        return 1

    failed = 0
    for path in pngs:
        name = os.path.basename(path)
        with Image.open(path) as img:
            if img.size != (1920, 1080):
                print(f"FAIL {name}: size={img.size} expected (1920, 1080)")
                failed += 1
                continue
            ok, msg, m = check_realism(img, name, allow_green_dvr=("Dvr" in name))
            status = "PASS" if ok else "FAIL"
            print(f"{status} {name}: p05={m['p05_luma']:.4f} p50={m['p50_luma']:.4f} p95={m['p95_luma']:.4f} std={m['std_luma']:.4f} sat={m['mean_sat']:.3f} -> {msg}")
            if not ok:
                failed += 1

    if failed > 0:
        print(f"SL_PHASE7_REALISM_OK=0 failed={failed}", file=sys.stderr)
        return 1
    print(f"SL_PHASE7_REALISM_OK=1 checked={len(pngs)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
