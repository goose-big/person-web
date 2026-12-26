import os
from PIL import Image
import numpy as np

def convert_tri_color(input_path, output_h_path):
    if not os.path.exists(input_path):
        print(f"Error: {input_path} not found.")
        return

    width, height = 400, 300
    img = Image.open(input_path).convert("RGB")
    
    # 1. Resize and Crop to 400x300
    img_ratio = img.width / img.height
    target_ratio = width / height
    if img_ratio > target_ratio:
        new_height = height
        new_width = int(new_height * img_ratio)
        img = img.resize((new_width, new_height), Image.Resampling.LANCZOS)
        left = (new_width - width) // 2
        img = img.crop((left, 0, left + width, height))
    else:
        new_width = width
        new_height = int(new_width / img_ratio)
        img = img.resize((new_width, new_height), Image.Resampling.LANCZOS)
        top = (new_height - height) // 2
        img = img.crop((0, top, width, top + height))

    # Convert to HSV for better color extraction
    hsv_img = img.convert("HSV")
    h, s, v = hsv_img.split()
    h_data = np.array(h)
    s_data = np.array(s)
    v_data = np.array(v)

    # 2. Extract Red
    # In HSV, red is at both ends of the H scale (near 0 and near 255)
    # Saturation and Value should be high enough
    red_mask = ((h_data < 20) | (h_data > 235)) & (s_data > 60) & (v_data > 60)
    
    # 3. Extract Black
    # Grayscale for black/white part
    gray_img = img.convert("L")
    gray_data = np.array(gray_img)
    # Black is dark AND not red
    black_mask = (gray_data < 128) & (~red_mask)

    # 4. Create Bitmaps
    # Black buffer: 0 for black, 1 for white/red
    # (Note: E-paper 0x24 usually expects 0 for black, 1 for white)
    black_buf = np.ones((height, width), dtype=np.uint8)
    black_buf[black_mask] = 0
    
    # Red buffer: 1 for red, 0 for white/black
    # (Note: E-paper 0x26 usually expects 1 for red, 0 for not-red)
    red_buf = np.zeros((height, width), dtype=np.uint8)
    red_buf[red_mask] = 1

    def pack_bits(buf):
        packed = []
        for y in range(height):
            for x in range(0, width, 8):
                byte = 0
                for bit in range(8):
                    if buf[y, x + bit]:
                        byte |= (0x80 >> bit)
                packed.append(byte)
        return packed

    black_bytes = pack_bits(black_buf)
    red_bytes = pack_bits(red_buf)

    # 5. Write to images.h
    with open(output_h_path, "w") as f:
        f.write("#ifndef IMAGES_H\n#define IMAGES_H\n\n#include <Arduino.h>\n\n")
        
        f.write("// Black & White Layer (0=Black, 1=White)\n")
        f.write("const uint8_t IMAGE_111_BLACK[] PROGMEM = {\n")
        for i in range(0, len(black_bytes), 16):
            f.write("  " + ", ".join("0x%02X" % b for b in black_bytes[i:i+16]) + ",\n")
        f.write("};\n\n")

        f.write("// Red Layer (1=Red, 0=Not Red)\n")
        f.write("const uint8_t IMAGE_111_RED[] PROGMEM = {\n")
        for i in range(0, len(red_bytes), 16):
            f.write("  " + ", ".join("0x%02X" % b for b in red_bytes[i:i+16]) + ",\n")
        f.write("};\n\n")
        
        f.write("#endif\n")
    print(f"Successfully updated {output_h_path} with tri-color data.")

if __name__ == "__main__":
    input_img = "c:/Users/Administrator/Desktop/hs/esp32-epd42-demo/esp32-epd42-demo/arduino_demo/111.jpg"
    output_h = "c:/Users/Administrator/Desktop/hs/esp32-epd42-demo/esp32-epd42-demo/arduino_demo/images.h"
    convert_tri_color(input_img, output_h)
