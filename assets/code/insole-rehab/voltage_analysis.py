import sqlite3
import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from scipy.stats import gaussian_kde

DB_FILES = {
    0: "normal_foot_data.db",
    1: "abnormal_foot_data.db",  # 姿势不对 (v2过小)
    2: "replace_foot_data.db"  # 足弓塌陷 (v2过大)
}


def load_and_process_v2_ratios():
    """读取三个数据库，计算 v2 占总电压的百分比"""
    data_list = []

    for label, db_file in DB_FILES.items():
        if not os.path.exists(db_file):
            print(f"❌ 错误：未找到数据库文件 {db_file}，请确保完成三组数据的采集！")
            return None

        conn = sqlite3.connect(db_file)
        df = pd.read_sql_query("SELECT * FROM raw_records", conn)
        conn.close()

        if len(df) == 0:
            print(f"⚠️ 警告：【{db_file}】中没有数据，跳过该标签！")
            continue

        volts = df[[f'ch{i}_volt' for i in range(6)]].values
        total_volt = np.sum(volts, axis=1, keepdims=True)

        # 过滤掉悬空/空载帧
        valid_mask = (total_volt > 0.15).flatten()
        volts = volts[valid_mask]
        total_volt = total_volt[valid_mask]

        if len(volts) == 0:
            continue

        # 计算 v2 (通道2) 占总电压的百分比 (%)
        v2_ratio = (volts[:, 2] / total_volt.flatten()) * 100.0

        temp_df = pd.DataFrame({
            'v2_ratio': v2_ratio,
            'true_label': label
        })
        data_list.append(temp_df)
        print(f"成功载入【{db_file}】: 过滤后共 {len(temp_df)} 条有效全触地数据")

    if len(data_list) == 0:
        return None
    return pd.concat(data_list, ignore_index=True)


def safe_kde(data):
    """安全拟合高斯核密度，如果数据无波动，自动注入微小噪声防崩溃"""
    if len(data) <= 5:
        return None
    # 检查方差，如果方差极小或为0（数据完全一样），注入微小的随机抖动
    if np.var(data) < 1e-4:
        data = data + np.random.normal(0, 0.01, size=len(data))
    try:
        return gaussian_kde(data)
    except Exception:
        return None


def find_intersection(kde_a, kde_b, mean_a, mean_b):
    """寻找两条曲线的交点，如果失败则回退到简单的均值中点"""
    if kde_a is None or kde_b is None:
        return (mean_a + mean_b) / 2.0

    low = min(mean_a, mean_b)
    high = max(mean_a, mean_b)
    x = np.linspace(low, high, 1000)

    try:
        y1 = kde_a(x)
        y2 = kde_b(x)
        diff = y1 - y2
        sign_changes = np.where(np.diff(np.sign(diff)))[0]
        if len(sign_changes) > 0:
            return x[sign_changes[len(sign_changes) // 2]]
        return x[np.argmin(np.abs(diff))]
    except Exception:
        return (mean_a + mean_b) / 2.0


def main():
    df = load_and_process_v2_ratios()
    if df is None or len(df) == 0:
        print("未加载到任何有效数据，请检查 `.db` 文件。")
        return

    plt.figure(figsize=(10, 6))
    plt.rcParams['font.sans-serif'] = ['SimHei']
    plt.rcParams['axes.unicode_minus'] = False

    # 提取三组数据
    v0 = df[df['true_label'] == 0]['v2_ratio'].values  # 正常
    v1 = df[df['true_label'] == 1]['v2_ratio'].values  # 姿势不对 (过小)
    v2 = df[df['true_label'] == 2]['v2_ratio'].values  # 足弓塌陷 (过大)

    mean0 = np.mean(v0) if len(v0) > 0 else 25.0
    mean1 = np.mean(v1) if len(v1) > 0 else 10.0
    mean2 = np.mean(v2) if len(v2) > 0 else 45.0

    x_plot = np.linspace(0, 100, 1000)

    # 使用安全拟合函数
    kde0 = safe_kde(v0)
    kde1 = safe_kde(v1)
    kde2 = safe_kde(v2)

    th_low = 15.0
    th_high = 35.0

    # 计算下限阈值
    if len(v1) > 0 and len(v0) > 0:
        th_low = find_intersection(kde1, kde0, mean1, mean0)
        if kde1: plt.plot(x_plot, kde1(x_plot), label=f'走路姿势不对/v2过小 (均值:{mean1:.1f}%)', color='orange', lw=2)

    if len(v0) > 0:
        if kde0: plt.plot(x_plot, kde0(x_plot), label=f'正常状态 (均值:{mean0:.1f}%)', color='green', lw=2)

    # 计算上限阈值
    if len(v0) > 0 and len(v2) > 0:
        th_high = find_intersection(kde0, kde2, mean0, mean2)
        if kde2: plt.plot(x_plot, kde2(x_plot), label=f'足弓塌陷/v2过大 (均值:{mean2:.1f}%)', color='red', lw=2)

    # 绘制双向边界阈值线
    plt.axvline(th_low, color='blue', linestyle='--', label=f'Th Low 下限 ({th_low:.1f}%)')
    plt.axvline(th_high, color='purple', linestyle='-.', label=f'Th High 上限 ({th_high:.1f}%)')

    plt.title("基于 v2 电压受力百分比分布的双向三分类阈值分析 (已修复奇异矩阵报错)")
    plt.xlabel("v2 (第二/三跖骨) 电压占总电压比值 (%)")
    plt.ylabel("概率密度")
    plt.legend()

    print("\n" + "=" * 70)
    print(" 🎯 扁平足鞋垫 v2 百分比双向三分类判定阈值结果")
    print("=" * 70)
    print("【直接写入单片机代码的计算逻辑】：")
    print("  1. 获取 6 个通道的原始电压值 v0 ~ v5")
    print("  2. 计算电压总和：V_sum = v0 + v1 + v2 + v3 + v4 + v5")
    print("  3. 计算 v2 百分比：Ratio_v2 = (v2 / V_sum) * 100.0")
    print(f"  4. 状态判定分界线：")
    print(f"     -> [状态 1: 姿势不对]      范围: Ratio_v2 < {th_low:.1f}%")
    print(f"     -> [状态 0: 正常状态]      范围: {th_low:.1f}% <= Ratio_v2 <= {th_high:.1f}%")
    print(f"     -> [状态 2: 需更换强支撑]  范围: Ratio_v2 > {th_high:.1f}%")
    print("=" * 70 + "\n")

    plt.show()


if __name__ == '__main__':
    main()