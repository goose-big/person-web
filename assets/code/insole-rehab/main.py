import sys
import socket
import struct
import os
import numpy as np
from PyQt6.QtWidgets import QApplication, QMainWindow, QWidget, QHBoxLayout, QVBoxLayout, QLabel, QFrame
from PyQt6.QtCore import QThread, pyqtSignal, Qt
from PyQt6.QtGui import QFont, QImage, QPainter
from PIL import Image
import pyqtgraph as pg

# ==========================================
# 全局配置参数
# ==========================================
PORT = 12345
BIND_IP = '0.0.0.0'


# ==========================================
# 1. 异步 UDP 数据接收线程
# ==========================================
class UdpReceiver(QThread):
    data_received = pyqtSignal(list)

    def __init__(self, ip='0.0.0.0', port=12345):
        super().__init__()
        self.running = True
        self.ip = ip
        self.port = port
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            self.sock.bind((self.ip, self.port))
        except Exception as e:
            print(f"【接收端】绑定端口 {self.port} 失败: {e}")
            self.running = False
        self.sock.settimeout(0.5)

    def run(self):
        if not self.running: return
        print(f"【接收端】已启动，正在监听 {self.ip}:{self.port}，等待 ESP32-S3 数据...")
        while self.running:
            try:
                data, addr = self.sock.recvfrom(1024)
                if len(data) >= 26 and data[0:2] == b'\xaa\xbb':
                    # 固件发 35 字节扩展包（2 头 + 6×float + 附加字段），只取前 6 路电压
                    values = list(struct.unpack('<6f', data[2:26]))
                    self.data_received.emit(values)
            except socket.timeout:
                continue
            except Exception as e:
                if self.running:
                    print(f"【接收端】读取错误: {e}")

    def stop(self):
        self.running = False
        if self.sock:
            self.sock.close()


# ==========================================
# 2. 动态热力图渲染矩阵生成器
# ==========================================
class HeatmapGenerator:
    def __init__(self, width, height, sigma=45): # 【修改】默认 sigma 从 25 增大到 45，使热力点明显变大、晕染范围更宽
        self.width = width
        self.height = height
        self.sigma = sigma
        self.kernel = self._generate_gaussian_kernel(sigma)
        self.kernel_half = sigma * 2

    def _generate_gaussian_kernel(self, sigma):
        size = sigma * 4 + 1
        x = np.arange(0, size, 1, float)
        y = x[:, np.newaxis]
        x0 = y0 = size // 2
        g = np.exp(-4 * np.log(2) * ((x - x0) ** 2 + (y - y0) ** 2) / (sigma ** 2))
        return g

    def generate_heatmap(self, positions, weights):
        heatmap = np.zeros((self.height, self.width), dtype=np.float32)
        for i, (x, y) in enumerate(positions):
            w = weights[i]
            if w <= 0: continue

            x, y = int(x), int(y)
            x_start = max(0, x - self.kernel_half)
            x_end = min(self.width, x + self.kernel_half)
            y_start = max(0, y - self.kernel_half)
            y_end = min(self.height, y + self.kernel_half)

            k_x_start = self.kernel_half - (x - x_start)
            k_x_end = k_x_start + (x_end - x_start)
            k_y_start = self.kernel_half - (y - y_start)
            k_y_end = k_y_start + (y_end - y_start)

            heatmap[y_start:y_end, x_start:x_end] += self.kernel[k_y_start:k_y_end, k_x_start:k_x_end] * w
        return heatmap


