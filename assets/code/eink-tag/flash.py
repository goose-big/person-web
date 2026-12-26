# -*- coding: utf-8 -*-
"""一键刷写脚本: 将本目录程序写入 ESP32-C3 开发板
用法: python flash.py COM10   (COM10 换成实际串口号)
"""
import glob
import os
import subprocess
import sys

PORT = sys.argv[1] if len(sys.argv) > 1 else input("请输入串口号(如 COM10): ").strip()

def run(cmd, check=True):
    print(">", cmd)
    r = subprocess.run(cmd, shell=True)
    if check and r.returncode != 0:
        print("!! 命令失败: %s" % cmd)
        sys.exit(1)

print("=== 开始刷写 ESP32-C3 (端口 %s) ===" % PORT)

# 1) 上传主程序与驱动
run('python -m mpremote connect %s cp main.py :main.py' % PORT)
run('python -m mpremote connect %s cp epd42.py :epd42.py' % PORT)

# 2) 创建 frames42 目录 (已存在则忽略)
run('python -m mpremote connect %s mkdir frames42' % PORT, check=False)

# 3) 上传全部帧文件
for f in sorted(glob.glob(os.path.join("frames42", "*.raw"))):
    name = os.path.basename(f)
    run('python -m mpremote connect %s cp "%s" :frames42/%s' % (PORT, f.replace("\\", "/"), name))

print("=== 刷写完成! 请按开发板 RST 键或重新上电 ===")
print("预期效果: 显示感谢文字(约15秒刷新) -> 停留3秒 -> 黑/白/黑闪屏 -> 回到文字保持")
