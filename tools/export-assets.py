# Exports the game data (GameData/Content) to standard formats for editing outside the game. Needs Pillow.
#   python tools/export-assets.py [Content folder] [output folder]
# Defaults: GameData/Content -> GameData/Export (GameData is git-ignored; the art must not be committed).
#
# Output:
#   textures/   every texture XNB as PNG, same folder layout as Content (atlases are whole sheets here)
#   sprites/    every image resource by its id (IMAGE_...), cut out of its atlas, grouped by resource group,
#               plus the frames of the .plist atlases (sprites/plist/<atlas>/<frame>.png)
#   sounds/     sound effect XNBs as .wav (16-bit PCM; MS-ADPCM as stored when ffmpeg isn't on PATH)
#   text/       text, XML and .cfg files stored as byte-array XNBs, with the .xnb dropped
#   resources.json   the resource table: every image, sound, font, animation and effect with its attributes
#   files that are already in a usable or game-specific format (png, wav, wma, plist, pam, ppf, cfw2) are copied as is
import json
import os
import shutil
import struct
import subprocess
import sys

from PIL import Image

SRC = sys.argv[1] if len(sys.argv) > 1 else "GameData/Content"
OUT = sys.argv[2] if len(sys.argv) > 2 else "GameData/Export"


class Reader:
    def __init__(self, data, pos=0):
        self.b, self.i = data, pos

    def take(self, n):
        v = self.b[self.i:self.i + n]
        self.i += n
        return v

    def u8(self):
        return self.take(1)[0]

    def i32(self):
        return struct.unpack("<i", self.take(4))[0]

    def u32(self):
        return struct.unpack("<I", self.take(4))[0]

    def f64(self):
        return struct.unpack("<d", self.take(8))[0]

    def bool(self):
        return self.u8() != 0

    def uleb(self):
        v = s = 0
        while True:
            x = self.u8()
            v |= (x & 0x7F) << s
            s += 7
            if x < 0x80:
                return v

    def str(self):
        return self.take(self.uleb()).decode("utf-8")


def open_xnb(path):
    """Returns (reader type name, Reader positioned at the primary object's data)."""
    data = open(path, "rb").read()
    if data[:3] != b"XNB":
        raise ValueError("not an XNB")
    if data[5] & 0x80:
        raise ValueError("compressed XNB")
    r = Reader(data, 10)
    readers = []
    for _ in range(r.uleb()):
        readers.append(r.str().split(",")[0])
        r.i32()  # reader version
    r.uleb()  # shared resources
    type_id = r.uleb()
    return (readers[type_id - 1] if type_id else None), r


def out_path(*parts):
    p = os.path.join(OUT, *parts)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    return p


# ---- textures ---------------------------------------------------------------------------------------------------------

def read_texture(r):
    fmt, w, h, levels = r.i32(), r.i32(), r.i32(), r.i32()
    data = r.take(r.i32())  # level 0 only
    if fmt == 0:  # Color: RGBA bytes
        return Image.frombytes("RGBA", (w, h), data)
    if fmt in (4, 5, 6):  # Dxt1, Dxt3, Dxt5 = BC1, BC2, BC3
        return Image.frombytes("RGBA", (w, h), data, "bcn", {4: 1, 5: 2, 6: 3}[fmt])
    raise ValueError(f"surface format {fmt}")


# ---- sounds -----------------------------------------------------------------------------------------------------------

FFMPEG = shutil.which("ffmpeg")


def write_wav(r, path):
    fmt = r.take(r.i32())
    data = r.take(r.i32())
    with open(path, "wb") as f:
        body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
        if len(data) % 2:
            body += b"\0"
        f.write(b"RIFF" + struct.pack("<I", len(body)) + body)
    # Most sounds are MS-ADPCM, which many editors can't open: decode them to 16-bit PCM when ffmpeg is on PATH.
    if struct.unpack_from("<H", fmt)[0] != 1 and FFMPEG:
        tmp = path + ".adpcm.wav"
        os.replace(path, tmp)
        subprocess.run([FFMPEG, "-hide_banner", "-loglevel", "error", "-y", "-i", tmp, "-c:a", "pcm_s16le", path], check=True)
        os.remove(tmp)


# ---- resource table ---------------------------------------------------------------------------------------------------

RES_TYPES = ["image", "sound", "font", "popanim", "pieffect", "rendereffect", "generic"]


