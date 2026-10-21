"""Rasterize the production-function SVG previews using Pillow (no browser needed)."""
from pathlib import Path
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
scale = 4
font_path = Path("C:/Windows/Fonts/consola.ttf")
font = ImageFont.truetype(str(font_path), 8 * scale) if font_path.exists() else ImageFont.load_default(size=8 * scale)
for source in (root / "docs/previews").glob("camera-gui-*.svg"):
    image = Image.new("RGB", (240 * scale, 135 * scale))
    draw = ImageDraw.Draw(image)
    for element in ET.parse(source).getroot():
        attr = element.attrib
        number = lambda key: float(attr[key]) * scale
        shape = element.tag.split("}")[-1]
        fill = attr.get("fill")
        fill = None if fill == "none" else fill
        stroke = attr.get("stroke")
        if shape == "rect":
            x, y = number("x"), number("y")
            draw.rectangle((x, y, x + number("width") - 1, y + number("height") - 1), fill=fill, outline=stroke, width=scale)
        elif shape == "line":
            draw.line((number("x1"), number("y1"), number("x2"), number("y2")), fill=stroke, width=scale)
        elif shape == "circle":
            x, y, radius = number("cx"), number("cy"), number("r")
            draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=fill, outline=stroke, width=scale)
        elif shape == "text":
            factor=float(attr.get("font-size","8"))/8
            current_font=ImageFont.truetype(str(font_path),round(8*scale*factor)) if font_path.exists() else font
            # Match the firmware's fixed six-pixel character advance.
            for index, char in enumerate(element.text or ""):
                draw.text((number("x") + index * 6 * scale * factor, number("y") - 7 * scale * factor), char, fill=fill, font=current_font, anchor="lt")
    output = source.with_suffix(".png")
    image.save(output)
    print(output)
