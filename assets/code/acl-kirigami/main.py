# -*- coding: utf-8 -*-
"""
Kirigami 柔性传感贴片 —— 电脑端实时可视化程序
================================================
功能：
  1. 连接 ESP32 热点(AP) 上的 TCP Server，实时接收数据流；
  2. 用折线图实时显示 PVDF 波形(GPIO34) 与 HX711 压力值；
  3. 可一键录制，把数据导出为 CSV 存档。

数据协议(与 ESP32 端一致)：
  包头：#fs,<采样率>\n
  数据：序号,pvdf,hx711\n

运行：双击同目录下的 run.bat
"""

import os
import csv
import sys
import time
import socket
import threading
from datetime import datetime, timedelta
from collections import deque

import numpy as np
import pyqtgraph as pg
from PyQt6 import QtCore, QtGui, QtWidgets


# ============================================================
# 配置（统一放最上方，便于修改）
# ============================================================
ESP32_HOST        = "192.168.4.1"  # ESP32 热点网关地址
ESP32_PORT        = 8080           # 与 ESP32 TCP Server 端口一致
DISPLAY_POINTS    = 2000           # 波形窗口内保留的点数(1kHz 下约 2 秒)
PLOT_REFRESH_MS   = 33             # 界面刷新周期(约 30fps)
RECONNECT_DELAY_S = 3              # 断线后重连间隔(秒)
RECORD_DIR        = "records"      # CSV 存档目录


# ============================================================
# 协议解析
# ============================================================
class DataProtocol:
    """负责把 ESP32 传来的文本行解析成结构化数据。"""
    HEADER_PREFIX = "#fs,"
    FIELD_COUNT   = 3  # 序号,pvdf,hx711

    @staticmethod
    def parse_header(line):
        """若是包头 '#fs,1000' 返回采样率，否则返回 None。"""
        if not line.startswith(DataProtocol.HEADER_PREFIX):
            return None
        try:
            return int(line[len(DataProtocol.HEADER_PREFIX):])
        except ValueError:
            return None

    @staticmethod
    def parse_sample(line):
        """解析 '序号,pvdf,hx711'，成功返回 (seq, pvdf, hx711)，失败返回 None。"""
        parts = line.split(',')
        if len(parts) != DataProtocol.FIELD_COUNT:
            return None
        try:
            return int(parts[0]), int(parts[1]), int(parts[2])
        except ValueError:
            return None


# ============================================================
# TCP 接收线程（独立于 UI，防止界面卡死）
# ============================================================
class TcpReceiver(QtCore.QThread):
    """后台线程：连接 ESP32、按行解析、把数据放进线程安全队列。"""

    statusChanged  = QtCore.pyqtSignal(str, bool)  # (提示文字, 是否已连接)
    headerReceived = QtCore.pyqtSignal(int)        # 采样率
    errorOccurred  = QtCore.pyqtSignal(str)        # 错误信息

    def __init__(self, host, port, parent=None):
        super().__init__(parent)
        self._host = host
        self._port = port
        self._running = False
        self._lock = threading.Lock()
        self._samples = deque()  # 待 UI 取走的样本

    # ---------- 对 UI 提供的接口 ----------
    def drain_samples(self):
        """取出并清空当前缓存的样本(由 UI 线程定时调用)。"""
        with self._lock:
            data = list(self._samples)
            self._samples.clear()
        return data

    def stop(self):
        self._running = False

    # ---------- 线程主体 ----------
    def run(self):
        self._running = True
        while self._running:
            self.statusChanged.emit(
                "正在连接 %s:%d ..." % (self._host, self._port), False)
            sock = None
            try:
                sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                sock.settimeout(1.0)
                sock.connect((self._host, self._port))
                sock.settimeout(1.0)
                self.statusChanged.emit("已连接，接收数据中", True)
                self._recv_loop(sock)
            except Exception as e:
                if self._running:
                    self.errorOccurred.emit(str(e))
            finally:
                if sock is not None:
                    try:
                        sock.close()
                    except Exception:
                        pass

            if not self._running:
                break
            self.statusChanged.emit("%d 秒后重连..." % RECONNECT_DELAY_S, False)
            for _ in range(int(RECONNECT_DELAY_S * 10)):
                if not self._running:
                    break
                time.sleep(0.1)

    def _recv_loop(self, sock):
        buf = b""
        while self._running:
            try:
                chunk = sock.recv(8192)
            except socket.timeout:
                continue  # 无数据也继续检查 _running
            except OSError:
                break
            if not chunk:
                self.statusChanged.emit("连接已断开", False)
                break

            buf += chunk
            # TCP 是字节流，必须自己按换行符切分成行
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.decode("ascii", errors="ignore").strip()
                if not line:
                    continue

                fs = DataProtocol.parse_header(line)
                if fs is not None:
                    self.headerReceived.emit(fs)
                    continue

                sample = DataProtocol.parse_sample(line)
                if sample is None:
                    continue
                with self._lock:
                    self._samples.append(sample)