def read_resources(r):
    groups = {}
    for _ in range(r.i32()):  # composite groups
        r.str()
        r.str()
        for _ in range(r.i32()):
            r.str(), r.i32(), r.u32()
    for _ in range(r.i32()):
        r.str()
        name = r.str()
        items = []
        for _ in range(r.i32()):
            r.str()
            kind = RES_TYPES[r.i32()]
            res = {"type": kind, "id": r.str(), "group": r.str(), "composite": r.str(), "artRes": r.i32(),
                   "locSet": r.u32(), "path": r.str(), "fromProgram": r.bool()}
            res["attributes"] = {r.str(): r.str() for _ in range(r.i32())}
            if kind == "image":
                flags = ["palletize", "a4r4g4b4", "ddSurface", "purgeBits", "a8r8g8b8", "dither16",
                         "minimizeSubdivisions", "autoFindAlpha", "cubeMap", "volumeMap", "noTriRep", "2dBig", "isAtlas"]
                res.update({k: r.bool() for k in flags})
                res.update(alphaImage=r.str(), alphaColor=r.i32(), offset=[r.i32(), r.i32()], variant=r.str(),
                           alphaGridImage=r.str(), rows=r.i32(), cols=r.i32(), atlas=r.str(),
                           atlasRect=[r.i32(), r.i32(), r.i32(), r.i32()],
                           anim={"type": r.i32(), "frameDelay": r.i32(), "beginDelay": r.i32(), "endDelay": r.i32()})
                res["anim"]["perFrameDelay"] = [r.i32() for _ in range(r.i32())]
                res["anim"]["frameMap"] = [r.i32() for _ in range(r.i32())]
            elif kind == "sound":
                r.str()
                res.update(volume=r.f64(), panning=r.i32())
            elif kind == "font":
                res.update(imagePath=r.str(), tags=r.str(), size=r.i32(), bold=r.bool(), italic=r.bool(),
                           shadow=r.bool(), underline=r.bool(), sysFont=r.bool())
            elif kind == "rendereffect":
                res["srcFilePath"] = r.str()
            items.append(res)
        groups[name] = items
    return groups


# ---- plist atlases ----------------------------------------------------------------------------------------------------

def plist_frames(path):
    import plistlib
    import re
    text = open(path, "rb").read()
    frames = plistlib.loads(text)["frames"]
    nums = lambda s: [int(float(x)) for x in re.findall(r"-?[\d.]+", s)]
    for name, f in frames.items():
        x, y, w, h = nums(f["frame"])
        yield name, (x, y, w, h), f.get("rotated", False)


def main():
    counts = {}
    note = lambda k: counts.__setitem__(k, counts.get(k, 0) + 1)
    textures = {}  # Content-relative path without extension -> Image
    resources = None
    failed = []
    missing_atlases = set()
    for root, _, files in os.walk(SRC):
        for name in sorted(files):
            src = os.path.join(root, name)
            rel = os.path.relpath(src, SRC).replace("\\", "/")
            if not name.endswith(".xnb"):
                if name.endswith(".py"):
                    continue
                shutil.copyfile(src, out_path("files", rel))
                note("copied")
                continue
            base = rel[:-4]
            try:
                kind, r = open_xnb(src)
                if kind.endswith("Texture2DReader"):
                    img = read_texture(r)
                    img.save(out_path("textures", base + ".png"))
                    textures[base.lower()] = img
                    note("textures")
                elif kind.endswith("SoundEffectReader"):
                    write_wav(r, out_path("sounds", base + ".wav"))
                    note("sounds")
                elif kind.startswith("Microsoft.Xna.Framework.Content.ArrayReader"):
                    data = r.take(r.i32())
                    open(out_path("text", base), "wb").write(data)
                    note("text")
                elif kind.endswith("ResourceXmlReader"):
                    resources = read_resources(r)
                else:
                    note("skipped (" + kind.split(".")[-1] + ")")
            except Exception as e:  # keep going; report at the end
                failed.append(f"{rel}: {e}")

    if resources is not None:
        with open(out_path("resources.json"), "w", encoding="utf-8") as f:
            json.dump(resources, f, indent=1)
        by_id = {res["id"]: res for items in resources.values() for res in items}
        for group, items in resources.items():
            for res in items:
                if res["type"] != "image" or res["isAtlas"] or res["artRes"] == 480:
                    continue  # only the 960 art ships
                if res["atlas"]:
                    parent = by_id.get(res["atlas"]) or by_id.get(f"{res['atlas']}|{res['artRes']}")
                    sheet = textures.get(parent["path"].replace("\\", "/").lower()) if parent else None
                    if sheet is None:
                        missing_atlases.add(res["atlas"])  # modes the phone version dropped
                        continue
                    x, y, w, h = res["atlasRect"]
                    img = sheet.crop((x, y, x + w, y + h))
                else:
                    img = textures.get(res["path"].replace("\\", "/").lower())
                    if img is None:
                        continue  # a file in another format (png, plist atlas...) or a locale variant
                # ids carry the art resolution ("IMAGE_X|960"); the group folder already says it
                img.save(out_path("sprites", group, res["id"].split("|")[0] + ".png"))
                note("sprites")

    for root, _, files in os.walk(SRC):
        for name in files:
            if not name.endswith(".plist"):
                continue
            src = os.path.join(root, name)
            base = os.path.relpath(src, SRC).replace("\\", "/")[:-6]
            sheet = textures.get(base.lower())
            if sheet is None:
                continue
            for frame, (x, y, w, h), rotated in plist_frames(src):
                img = sheet.crop((x, y, x + (h if rotated else w), y + (w if rotated else h)))
                if rotated:
                    img = img.transpose(Image.Transpose.ROTATE_90)
                img.save(out_path("sprites", "plist", os.path.basename(base), frame))
                note("sprites")

    for k, v in sorted(counts.items()):
        print(f"{v:5d} {k}")
    for f in failed:
        print("FAILED", f)
    if missing_atlases:
        print("atlases listed in the resource table but not shipped:", ", ".join(sorted(missing_atlases)))
    print("->", os.path.abspath(OUT))


if __name__ == "__main__":
    main()
