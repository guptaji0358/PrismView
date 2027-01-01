"""Generate PrismView app icon and per-extension file-type icons (multi-size .ico).

Icons keep a fixed palette (the original blue theme), independent of later UI theme changes.
Run from anywhere: python scripts/Python/generate_icons.py
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
# Fixed icon palette, so regenerating does not restyle already-shipped icons.
THEME = {
    "surface": "#0f131c", "surfaceAlt": "#171c28", "borderStrong": "#35415c",
    "text": "#edf1f7", "textOnAccent": "#ffffff", "accent": "#5b9bff", "accentHover": "#73abff",
    "accentSecondary": "#8b7bff", "success": "#3bd68f", "warn": "#f0b04c", "danger": "#f06074",
}
SIZES = [16, 24, 32, 48, 64, 128, 256]
OUT_APP = ROOT / "scripts/Resources/icons"
OUT_FT = ROOT / "scripts/Resources/filetypes"

def hex_rgba(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)

SURFACE = hex_rgba(THEME["surface"])
TEXT = hex_rgba(THEME["text"])
ACCENT = hex_rgba(THEME["accent"])
ACCENT2 = hex_rgba(THEME["accentSecondary"])
SUCCESS = hex_rgba(THEME["success"])
WARN = hex_rgba(THEME["warn"])

S = 1024  # master canvas, downsampled for each size (supersampling = crisp small sizes)

def font(px):
    for name in ("segoeuib.ttf", "arialbd.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, px)
        except OSError:
            pass
    return ImageFont.load_default()

def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (255,)

def prism_logo(size_px, bg=True):
    """Triangular prism: left face accent, right face accent2, light beam in text colour."""
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if bg:
        d.rounded_rectangle((40, 40, S - 40, S - 40), radius=210, fill=SURFACE)
        d.rounded_rectangle((40, 40, S - 40, S - 40), radius=210, outline=hex_rgba(THEME["borderStrong"]), width=10)
    apex, left, right = (520, 200), (250, 760), (790, 760)
    d.polygon([apex, left, (520, 760)], fill=lerp(ACCENT, ACCENT2, 0.0))
    d.polygon([apex, (520, 760), right], fill=lerp(ACCENT2, ACCENT, 0.35))
    d.polygon([apex, left, right], outline=hex_rgba(THEME["accentHover"]), width=10)
    d.line([(90, 480), (330, 470)], fill=TEXT, width=26)  # incoming beam
    d.line([(700, 430), (940, 360)], fill=WARN, width=22)  # refracted spectrum
    d.line([(700, 500), (940, 470)], fill=SUCCESS, width=22)
    d.line([(700, 570), (940, 580)], fill=ACCENT, width=22)
    return img

def doc_base(ext_colour):
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    x0, y0, x1, y1, f = 150, 60, 874, 964, 210  # folded corner size f
    body = [(x0, y0), (x1 - f, y0), (x1, y0 + f), (x1, y1), (x0, y1)]
    d.polygon(body, fill=SURFACE, outline=hex_rgba(THEME["borderStrong"]))
    d.polygon([(x1 - f, y0), (x1 - f, y0 + f), (x1, y0 + f)], fill=hex_rgba(THEME["surfaceAlt"]))
    d.line([(x1 - f, y0), (x1 - f, y0 + f), (x1, y0 + f)], fill=hex_rgba(THEME["borderStrong"]), width=12)
    return img

def ext_icon(ext, colour):
    """Document with centred app logo and an extension pill near the bottom."""
    img = doc_base(colour)
    logo = prism_logo(0, bg=False).resize((520, 520), Image.LANCZOS)
    img.alpha_composite(logo, (252, 230))
    d = ImageDraw.Draw(img)
    label = "." + ext.upper()
    px = 150
    fnt = font(px)
    # Long extensions (.IRRMESH, .MD5MESH) shrink until the pill fits the page.
    while d.textlength(label, font=fnt) > 560:
        px -= 6
        fnt = font(px)
    bbox = d.textbbox((0, 0), label, font=fnt)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    pad_x, pad_y = 44, 26
    pill = (512 - tw // 2 - pad_x, 790, 512 + tw // 2 + pad_x, 790 + th + 2 * pad_y)
    d.rounded_rectangle(pill, radius=(pill[3] - pill[1]) // 2, fill=colour)
    d.text((512 - tw // 2 - bbox[0], 790 + pad_y - bbox[1]), label, font=fnt, fill=hex_rgba(THEME["textOnAccent"]))
    return img

def save_ico(master, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    # Pillow's ICO writer ignores append_images; it derives each size from the base image.
    base = master.resize((256, 256), Image.LANCZOS)
    base.save(path, format="ICO", sizes=[(s, s) for s in SIZES])

def main():
    OUT_APP.mkdir(parents=True, exist_ok=True)
    app = prism_logo(256)
    save_ico(app, OUT_APP / "prismview.ico")
    app.resize((256, 256), Image.LANCZOS).save(OUT_APP / "prismview_256.png")

    # One colour per file type, drawn from the theme palette.
    types = {
        "glb": ACCENT,
        "gltf": ACCENT2,
        "fbx": SUCCESS,
        "obj": WARN,
        "stl": hex_rgba(THEME["danger"]),
    }
    # Remaining supported formats (ModelFormats.h), one colour per family.
    # .blend is not listed: its icon is maintained by hand.
    families = [
        (ACCENT, "usd usda usdc usdz abc"),                                  # scene interchange, Blender
        (ACCENT2, "3ds ase dae x x3d xgl zgl ac cob lwo lws"),               # DCC / scene files
        (SUCCESS, "b3d iqm md2 md3 md5mesh mdc mdl ms3d pmx q3o q3s smd"),   # game and animation
        (WARN, "ply off nff ndo sib irr irrmesh hmp ter"),                   # plain geometry and terrain
        (hex_rgba(THEME["danger"]), "3mf amf dxf ifc"),                      # printing and CAD
    ]
    for colour, names in families:
        types.update({ext: colour for ext in names.split()})
    for ext, colour in types.items():
        save_ico(ext_icon(ext, colour), OUT_FT / f"prismview_{ext}.ico")
    print("Wrote", OUT_APP, "and", OUT_FT)

if __name__ == "__main__":
    main()
