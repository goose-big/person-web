"""K230 <-> ESP32 UART example for MaixPy.

Frame format: AA 55 LEN TYPE PAYLOAD... CHECKSUM
LEN is the number of bytes in TYPE + PAYLOAD.
CHECKSUM is the 8-bit sum of LEN, TYPE, and PAYLOAD.
"""

from machine import UART
import time


# Change UART1 and the pin routing to match the K230 board.
BAUDRATE = 115200

try:
    uart = UART(UART.UART1, baudrate=BAUDRATE, bits=8,
                parity=None, stop=1)
except TypeError:
    # Compatibility with MaixPy builds using positional arguments.
    uart = UART(UART.UART1, BAUDRATE, 8, 0, 1)


def send_frame(message_type, payload=b""):
    length = 1 + len(payload)
    body = bytes([length, message_type]) + payload
    checksum = sum(body) & 0xFF
    uart.write(b"\xAA\x55" + body + bytes([checksum]))


class FrameParser:
    def __init__(self):
        self.reset()

    def reset(self):
        self.state = 0
        self.length = 0
        self.body = bytearray()

    def feed(self, value):
        if self.state == 0:
            self.state = 1 if value == 0xAA else 0
        elif self.state == 1:
            self.state = 2 if value == 0x55 else (1 if value == 0xAA else 0)
        elif self.state == 2:
            self.length = value
            self.body = bytearray()
            self.state = 3 if 1 <= value <= 64 else 0
        elif self.state == 3:
            self.body.append(value)
            if len(self.body) >= self.length:
                self.state = 4
        else:
            checksum = (self.length + sum(self.body)) & 0xFF
            frame = (self.body[0], bytes(self.body[1:])) if value == checksum else None
            self.reset()
            return frame
        return None


def handle_frame(message_type, payload):
    if message_type == 0x01:  # PING
        send_status()
    elif message_type == 0x10 and len(payload) == 4:  # SET_VELOCITY, int16 x/y
        vx = int.from_bytes(payload[0:2], "little", signed=True)
        vy = int.from_bytes(payload[2:4], "little", signed=True)
        print("SET_VELOCITY vx={} vy={}".format(vx, vy))


def poll_uart(parser):
    while uart.any():
        data = uart.read()
        if not data:
            return
        for value in data:
            frame = parser.feed(value)
            if frame is not None:
                handle_frame(frame[0], frame[1])


def send_status():
    # Example payload: uptime in milliseconds (uint32, little-endian).
    uptime = time.ticks_ms() & 0xFFFFFFFF
    send_frame(0x81, uptime.to_bytes(4, "little"))


parser = FrameParser()
last_status = time.ticks_ms()
print("K230 UART ready: {} baud".format(BAUDRATE))

while True:
    poll_uart(parser)
    now = time.ticks_ms()
    if time.ticks_diff(now, last_status) >= 1000:
        send_status()
        last_status = now
    time.sleep_ms(2)