# ============================================================
# CSV 数据记录
# ============================================================
class DataRecorder:
    """按需把样本写入 CSV 文件（带时间列，文件名按时间命名）。"""

    def __init__(self):
        self._file = None
        self._writer = None
        self._path = None
        self._t0 = None    # 本次录制起始时刻
        self._index = 0    # 已写入行数(用于推算每行时间)

    @property
    def active(self):
        return self._file is not None

    @property
    def count(self):
        return self._index

    def start(self):
        """开始录制：以当前时间命名文件，写入表头。返回文件路径。"""
        os.makedirs(RECORD_DIR, exist_ok=True)
        name = datetime.now().strftime("record_%Y%m%d_%H%M%S.csv")
        self._path = os.path.join(RECORD_DIR, name)
        self._file = open(self._path, "w", newline="", encoding="utf-8")
        self._writer = csv.writer(self._file)
        self._writer.writerow(["time", "seq", "pvdf", "hx711"])
        self._t0 = datetime.now()
        self._index = 0
        return self._path

    def write(self, samples, fs):
        """写入一批样本。时间列 = 起始时刻 + 已写行数/采样率，逐行精确递增。"""
        if self._writer is None:
            return
        for seq, pv, hx in samples:
            if self._t0 is not None and fs > 0:
                t = self._t0 + timedelta(seconds=self._index / float(fs))
            else:
                t = datetime.now()
            self._writer.writerow([t.strftime("%Y-%m-%d %H:%M:%S.%f")[:-3], seq, pv, hx])
            self._index += 1

    def stop(self):
        if self._file is not None:
            self._file.flush()
            self._file.close()
        path = self._path
        self._file = None
        self._writer = None
        self._path = None
        return path



