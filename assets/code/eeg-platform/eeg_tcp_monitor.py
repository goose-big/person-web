import socket
import time
import sys
import threading
import urllib.request
import json

HOST = '192.168.14.1'
PORT = 9000
STATUS_URL = f"http://{HOST}/"
FRAME_SIZE = 52
HEADER = b'\xAB\xCD'
FOOTER = b'\xDC\xBA'

# 灯控 ESP32 回传灯亮数据的 UDP 端口（与 LIGHT_CTRL_ESP32.ino 里的 UDP_PORT 一致）
LIGHT_UDP_PORT = 9001

# 全局变量用于跨线程共享状态
current_fps = 0.0
total_frames = 0
diagnostics = {
    "ring_overflow": 0,
    "tcp_errors": 0,
    "deadline_misses": 0,
    "scheduler_drops": 0,
    "scan_timeouts": 0
}

def fetch_diagnostics_thread():
    """
    后台线程：每隔 2 秒去 80 端口拉取一次 JSON 诊断信息
    """
    while True:
        try:
            req = urllib.request.Request(STATUS_URL)
            with urllib.request.urlopen(req, timeout=1.0) as response:
                data = response.read().decode('utf-8')
                js = json.loads(data)
                diagnostics["ring_overflow"] = js.get("ring_overflow", 0)
                diagnostics["tcp_errors"] = js.get("tcp_errors", 0)
                diagnostics["deadline_misses"] = js.get("deadline_misses", 0)
                diagnostics["scheduler_drops"] = js.get("scheduler_drops", 0)
                diagnostics["scan_timeouts"] = js.get("scan_timeouts", 0)
        except Exception:
            # 如果网页卡住了或者连不上，静默失败，不影响主线程 TCP 接收
            pass
        time.sleep(2)

def light_udp_thread():
    """
    后台线程：监听 UDP 端口，接收灯控 ESP32 回传的灯亮数据并打印。
    """
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        s.bind(('0.0.0.0', LIGHT_UDP_PORT))
    except Exception as e:
        print(f"\n[!] 灯数据端口 {LIGHT_UDP_PORT} 绑定失败: {e}")
        return
    print(f"[+] 灯数据监听已开启 (UDP {LIGHT_UDP_PORT})")

    label_map = {"ON": "点亮", "OFF": "熄灭", "HEARTBEAT": "心跳"}
    while True:
        try:
            data, addr = s.recvfrom(1024)
            msg = data.decode('utf-8', 'ignore')
            try:
                js = json.loads(msg)
            except Exception:
                sys.stdout.write(f"\r\033[K[灯] {addr[0]}: {msg}\n")
                sys.stdout.flush()
                continue

            event = js.get("event", "?")
            label = label_map.get(event, event)
            if event == "HEARTBEAT":
                line = f"[灯] 心跳 | 灯控在线 {addr[0]}"
            else:
                line = (f"[灯] {label} | 点亮时刻={js.get('t_ms')}ms | "
                        f"上一阶段时长={js.get('phase_ms')}ms")
            # 先清掉 FPS 状态行残留，再打印，避免字符重叠
            sys.stdout.write(f"\r\033[K{line}\n")
            sys.stdout.flush()
        except Exception:
            time.sleep(0.2)

def monitor_tcp():
    global current_fps, total_frames
    print(f"==================================================")
    print(f" 🧠 脑电 TCP 丢帧 & 硬件诊断监控工具 (升级版)")
    print(f" 接收端口: {HOST}:{PORT}")
    print(f" 诊断端口: {STATUS_URL}")
    print(f" 灯数据端口: UDP {LIGHT_UDP_PORT}")
    print(f"==================================================")
    print("正在启动后台诊断信息抓取线程...")
    print("正在启动灯数据接收线程...")
    
    # 启动后台线程
    t = threading.Thread(target=fetch_diagnostics_thread, daemon=True)
    t.start()
    lt = threading.Thread(target=light_udp_thread, daemon=True)
    lt.start()
    
    while True:
        try:
            print(f"\n[*] 正在连接到 TCP {HOST}:{PORT} ...")
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            sock.settimeout(5.0)
            sock.connect((HOST, PORT))
            sock.settimeout(1.0)
            print(f"[+] 连接成功！开始接收数据...\n")
            
            rx_buffer = bytearray()
            frames_count = 0
            total_frames = 0
            last_time = time.time()
            
            while True:
                try:
                    chunk = sock.recv(8192)
                    if not chunk:
                        print("\n[-] ESP32 主动断开了连接。")
                        break
                        
                    rx_buffer.extend(chunk)
                    
                    # 寻找完整帧
                    while True:
                        pos = rx_buffer.find(HEADER)
                        if pos == -1:
                            rx_buffer.clear()
                            break
                            
                        if pos > 0:
                            rx_buffer = rx_buffer[pos:]
                            
                        if len(rx_buffer) < FRAME_SIZE:
                            break
                            
                        frame = rx_buffer[:FRAME_SIZE]
                        if frame[50:52] == FOOTER:
                            # 找到一个有效帧
                            frames_count += 1
                            total_frames += 1
                            rx_buffer = rx_buffer[FRAME_SIZE:]
                        else:
                            rx_buffer = rx_buffer[2:]
                            
                except socket.timeout:
                    pass
                
                # 每秒计算并打印一次状态
                current_time = time.time()
                elapsed = current_time - last_time
                if elapsed >= 1.0:
                    current_fps = frames_count / elapsed
                    
                    # 变色输出提示
                    color = "\033[92m" # 绿色
                    if current_fps < 245: color = "\033[93m" # 橙色
                    if current_fps < 230: color = "\033[91m" # 红色
                    reset = "\033[0m"
                    
                    # 使用 \033[K 清除当前行残留字符，防止重叠
                    status_line = (
                        f"\r\033[K{color}FPS: {current_fps:5.1f} Hz{reset} | "
                        f"硬件丢帧: {diagnostics['scheduler_drops']} | "
                        f"错失时钟: {diagnostics['deadline_misses']} | "
                        f"网络溢出: {diagnostics['ring_overflow']} | "
                        f"TCP错误: {diagnostics['tcp_errors']}"
                    )
                    sys.stdout.write(status_line)
                    sys.stdout.flush()
                    
                    frames_count = 0
                    last_time = current_time
                    
        except KeyboardInterrupt:
            print("\n\n[!] 已手动停止监控。")
            sys.exit(0)
        except Exception as e:
            print(f"\n[!] 连接失败或发生错误: {e}")
            print(f"[*] 5秒后尝试重新连接...")
            time.sleep(5)
        finally:
            sock.close()

if __name__ == "__main__":
    monitor_tcp()