# ==========================================
# 3. 足底热力映射主窗口
# ==========================================
class FootHeatmapWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("足底六点压强实时热力映射系统 (接收ESP32真实数据)")

        # 设定窗口比例（基于 1181x2319 原图等比缩小）
        self.orig_img_w = 1181
        self.orig_img_h = 2319
        display_scale = 0.35
        self.disp_w = int(self.orig_img_w * display_scale)
        self.disp_h = int(self.orig_img_h * display_scale)

        self.resize(self.disp_w + 300, self.disp_h + 40)

        # ==========================================
        # 物理转化核心参数配置
        # ==========================================
        self.Vcc = 3.3  # ESP32-S3 参考电压
        self.R0 = 10.0  # 分压电阻：10 kΩ
        self.p1 = 17.0  # 直径 6mm 估算的斜率 p1
        self.p2 = -0.05  # 截距 p2
        self.area = 2.83e-5  # 6mm 直径的有效受力面积 (m^2)

        # 【修改】为每个传感器通道定义各自的满量程极限 (用于热力图色彩归一化)
        # 通道：0(第一跖骨), 1(偏外侧中足), 2(二/三跖骨), 3(足弓舟骨), 4(足跟内侧), 5(足跟外侧)
        # 对应：1和4范围 0-100 kPa; 5范围 0-250 kPa; 6范围 0-400 kPa;
        # 未提及的2、3通道维持中值
        self.channel_max_pressures = np.array([
            100.0,   # 通道 0 (对应传感器 1: 第一跖骨)
            1200.0,  # 通道 1 (对应传感器 2)
            1200.0,  # 通道 2 (对应传感器 3)
            100.0,   # 通道 3 (对应传感器 4: 足弓舟骨)
            250.0,   # 通道 4 (对应传感器 5: 足跟内侧)
            400.0    # 通道 5 (对应传感器 6: 足跟外侧)
        ])

        # 修正坐标映射
        self.orig_sensor_pos = np.array([
            [760, 2319 - 800],  # 通道 0 (IO4): 第一跖骨头
            [380, 2319 - 1180],  # 通道 1 (IO5): 第五跖骨基底部 / 外侧中足
            [700, 2319 - 1305],  # 通道 2 (IO6): 第二/三跖骨头区域
            [480, 2319 - 1430],  # 通道 3 (IO7): 足弓/足底舟骨区域
            [510, 2319 - 1950],  # 通道 4 (IO8): 足跟内侧
            [680, 2319 - 1950]  # 通道 5 (IO2): 足跟外侧
        ])

        self.disp_sensor_pos = (self.orig_sensor_pos * display_scale).astype(int)

        self.init_ui()
        self.init_graphics()

        self.receiver = UdpReceiver(ip=BIND_IP, port=PORT)
        self.receiver.data_received.connect(self.update_all)
        self.receiver.start()

    def init_ui(self):
        """主界面布局 (左图右数)"""
        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        main_layout = QHBoxLayout(central_widget)
        main_layout.setContentsMargins(10, 10, 10, 10)
        main_layout.setSpacing(10)

        # --- 左侧：足底图渲染区域 ---
        left_frame = QFrame()
        left_frame.setFrameShape(QFrame.Shape.StyledPanel)
        left_layout = QVBoxLayout(left_frame)
        left_layout.setContentsMargins(0, 0, 0, 0)

        self.pyqtgraph_widget = pg.GraphicsLayoutWidget()
        left_layout.addWidget(self.pyqtgraph_widget)
        main_layout.addWidget(left_frame, stretch=1)

        # --- 右侧：数值显示边栏 ---
        right_frame = QFrame()
        right_frame.setFrameShape(QFrame.Shape.StyledPanel)
        right_frame.setFixedWidth(280)
        side_layout = QVBoxLayout(right_frame)
        side_layout.setContentsMargins(12, 20, 12, 20)
        side_layout.setSpacing(12)

        title_label = QLabel("硬件实时压强值 (kPa)")
        title_label.setFont(QFont("Microsoft YaHei", 12, QFont.Weight.Bold))
        title_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        side_layout.addWidget(title_label)
        side_layout.addSpacing(10)

        self.value_labels = []
        sensor_names = [
            "1. 第一跖骨\n(1st Metatarsal Head)",
            "2. 偏外侧中足\n(Lateral Midfoot)",
            "3. 二/三跖骨\n(2nd/3rd Metatarsal Head)",
            "4. 足弓舟骨\n(Navicular region)",
            "5. 足跟内侧\n(Medial Heel)",
            "6. 足跟外侧\n(Lateral Heel)"
        ]

        for i in range(6):
            h_layout = QHBoxLayout()

            name_lbl = QLabel(sensor_names[i])
            name_lbl.setFont(QFont("Microsoft YaHei", 9))
            name_lbl.setStyleSheet("color: #444;")
            name_lbl.setWordWrap(True)

            val_lbl = QLabel("---")
            val_lbl.setFont(QFont("Consolas", 11, QFont.Weight.Bold))
            val_lbl.setAlignment(Qt.AlignmentFlag.AlignCenter)
            val_lbl.setFixedSize(85, 30)
            val_lbl.setStyleSheet(
                "color: #777; border: 1px solid #ddd; border-radius: 3px; background-color: #fafafa;")

            h_layout.addWidget(name_lbl, stretch=3)
            h_layout.addWidget(val_lbl, stretch=1)
            side_layout.addLayout(h_layout)
            self.value_labels.append(val_lbl)

        side_layout.addStretch()
        main_layout.addWidget(right_frame)

    def init_graphics(self):
        """配置 PyqtGraph 的绘图层及 ColorMap"""
        self.plot_area = self.pyqtgraph_widget.addPlot()
        self.plot_area.showAxis('left', False)
        self.plot_area.showAxis('bottom', False)
        self.plot_area.setMenuEnabled(False)
        self.plot_area.setMouseEnabled(x=False, y=False)

        img_path = 'footprint.png'
        if os.path.exists(img_path):
            try:
                pil_image = Image.open(img_path).convert('RGBA')
                pil_image = pil_image.resize((self.disp_w, self.disp_h), Image.Resampling.LANCZOS)

                img_data = np.transpose(np.array(pil_image), (1, 0, 2))
                img_data = img_data[:, ::-1, :]

                self.bg_item = pg.ImageItem(img_data)
                self.bg_item.setZValue(0)
                self.plot_area.addItem(self.bg_item)

                self.plot_area.setXRange(0, self.disp_w)
                self.plot_area.setYRange(0, self.disp_h)
            except Exception as e:
                print(f"背景图片加载或缩放失败: {e}")
        else:
            print(f"警告：未找到 {img_path} 背景图。")

        self.heatmap_item = pg.ImageItem()
        self.heatmap_item.setZValue(1)
        self.heatmap_item.setCompositionMode(QPainter.CompositionMode.CompositionMode_Darken)
        self.plot_area.addItem(self.heatmap_item)

        # 【修改】高斯核 sigma 从 25 增大到 45，使每一个热力触点的辐射晕染面积明显扩大
        self.heatmap_gen = HeatmapGenerator(self.disp_w, self.disp_h, sigma=45)

        # 采用浓郁色深映射：低压敏锐，高压全透
        pos = np.array([0.0, 0.1, 0.5, 1.0])
        colors = np.array([
            [0,   0,   0,   0],   # 无压强：完全透明
            [0,   255, 0,   200], # 轻微压强：亮绿色
            [255, 255, 0,   240], # 中等压强：亮黄色
            [255, 0,   0,   255]  # 极限压强：深红色
        ], dtype=np.ubyte)

        self.cmap = pg.ColorMap(pos, colors)
        self.heatmap_item.setLookupTable(self.cmap.getLookupTable(nPts=256))

        # 【修改】因为我们在渲染前将数据等比“归一化”为统一比值（0.0 ~ 1.0），
        # 故色彩图的上限级别设为标准比例区间 [0.0, 1.0] 即可
        self.heatmap_item.setLevels([0.0, 1.0])

    def volt_to_pressure_kpa(self, v_out):
        """物理模型：将电压值(V)转换为压强值(kPa)"""
        if v_out <= 0.05:
            return 0.0
        if v_out >= self.Vcc - 0.05:
            v_out = self.Vcc - 0.05  # 限制上限

        # 1. 计算电导 x (mS)
        x = v_out / (self.R0 * (self.Vcc - v_out))

        # 2. 计算力 F (N)
        f_val = self.p1 * x + self.p2
        f_val = max(0.0, f_val)

        # 3. 压强计算 P = F / A (Pa) 并转化为 kPa
        p_kpa = (f_val / self.area) / 1000.0
        return p_kpa

    def update_all(self, data_list):
        """同步更新侧边栏数值与左侧热力图"""
        # 将接收到的 6 通道电压，转化为物理压强数据(kPa)
        pressure_list = np.array([self.volt_to_pressure_kpa(v) for v in data_list])

        # 1. 更新侧边栏数据，根据各自通道的量程比例来动态调整背景警示色
        for i in range(6):
            val = pressure_list[i]
            self.value_labels[i].setText(f"{val:.1f}")

            # 获取该通道最大量程参考值
            ch_max = self.channel_max_pressures[i]
            ratio = val / ch_max if ch_max > 0 else 0

            # 根据所占其自身量程比例显色
            if ratio < 0.3:
                # 绿色：本通道低压
                self.value_labels[i].setStyleSheet(
                    "color: #1b5e20; background-color: #e8f5e9; border: 1px solid #c8e6c9; border-radius: 3px;"
                )
            elif ratio < 0.7:
                # 橙黄色：本通道中等压强
                self.value_labels[i].setStyleSheet(
                    "color: #e65100; background-color: #fff3e0; border: 1px solid #ffe0b2; border-radius: 3px;"
                )
            else:
                # 深红色：本通道偏高/警报
                self.value_labels[i].setStyleSheet(
                    "color: #b71c1c; background-color: #ffebee; border: 1px solid #ffcdd2; border-radius: 3px;"
                )

        # ==========================================
        # 【修改】热力图归一化映射计算
        # ==========================================
        # 每个通道单独除以自己的量程极限，将实测数据统一缩放到 [0.0, 1.0] 比例，
        # 从而保证即便只有 100 kPa 的传感器 1/4 在全力踩踏时，也可以完美变红
        normalized_weights = np.zeros(6, dtype=np.float32)
        for i in range(6):
            ch_max = self.channel_max_pressures[i]
            if ch_max > 0:
                # 限制比值不超过 1.0 极限
                normalized_weights[i] = min(1.0, pressure_list[i] / ch_max)

        # 使用缩放后的权重和高斯核（扩大至 45）渲染热力阵列
        heatmap_matrix = self.heatmap_gen.generate_heatmap(self.disp_sensor_pos, normalized_weights)
        heatmap_matrix = np.transpose(heatmap_matrix)
        self.heatmap_item.setImage(heatmap_matrix, autoLevels=False)

    def closeEvent(self, event):
        self.receiver.stop()
        self.receiver.wait()
        event.accept()


# ==========================================
# 4. 系统主入口
# ==========================================
if __name__ == '__main__':
    os.environ["QT_AUTO_SCREEN_SCALE_FACTOR"] = "1"

    app = QApplication(sys.argv)
    app.setFont(QFont("Microsoft YaHei", 9))

    window = FootHeatmapWindow()
    window.show()

    sys.exit(app.exec())