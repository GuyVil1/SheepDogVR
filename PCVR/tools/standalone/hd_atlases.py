"""HD-v0.1 atlas assembly rules, adapted from the local HD production tools."""

from PIL import Image, ImageChops

NEAREST = Image.Resampling.NEAREST
LANCZOS = Image.Resampling.LANCZOS


def rect_box(ref, scale):
    x, y, w, h = (ref[key] * scale for key in ("x", "y", "w", "h"))
    return x, y, x + w, y + h


def restore_alpha(source, result, scale):
    expected = tuple(dim * scale for dim in source.size)
    if result.size != expected:
        raise ValueError(f"Taille de texture produite: {result.size}, attendu: {expected}")
    checked = result.convert("RGBA")
    checked.putalpha(source.getchannel("A").resize(expected, NEAREST))
    return checked


def edge_padding(atlas, tiles, occupied, gutter, pad_edges):
    """Extend colour into transparent space covered by exactly one tile's gutter."""
    alpha = atlas.getchannel("A")
    clear = alpha.point([255] + [0] * 255)
    eligible = ImageChops.subtract(clear, occupied)
    claimed = Image.new("L", atlas.size)
    conflicts = Image.new("L", atlas.size)
    rgb = Image.new("RGB", atlas.size)
    for (x0, y0, x1, y1), tile in tiles:
        left, top = x0 - gutter, y0 - gutter
        box = (max(0, left), max(0, top), min(atlas.width, x1 + gutter), min(atlas.height, y1 + gutter))
        mask = eligible.crop(box)
        previous = claimed.crop(box)
        conflicts.paste(ImageChops.lighter(conflicts.crop(box), ImageChops.multiply(previous, mask)), box)
        claimed.paste(ImageChops.lighter(previous, mask), box)
        color = pad_edges(tile, gutter).convert("RGB").crop((box[0] - left, box[1] - top,
                                                             box[2] - left, box[3] - top))
        rgb.paste(color, box, mask)
    atlas.paste(rgb, mask=ImageChops.subtract(claimed, conflicts))
    atlas.putalpha(alpha)


def assemble_page(original, refs, checked, margin, scale, pad_edges):
    size = tuple(d * scale for d in original.size)
    atlas = restore_alpha(original, original.resize(size, LANCZOS), scale)
    occupied = Image.new("L", size)
    tiles = []
    for ref in refs:
        box = rect_box(ref, scale)
        if occupied.crop(box).getbbox():
            raise ValueError(f"Rectangles superposes sur l'atlas: {ref['file']} {box}")
        occupied.paste(255, box)
        with Image.open(checked / ref["file"]) as result:
            border = margin * scale
            tile = result.crop((border, border, result.width - border, result.height - border))
        original_tile = original.crop(rect_box(ref, 1))
        if tile.getchannel("A").tobytes() != original_tile.getchannel("A").resize(tile.size, NEAREST).tobytes():
            raise ValueError(f"Opacite differente de la source: {ref['file']}")
        atlas.paste(tile, box)
        tiles.append((box, tile))
    edge_padding(atlas, tiles, occupied, 2, pad_edges)
    if atlas.getchannel("A").tobytes() != original.getchannel("A").resize(size, NEAREST).tobytes():
        raise ValueError("L'opacite de l'atlas ne correspond pas au DAV")
    return atlas
