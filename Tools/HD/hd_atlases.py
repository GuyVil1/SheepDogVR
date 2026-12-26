"""Pixel operations for the PC Rewooled texture pipeline."""

from PIL import Image, ImageChops, ImageDraw, ImageFont

NEAREST = Image.Resampling.NEAREST
LANCZOS = Image.Resampling.LANCZOS


def read_png(path, size=None, modes=("RGBA",)):
    with Image.open(path) as image:
        if image.format != "PNG" or image.mode not in modes or (size and image.size != size):
            raise ValueError(f"Invalid PNG {path}: {image.format} {image.mode} {image.size}; expected {modes} {size}")
        return image.copy()


def restore_alpha(original, raw, scale):
    size = tuple(dimension * scale for dimension in original.size)
    if raw.size != size:
        raise ValueError(f"Invalid upscale dimensions: {raw.size}; expected {size}")
    checked = raw.convert("RGBA")
    checked.putalpha(original.getchannel("A").resize(size, NEAREST))
    return checked


def core(image, margin):
    return image.crop((margin, margin, image.width - margin, image.height - margin))


def rect_box(ref, scale):
    x, y, w, h = (ref[key] * scale for key in ("x", "y", "w", "h"))
    return x, y, x + w, y + h


def edge_padding(atlas, tiles, occupied, gutter, pad_edges):
    """Extend RGB into unused transparent texels claimed by exactly one tile."""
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


def assemble_page(original, refs, restored, margin, scale, background_alpha, gutter, pad_edges):
    if scale == 1:
        return original.copy()
    size = tuple(dimension * scale for dimension in original.size)
    atlas = original.resize(size, LANCZOS)
    if background_alpha == "nearest":
        atlas.putalpha(original.getchannel("A").resize(size, NEAREST))
    occupied = Image.new("L", size)
    tiles = []
    for ref in refs:
        box = rect_box(ref, scale)
        if occupied.crop(box).getbbox():
            raise ValueError(f"Overlapping atlas rectangle: {ref['file']} at {box}")
        occupied.paste(255, box)
        original_tile = original.crop(rect_box(ref, 1))
        if ref["file"] in restored:
            tile = core(restored[ref["file"]], margin * scale)
        else:
            tile_size = (box[2] - box[0], box[3] - box[1])
            tile = restore_alpha(original_tile, original_tile.resize(tile_size, LANCZOS), scale)
        alpha = original_tile.getchannel("A").resize(tile.size, NEAREST)
        if tile.getchannel("A").tobytes() != alpha.tobytes():
            raise ValueError(f"Incorrect alpha at atlas placement: {ref['file']}")
        atlas.paste(tile, box)
        if gutter:
            tiles.append((box, tile))
    if gutter:
        edge_padding(atlas, tiles, occupied, gutter, pad_edges)
    return atlas


def comparison_sheet(items, profile, cell_size=(280, 125), columns=3):
    """Pairs are rendered on a checkerboard at identical display dimensions."""
    cell_w, cell_h = cell_size
    rows = (len(items) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * cell_w, 31 + rows * cell_h), "#262a32")
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default(size=13)
    draw.text((10, 7), f"Original (left)  |  {profile} (right)", fill="white", font=font)
    half_w = (cell_w - 22) // 2
    for index, (label, original, restored) in enumerate(items):
        x, y = index % columns * cell_w + 7, index // columns * cell_h + 31
        draw.text((x, y), label, fill="white", font=font)
        ratio = min(half_w / restored.width, (cell_h - 24) / restored.height, 3)
        target = (max(1, round(restored.width * ratio)), max(1, round(restored.height * ratio)))
        tile = Image.new("RGB", target, "#b3b3b3")
        checker = ImageDraw.Draw(tile)
        for top in range(0, target[1], 8):
            for left in range(0, target[0], 8):
                if (left // 8 + top // 8) % 2:
                    checker.rectangle((left, top, left + 7, top + 7), fill="#797979")
        restored_filter = NEAREST if original.size == restored.size else LANCZOS
        for offset, picture, filter_ in ((0, original, NEAREST), (half_w + 7, restored, restored_filter)):
            image = picture.resize(target, filter_)
            composite = tile.copy()
            composite.paste(image, mask=image.getchannel("A"))
            sheet.paste(composite, (x + offset, y + 20))
    return sheet
