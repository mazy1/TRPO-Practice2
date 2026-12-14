from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

assets = Path(__file__).resolve().parent / "assets"
assets.mkdir(exist_ok=True)
triangle = Image.new("RGB", (421, 301), "#e8d78e")
draw = ImageDraw.Draw(triangle)
draw.polygon([(210, 26), (380, 267), (40, 267)], fill="#802faf")
font = ImageFont.truetype("arialbd.ttf", 32)
draw.text((210, 187), "Назар", font=font, anchor="mm", fill="white")
draw.text((210, 224), "Галкин", font=font, anchor="mm", fill="white")
triangle.save(assets / "triangle.bmp")

oval = Image.new("RGB", (305, 189), "#21465c")
draw = ImageDraw.Draw(oval)
draw.ellipse((27, 24, 277, 165), fill="#ea7849")
draw.text((152, 94), "Назар Галкин", font=ImageFont.truetype("arialbd.ttf", 24),
          anchor="mm", fill="black")
oval.save(assets / "oval-test.bmp")
