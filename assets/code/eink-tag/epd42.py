# -*- coding: utf-8 -*-
"""4.2 寸三色墨水屏 MicroPython 驱动 (GDEY042298 / GDEY042Z98, 400x300, SSD1683)
初始化序列参考 Waveshare epd4in2b_V2 新芯片流程 (与 GxEPD2_420c 一致)。
接线: CS=7 RST=2 DC=1 SCK=4 SDA=6 BUSY=10 (ESP32-C3-MINI-1 PRO Mini)
"""
from machine import Pin, SoftSPI
import time

WIDTH = 400
HEIGHT = 300
WIDE = WIDTH // 8          # 50
FRAME = WIDE * HEIGHT      # 15000

class EPD42:
    def __init__(self, cs=7, dc=1, rst=2, busy=10, sck=4, mosi=6):
        self._cs = Pin(cs, Pin.OUT, value=1)
        self._dc = Pin(dc, Pin.OUT, value=1)
        self._rst = Pin(rst, Pin.OUT, value=1)
        # MicroPython v1.29 SoftSPI 必须显式 miso; 复用 busy 脚, 之后单独声明
        self._spi = SoftSPI(baudrate=2_000_000, polarity=0, phase=0,
                            sck=Pin(sck, Pin.OUT), mosi=Pin(mosi, Pin.OUT),
                            miso=Pin(busy, Pin.IN))
        self._busy = Pin(busy, Pin.IN, Pin.PULL_UP)

    def _cmd(self, c):
        self._dc.value(0)
        self._cs.value(0)
        self._spi.write(bytes([c]))
        self._cs.value(1)

    def _data(self, d):
        self._dc.value(1)
        self._cs.value(0)
        self._spi.write(bytes([d]))
        self._cs.value(1)

    def _data_buf(self, buf):
        self._dc.value(1)
        self._cs.value(0)
        self._spi.write(buf)
        self._cs.value(1)

    def _wait_idle(self, timeout_ms=30000):
        t0 = time.ticks_ms()
        while self._busy.value() == 1:      # BUSY 高 = 忙
            if time.ticks_diff(time.ticks_ms(), t0) > timeout_ms:
                raise RuntimeError("e-Paper BUSY timeout")
            time.sleep_ms(20)
        time.sleep_ms(10)

    def _reset(self):
        self._rst.value(1); time.sleep_ms(200)
        self._rst.value(0); time.sleep_ms(5)
        self._rst.value(1); time.sleep_ms(200)

    def init(self):
        """Adafruit SSD1683 官方初始化序列 (4.2" 400x300 Tri-Color)"""
        self._reset()
        self._cmd(0x12)                      # SWRESET
        time.sleep_ms(50)
        self._wait_idle(10000)
        self._cmd(0x00); self._data(0x07)    # PANEL SETTING: 400x300 BWR, LUT 从 OTP; UD=0 SHL=0 (180度旋转修正)
        self._cmd(0x21); self._data(0x40); self._data(0x00)   # Display update control 1&2
        self._cmd(0x3C); self._data(0x05)    # border waveform
        self._cmd(0x11); self._data(0x03)    # RAM data entry mode
        self._cmd(0x18); self._data(0x80)    # temp control
        self._cmd(0x01); self._data(0x00); self._data(0x8F); self._data(0x01)  # driver output control
        self._cmd(0x44); self._data(0x00); self._data(WIDE - 1)   # RAM X window
        self._cmd(0x45); self._data(0x00); self._data(0x00)
        self._data((HEIGHT - 1) % 256); self._data((HEIGHT - 1) // 256)  # RAM Y window
        self._cmd(0x4E); self._data(0x00)    # cursor X
        self._cmd(0x4F); self._data(0x00); self._data(0x00)  # cursor Y
        self._wait_idle(10000)

    def display(self, black, red):
        """black: 0x00=黑; red: 0x00=红 (驱动端取反后写 0x26)"""
        self._cmd(0x24)                      # black RAM
        self._data_buf(black)
        self._cmd(0x26)                      # color RAM (三色, 取反写入)
        red_inv = bytes(b ^ 0xFF for b in red)
        self._data_buf(red_inv)
        self._cmd(0x22); self._data(0xF7)    # display update mode
        self._cmd(0x20)                      # display refresh (全刷 10~15s)
        self._wait_idle()

    def clear(self):
        self.display(bytes([0xFF]) * FRAME, bytes([0xFF]) * FRAME)

    def sleep(self):
        self._cmd(0x10); self._data(0x01)    # deep sleep (Adafruit)
        time.sleep_ms(2000)
