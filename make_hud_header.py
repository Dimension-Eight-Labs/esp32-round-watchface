from PIL import Image

src = "hud.png"
dst = "src/hud_img.h"

img = Image.open(src).convert("RGB").resize((240, 240))

with open(dst, "w") as f:
    f.write("#pragma once\n")
    f.write("#include <Arduino.h>\n\n")
    f.write("const uint16_t hud_img[240 * 240] PROGMEM = {\n")

    for y in range(240):
        f.write("  ")
        for x in range(240):
            r, g, b = img.getpixel((x, y))
            rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            f.write(f"0x{rgb565:04X},")
        f.write("\n")

    f.write("};\n")
