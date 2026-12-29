import socket
import struct
import sqlite3
import os
import time
import threading

# ==========================================
# 配置参数
# ==========================================
PORT = 12345
BIND_IP = '0.0.0.0'

# 3 个独立的数据库文件名
DB_FILES = {
    0: "normal_foot_data.db",
    1: "abnormal_foot_data.db",
    2: "replace_foot_data.db"
}

# 全局控制变量
current_db_index = None  # 当前正在录制的数据库索引 (None 代表暂停/未开始)
running = True
sock = None

def init_db(db_path):
    """初始化指定的数据库"""
    conn = sqlite3.connect(db_path)
    cursor = conn.cursor()
    cursor.execute('''
        CREATE TABLE IF NOT EXISTS raw_records (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp REAL,
            ch0_volt REAL, ch1_volt REAL, ch2_volt REAL, 
            ch3_volt REAL, ch4_volt REAL, ch5_volt REAL
        )
    ''')
    conn.commit()
    conn.close()
    print(f"【系统】数据库已准备完毕: {os.path.abspath(db_path)}")

def console_menu():
    """控制台交互菜单"""
    global current_db_index, running

    while running:
        print("\n" + "="*50)
        print(" 【足部数据独立采集控制台】")
        print(" [0] -> 开始/继续 录制【0-正常步行】(写入 normal_foot_data.db)")
        print(" [1] -> 开始/继续 录制【1-异常步态】(写入 abnormal_foot_data.db)")
        print(" [2] -> 开始/继续 录制【2-材料失效】(写入 replace_foot_data.db)")
        print(" [s] -> 暂停当前录制")
        print(" [q] -> 退出采集系统")
        print("="*50)

        choice = input("请输入指令并按回车: ").strip().lower()

        if choice in ['0', '1', '2']:
            idx = int(choice)
            # 初始化对应的数据库
            init_db(DB_FILES[idx])
            # 切换写入目标
            current_db_index = idx
            print(f"\n>>> 🔴 [正在录制] 正在向【{DB_FILES[idx]}】高频写入数据...")
            print(">>> 提示：测试完毕后，随时输入 [s] 并回车可暂停录制。")

        elif choice == 's':
            current_db_index = None
            print("\n>>> ⏸️ [已暂停] 数据录制已暂停。")

        elif choice == 'q':
            print("\n正在安全退出系统...")
            running = False
            if sock:
                sock.close()
            break
        else:
            print("无效指令，请重新输入。")

def start_udp_listener():
    """后台高频接收并写入数据库线程"""
    global current_db_index, running, sock

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        sock.bind((BIND_IP, PORT))
    except Exception as e:
        print(f"绑定端口失败: {e}")
        running = False
        return

    sock.settimeout(0.5)

    # 建立数据库连接缓存，避免频繁 open/close
    connections = {i: sqlite3.connect(DB_FILES[i], check_same_thread=False) for i in DB_FILES}
    cursors = {i: connections[i].cursor() for i in connections}

    write_counters = {0: 0, 1: 0, 2: 0}

    while running:
        try:
            data, addr = sock.recvfrom(1024)
            # 只有当处于录制状态（current_db_index 不为 None）时才处理数据
            if current_db_index is not None:
                # 兼容 26 字节旧协议与 34 字节新协议（zubuyali-2：前 26 字节结构相同）
                if (len(data) == 26 or len(data) >= 34) and data[0:2] == b'\xaa\xbb':
                    volts = list(struct.unpack('<6f', data[2:26]))

                    # 过滤悬空无接触数据 (防噪声)
                    if max(volts) < 0.05:
                        continue

                    idx = current_db_index
                    current_time = time.time()

                    # 写入当前选中的数据库
                    cursors[idx].execute('''
                        INSERT INTO raw_records (timestamp, ch0_volt, ch1_volt, ch2_volt, ch3_volt, ch4_volt, ch5_volt
                        ) VALUES (?, ?, ?, ?, ?, ?, ?)
                    ''', (current_time, *volts))

                    write_counters[idx] += 1
                    # 每 15 帧数据提交一次事务，防止写盘太频繁导致丢包
                    if write_counters[idx] % 15 == 0:
                        connections[idx].commit()

        except socket.timeout:
            continue
        except Exception as e:
            if running:
                print(f"\n【接收出错】: {e}")

    # 退出时提交所有未保存的数据并关闭连接
    for i in connections:
        try:
            connections[i].commit()
            connections[i].close()
        except:
            pass

if __name__ == '__main__':
    # 启动后台 UDP 接收与写入线程
    db_thread = threading.Thread(target=start_udp_listener)
    db_thread.daemon = True
    db_thread.start()

    # 启动前台菜单控制
    console_menu()