# ============================================================
# 主窗口
# ============================================================
class MainWindow(QtWidgets.QMainWindow):

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Kirigami 柔性传感数据可视化")
        self.resize(1000, 700)

        # ---- 运行时状态 ----
        self.receiver = None
        self.recorder = DataRecorder()
        self.fs = 0                 # 采样率
        self.total = 0              # 累计接收样本数(用于时间轴)
        self.pvdf_buf = deque(maxlen=DISPLAY_POINTS)
        self.hx_buf = deque(maxlen=DISPLAY_POINTS)

        self._build_ui()

        # ---- 界面刷新定时器 ----
        self.timer = QtCore.QTimer(self)
        self.timer.setInterval(PLOT_REFRESH_MS)
        self.timer.timeout.connect(self._on_refresh)
        self.timer.start()

        # ---- 启动时自动连接 ----
        self._start_receiver()

    # ---------- 界面搭建 ----------
    def _build_ui(self):
        central = QtWidgets.QWidget()
        self.setCentralWidget(central)
        root = QtWidgets.QVBoxLayout(central)

        # 顶部控制栏
        bar = QtWidgets.QHBoxLayout()
        self.status_label = QtWidgets.QLabel("未连接")
        self.status_label.setStyleSheet("color:#d32f2f;font-weight:bold;")
        self.fs_label = QtWidgets.QLabel("采样率: -- Hz")
        self.connect_btn = QtWidgets.QPushButton("断开")
        self.record_btn = QtWidgets.QPushButton("开始保存")
        self.clear_btn = QtWidgets.QPushButton("清空")
        self.connect_btn.clicked.connect(self._toggle_connect)
        self.record_btn.clicked.connect(self._toggle_record)
        self.clear_btn.clicked.connect(self._clear_data)

        bar.addWidget(self.status_label)
        bar.addSpacing(16)
        bar.addWidget(self.fs_label)
        bar.addStretch(1)
        bar.addWidget(self.connect_btn)
        bar.addWidget(self.record_btn)
        bar.addWidget(self.clear_btn)
        root.addLayout(bar)

        # ---- 中部：左侧波形 + 右侧实时数值面板 ----
        mid = QtWidgets.QHBoxLayout()
        root.addLayout(mid, stretch=1)

        # 波形区（上下两幅折线图）
        pg.setConfigOptions(antialias=False)
        self.plots = pg.GraphicsLayoutWidget()
        self.plots.setMinimumWidth(500)
        mid.addWidget(self.plots, stretch=1)

        self.pvdf_plot = self.plots.addPlot(title="PVDF 波形 (GPIO34 ADC)")
        self.pvdf_plot.setLabel("left", "ADC 原始值")
        self.pvdf_plot.setLabel("bottom", "时间", units="s")
        self.pvdf_plot.showGrid(x=True, y=True, alpha=0.3)
        self.pvdf_curve = self.pvdf_plot.plot(pen=pg.mkPen("#00b0ff", width=1))

        self.plots.nextRow()
        self.hx_plot = self.plots.addPlot(title="HX711 压力值")
        self.hx_plot.setLabel("left", "计数")
        self.hx_plot.setLabel("bottom", "时间", units="s")
        self.hx_plot.showGrid(x=True, y=True, alpha=0.3)
        self.hx_curve = self.hx_plot.plot(pen=pg.mkPen("#ff9100", width=1))

        # 实时数值面板
        mid.addWidget(self._build_value_panel())

        # 底部：当前录制文件提示
        self.file_label = QtWidgets.QLabel("未录制（点“开始保存”后自动以时间命名 CSV）")
        self.file_label.setStyleSheet("color:#555;")
        self.file_label.setTextInteractionFlags(QtCore.Qt.TextInteractionFlag.TextSelectableByMouse)
        root.addWidget(self.file_label)

    def _build_value_panel(self):
        """构建右侧实时数值面板。"""
        box = QtWidgets.QGroupBox("实时数值")
        box.setFixedWidth(240)
        form = QtWidgets.QFormLayout(box)
        form.setLabelAlignment(QtCore.Qt.AlignmentFlag.AlignRight)
        form.setSpacing(8)

        mono = QtGui.QFont("Consolas")
        mono.setPointSize(12)
        mono.setBold(True)

        def add_row(title, color="#00b0ff"):
            val = QtWidgets.QLabel("--")
            val.setFont(mono)
            val.setStyleSheet("color:%s;" % color)
            form.addRow(title, val)
            return val

        self.val_fs        = add_row("采样率:")
        self.val_pvdf      = add_row("当前 PVDF:")
        self.val_hx        = add_row("当前 HX711:", "#ff9100")
        self.val_pvdf_min  = add_row("PVDF 最小:", "#888888")
        self.val_pvdf_max  = add_row("PVDF 最大:", "#888888")
        self.val_pvdf_avg  = add_row("PVDF 均值:", "#888888")
        self.val_points    = add_row("窗口点数:", "#888888")
        self.val_total     = add_row("累计接收:", "#888888")
        self.val_record    = add_row("已保存行数:", "#2e7d32")
        return box


    # ---------- 连接控制 ----------
    def _start_receiver(self):
        self.receiver = TcpReceiver(ESP32_HOST, ESP32_PORT)
        self.receiver.statusChanged.connect(self._on_status)
        self.receiver.headerReceived.connect(self._on_header)
        self.receiver.errorOccurred.connect(
            lambda msg: self._on_status("连接错误: " + msg, False))
        self.receiver.start()
        self.connect_btn.setText("断开")

    def _toggle_connect(self):
        if self.receiver is not None and self.receiver.isRunning():
            self.receiver.stop()
            self.receiver.wait(2000)
            self.receiver = None
            self.connect_btn.setText("连接")
            self._on_status("已停止", False)
        else:
            self._start_receiver()

    # ---------- 保存控制 ----------
    def _toggle_record(self):
        if self.recorder.active:
            path = self.recorder.stop()
            rows = self.recorder.count
            self.record_btn.setText("开始保存")
            self.file_label.setText("已保存 %d 行 → %s" % (rows, path))
            self.val_record.setText("--")
        else:
            path = self.recorder.start()
            self.record_btn.setText("结束保存")
            self.file_label.setText("正在保存: " + path)
            self._on_status("保存中", True)

    def _clear_data(self):
        self.pvdf_buf.clear()
        self.hx_buf.clear()
        self.total = 0
        self.pvdf_curve.clear()
        self.hx_curve.clear()

    # ---------- 信号回调 ----------
    def _on_status(self, text, connected):
        self.status_label.setText(text)
        self.status_label.setStyleSheet(
            "color:%s;font-weight:bold;" % ("#2e7d32" if connected else "#d32f2f"))

    def _on_header(self, fs):
        self.fs = fs
        self.fs_label.setText("采样率: %d Hz" % fs)
        self.val_fs.setText("%d Hz" % fs)

    # ---------- 界面刷新 ----------
    def _on_refresh(self):
        samples = self.receiver.drain_samples() if self.receiver else []
        if samples:
            for _, pv, hx in samples:
                self.pvdf_buf.append(pv)
                self.hx_buf.append(hx)
            self.total += len(samples)
            # 面板：显示最新一条数值
            self.val_pvdf.setText(str(samples[-1][1]))
            self.val_hx.setText(str(samples[-1][2]))
            if self.recorder.active:
                self.recorder.write(samples, self.fs)
                self.val_record.setText(str(self.recorder.count))

        n = len(self.pvdf_buf)
        if n == 0:
            return

        # 时间轴：以采样率为基准换算成秒
        if self.fs > 0:
            start = max(0, self.total - n)
            x = np.arange(start, start + n) / float(self.fs)
        else:
            x = np.arange(n)
        arr = np.fromiter(self.pvdf_buf, dtype=float, count=n)
        self.pvdf_curve.setData(x, arr)
        self.hx_curve.setData(x, np.fromiter(self.hx_buf, dtype=float, count=n))

        # 面板：窗口统计
        self.val_pvdf_min.setText("%.0f" % arr.min())
        self.val_pvdf_max.setText("%.0f" % arr.max())
        self.val_pvdf_avg.setText("%.1f" % arr.mean())
        self.val_points.setText(str(n))
        self.val_total.setText(str(self.total))

    # ---------- 关闭处理 ----------
    def closeEvent(self, event):
        if self.recorder.active:
            self.recorder.stop()
        if self.receiver is not None:
            self.receiver.stop()
            self.receiver.wait(2000)
        event.accept()


def main():
    app = QtWidgets.QApplication(sys.argv)
    win = MainWindow()
    win.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
