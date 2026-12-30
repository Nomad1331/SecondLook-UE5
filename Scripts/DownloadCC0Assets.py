"""
Second Look — Phase 7 Brick 7.2 CC0 Photoscanned Asset Downloader (Poly Haven)
==============================================================================
Downloads curated CC0 2K PBR texture maps (Diffuse, nor_dx, arm) and CC0 FBX props
into RawAssets/Downloads/CC0/ with deterministic caching and manifest.json provenance.
"""
import json
import os
import urllib.request

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_ROOT = os.path.join(PROJECT_ROOT, "RawAssets", "Downloads", "CC0")
TEX_ROOT = os.path.join(OUT_ROOT, "Textures")
MOD_ROOT = os.path.join(OUT_ROOT, "Models")
MANIFEST_PATH = os.path.join(OUT_ROOT, "manifest.json")

HEADERS = {"User-Agent": "SecondLookUE5-AssetSync/1.0"}

TEXTURES = [
    "damaged_plaster",
    "worn_cracked_plaster",
    "peeling_painted_wall",
    "decrepit_wallpaper",
    "old_mosaic_floor",
    "checkered_pavement_tiles",
    "dirty_tiles",
    "blue_floor_tiles_01",
    "brick_wall_04",
    "brick_moss_001",
    "weathered_peeling_timber",
    "wood_peeling_paint_weathered",
    "wood_cabinet_worn_long",
    "dark_wood",
    "old_wood_floor",
    "concrete_floor_damaged_01",
    "cracked_concrete_wall",
    "green_metal_rust",
    "marble_01",
    "rough_linen",
    "wool_boucle",
]

MODELS = [
    "modern_ceiling_lamp_01",
    "pot_enamel_01",
    "hanging_picture_frame_01",
    "hanging_picture_frame_02",
    "dining_chair_02",
    "cardboard_box_01",
    "bleach_bottle",
    "wooden_bucket_01",
    "modular_pipes",
    "metal_toolbox",
    "wooden_bookshelf_worn",
    "painted_wooden_cabinet",
]


def fetch_json(url):
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=25) as resp:
        return json.loads(resp.read().decode("utf-8"))


def download_file(url, dest_path):
    os.makedirs(os.path.dirname(dest_path), exist_ok=True)
    if os.path.exists(dest_path) and os.path.getsize(dest_path) > 1024:
        return False
    tmp = dest_path + ".part"
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=60) as resp, open(tmp, "wb") as fp:
        while True:
            chunk = resp.read(65536)
            if not chunk:
                break
            fp.write(chunk)
    os.replace(tmp, dest_path)
    return True


def pick_map_entry(files_dict, map_key, prefer_ext_order):
    block = files_dict.get(map_key, {})
    for res in ("2k", "1k"):
        res_block = block.get(res, {})
        for ext in prefer_ext_order:
            if ext in res_block and "url" in res_block[ext]:
                return res, ext, res_block[ext]["url"], res_block[ext].get("size", 0)
    return None


def download_pbr_maps(slug, files_dict, target_dir, fbx_block=None):
    saved = {}
    specs = [
        ("Diffuse", "diff", ("jpg", "png")),
        ("nor_dx", "nor_dx", ("png", "jpg")),
        ("arm", "arm", ("png", "jpg")),
    ]
    missing_root = any(not pick_map_entry(files_dict, k, exts) for k, _, exts in specs)
    if not missing_root:
        for api_key, suffix, exts in specs:
            res, ext, url, size = pick_map_entry(files_dict, api_key, exts)
            dest = os.path.join(target_dir, f"{slug}_{suffix}.{ext}")
            changed = download_file(url, dest)
            saved[suffix] = {"path": dest, "res": res, "ext": ext, "url": url, "size": size, "downloaded": changed}
        return saved

    # Fallback: pull packaged PNG/JPG textures from fbx.<res>.fbx.include
    if fbx_block:
        for res in ("2k", "1k"):
            inc = fbx_block.get(res, {}).get("fbx", {}).get("include", {})
            if inc:
                for rel_p, meta in inc.items():
                    if rel_p.lower().endswith((".png", ".jpg")):
                        fname = os.path.basename(rel_p)
                        dest = os.path.join(target_dir, "textures", fname)
                        download_file(meta["url"], dest)
                        saved[fname] = {"path": dest, "res": res, "url": meta["url"], "size": meta.get("size", 0)}
                if saved:
                    return saved
    raise RuntimeError(f"Missing PBR maps for Poly Haven slug '{slug}'")


def main():
    os.makedirs(TEX_ROOT, exist_ok=True)
    os.makedirs(MOD_ROOT, exist_ok=True)
    manifest = {"license": "CC0 1.0 Universal (Poly Haven)", "textures": {}, "models": {}}

    for idx, slug in enumerate(TEXTURES, 1):
        print(f"[TEX {idx}/{len(TEXTURES)}] {slug}", flush=True)
        files = fetch_json(f"https://api.polyhaven.com/files/{slug}")
        tdir = os.path.join(TEX_ROOT, slug)
        manifest["textures"][slug] = download_pbr_maps(slug, files, tdir)

    for idx, slug in enumerate(MODELS, 1):
        print(f"[MOD {idx}/{len(MODELS)}] {slug}", flush=True)
        files = fetch_json(f"https://api.polyhaven.com/files/{slug}")
        mdir = os.path.join(MOD_ROOT, slug)
        fbx_block = files.get("fbx", {})
        fbx_info = None
        for res in ("2k", "1k"):
            if res in fbx_block and "fbx" in fbx_block[res] and "url" in fbx_block[res]["fbx"]:
                fbx_info = (res, fbx_block[res]["fbx"]["url"], fbx_block[res]["fbx"].get("size", 0))
                break
        if not fbx_info:
            raise RuntimeError(f"Missing FBX block for Poly Haven model '{slug}'")
        res, fbx_url, fbx_size = fbx_info
        fbx_dest = os.path.join(mdir, f"{slug}.fbx")
        download_file(fbx_url, fbx_dest)
        maps = download_pbr_maps(slug, files, mdir, fbx_block=fbx_block)
        manifest["models"][slug] = {"fbx": {"path": fbx_dest, "res": res, "url": fbx_url, "size": fbx_size}, "maps": maps}

    with open(MANIFEST_PATH, "w", encoding="utf-8") as fp:
        json.dump(manifest, fp, indent=2)
    print(f"CC0_DOWNLOAD_OK=1 textures={len(manifest['textures'])} models={len(manifest['models'])}")


if __name__ == "__main__":
    main()
