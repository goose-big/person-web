# -*- coding: utf-8 -*-
"""4.2 寸三色墨水屏: 上电显示感谢文字 -> 停留3秒 -> 闪屏 -> 回到文字保持
ESP32-C3-MINI-1 (PRO Mini), 接线: CS=7 RST=2 DC=1 SCK=4 SDA=6 BUSY=10
"""
from epd42 import EPD42
import time

FLASH_SEQ = ["black", "white", "black"]   # 闪屏: 黑->白->黑


def read_frame(name, suffix=""):
    with open("frames42/%s%s.raw" % (name, suffix), "rb") as f:
        return f.read()


def main():
    print("EPD42 demo start, panel = GDEY042298/SSD1683")
    epd = EPD42()
    epd.init()

    print("[1/3] 上电显示感谢文字")
    epd.display(read_frame("thanks", ""), read_frame("thanks", "_red"))
    print("[2/3] 停留 3 秒")
    time.sleep(3.0)

    print("[3/3] 闪屏", FLASH_SEQ)
    for name in FLASH_SEQ:
        epd.display(read_frame(name, ""), read_frame(name, "_red"))
        time.sleep(0.5)

    print("[4/4] 回到感谢文字保持")
    epd.display(read_frame("thanks", ""), read_frame("thanks", "_red"))
    time.sleep(1.0)

    epd.sleep()
    print("DONE")


try:
    main()
except Exception as e:
    import sys
    sys.print_exception(e)
    print("FAILED:", e)
