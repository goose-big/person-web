"""
complete_mmwave.py
==================
读取 lidar_model2.csv 和 mmwave_model2.csv，
对毫米波雷达数据进行自动补齐：在激光雷达每个(x,y)坐标上，
通过空间插值算法估计对应的毫米波雷达 z 值，
导出补齐后的毫米波雷达数据，并绘制散点图。

补齐算法：
  1. 线性插值 (LinearNDInterpolator) —— 用于毫米波数据凸包内部的点
  2. 最近邻外推 (NearestNDInterpolator) —— 用于凸包外部的点
  两步策略保证所有 LiDAR 点位都有毫米波 z 估计值。
"""

import os
import sys
import numpy as np
import pandas as pd
from scipy.interpolate import LinearNDInterpolator, NearestNDInterpolator
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

# =========================================================================
# 配置
# =========================================================================
DATA_DIR = os.path.dirname(os.path.abspath(__file__))
LIDAR_FILE = 'lidar_processed.csv'
MMWAVE_FILE = 'mmwave_processed.csv'
OUTPUT_FILE = 'mmwave_completed.csv'
PLOT_FILE = 'scatter_comparison.png'

# =========================================================================
# 1. 读取数据
# =========================================================================
print('=' * 60)
print('步骤1: 读取数据')
print('=' * 60)

lidar = pd.read_csv(os.path.join(DATA_DIR, LIDAR_FILE))
mmwave = pd.read_csv(os.path.join(DATA_DIR, MMWAVE_FILE))

print(f'LiDAR 数据点数:   {len(lidar):>8}')
print(f'mmWave 原始点数:  {len(mmwave):>8}')
print(f'LiDAR z 范围:     [{lidar["z"].min():.4f}, {lidar["z"].max():.4f}]')
print(f'mmWave z 范围:    [{mmwave["z"].min():.4f}, {mmwave["z"].max():.4f}]')

# =========================================================================
# 2. 构建插值器
# =========================================================================
print('\n' + '=' * 60)
print('步骤2: 构建空间插值器')
print('=' * 60)

mmwave_xy = mmwave[['x', 'y']].values
mmwave_z = mmwave['z'].values

# 线性插值器（适用于凸包内部）
linear_interp = LinearNDInterpolator(mmwave_xy, mmwave_z)

# 最近邻插值器（适用于凸包外部外推）
nearest_interp = NearestNDInterpolator(mmwave_xy, mmwave_z)

print(f'插值器已就绪，基于 {len(mmwave)} 个 mmWave 已知点')

# =========================================================================
# 3. 对 LiDAR 每个点进行 mmWave z 值估计
# =========================================================================
print('\n' + '=' * 60)
print('步骤3: 执行补齐（线性插值 + 最近邻外推）')
print('=' * 60)

lidar_xy = lidar[['x', 'y']].values

# 第一步：线性插值
z_linear = linear_interp(lidar_xy)

# 第二步：对 NaN（凸包外部）用最近邻填补
nan_mask = np.isnan(z_linear)
n_nan = nan_mask.sum()
print(f'线性插值覆盖点数: {len(lidar) - n_nan}')
print(f'需最近邻外推点数: {n_nan}')

if n_nan > 0:
    z_linear[nan_mask] = nearest_interp(lidar_xy[nan_mask])

z_mmwave_completed = z_linear

print(f'补齐完成，所有 {len(z_mmwave_completed)} 个点均获得 mmWave z 估计值')
print(f'补齐后 mmWave z 范围: [{z_mmwave_completed.min():.4f}, {z_mmwave_completed.max():.4f}]')

# =========================================================================
# 4. 导出补齐后的毫米波雷达数据
# =========================================================================
print('\n' + '=' * 60)
print('步骤4: 导出补齐数据')
print('=' * 60)

df_completed = pd.DataFrame({
    'x': lidar['x'],
    'y': lidar['y'],
    'z_lidar': lidar['z'],
    'z_mmwave': z_mmwave_completed
})
output_path = os.path.join(DATA_DIR, OUTPUT_FILE)
df_completed.to_csv(output_path, index=False)
print(f'已导出: {output_path}')
print(f'文件大小: {os.path.getsize(output_path) / 1024 / 1024:.2f} MB')

# =========================================================================
# 5. 绘制散点图
# =========================================================================
print('\n' + '=' * 60)
print('步骤5: 绘制散点图')
print('=' * 60)

fig, axes = plt.subplots(2, 2, figsize=(16, 14))
fig.suptitle('LiDAR vs mmWave 数据对比', fontsize=16, fontweight='bold')

# --- 图1: LiDAR 原始点云 (x-y 平面，颜色=z) ---
ax1 = axes[0, 0]
sc1 = ax1.scatter(lidar['x'], lidar['y'], c=lidar['z'], s=0.2, cmap='viridis', alpha=0.6)
ax1.set_xlabel('X (m)')
ax1.set_ylabel('Y (m)')
ax1.set_title(f'LiDAR 原始点云 ({len(lidar)} 点)')
ax1.set_aspect('equal')
plt.colorbar(sc1, ax=ax1, label='LiDAR Z (m)')

# --- 图2: mmWave 原始点 + 补齐后点 ---
ax2 = axes[0, 1]
# 补齐后采样绘制（数据量太大，均匀采样）
sample_step = max(1, len(df_completed) // 5000)
df_sample = df_completed.iloc[::sample_step]
sc2 = ax2.scatter(df_sample['x'], df_sample['y'], c=df_sample['z_mmwave'],
                  s=0.5, cmap='plasma', alpha=0.5, label=f'补齐 (采样 {len(df_sample)} 点)')
ax2.scatter(mmwave['x'], mmwave['y'], c='red', s=15, marker='o',
            edgecolors='black', linewidths=0.3, label=f'原始 mmWave ({len(mmwave)} 点)', zorder=5)
ax2.set_xlabel('X (m)')
ax2.set_ylabel('Y (m)')
ax2.set_title('mmWave 补齐数据 + 原始点')
ax2.set_aspect('equal')
ax2.legend(loc='upper right', fontsize=8)
plt.colorbar(sc2, ax=ax2, label='mmWave Z (m)')

# --- 图3: 3D 视图 ---
ax3 = axes[1, 0]
ax3 = fig.add_subplot(2, 2, 3, projection='3d')
# LiDAR 采样
sample_3d = max(1, len(lidar) // 3000)
sc3a = ax3.scatter(lidar['x'].iloc[::sample_3d],
                   lidar['y'].iloc[::sample_3d],
                   lidar['z'].iloc[::sample_3d],
                   c=lidar['z'].iloc[::sample_3d], s=0.3, cmap='viridis', alpha=0.5, label='LiDAR')
# mmWave 补齐采样
sc3b = ax3.scatter(df_sample['x'], df_sample['y'], df_sample['z_mmwave'],
                   c='red', s=0.5, alpha=0.4, label='mmWave 补齐')
# mmWave 原始点
ax3.scatter(mmwave['x'], mmwave['y'], mmwave['z'],
            c='blue', s=20, marker='^', edgecolors='black',
            linewidths=0.5, label=f'mmWave 原始', zorder=10)
ax3.set_xlabel('X (m)')
ax3.set_ylabel('Y (m)')
ax3.set_zlabel('Z (m)')
ax3.set_title('3D 对比视图')
ax3.legend(loc='upper left', fontsize=7)

# --- 图4: z值分布直方图 ---
ax4 = axes[1, 1]
ax4.hist(lidar['z'], bins=80, alpha=0.5, label='LiDAR z', color='green', density=True)
ax4.hist(z_mmwave_completed, bins=80, alpha=0.5, label='mmWave z (补齐)', color='red', density=True)
ax4.hist(mmwave['z'], bins=20, alpha=0.7, label='mmWave z (原始)', color='blue', density=True)
ax4.set_xlabel('Z (m)')
ax4.set_ylabel('概率密度')
ax4.set_title('Z 值分布对比')
ax4.legend()

plt.tight_layout()
plot_path = os.path.join(DATA_DIR, PLOT_FILE)
plt.savefig(plot_path, dpi=150, bbox_inches='tight')
plt.close()
print(f'散点图已保存: {plot_path}')

# =========================================================================
# 6. 统计摘要
# =========================================================================
print('\n' + '=' * 60)
print('步骤6: 统计摘要')
print('=' * 60)
print(f'{"指标":<20} {"LiDAR":>12} {"mmWave原始":>12} {"mmWave补齐":>12}')
print('-' * 60)
print(f'{"点数":<20} {len(lidar):>12} {len(mmwave):>12} {len(z_mmwave_completed):>12}')
print(f'{"z 最小值":<20} {lidar["z"].min():>12.4f} {mmwave["z"].min():>12.4f} {z_mmwave_completed.min():>12.4f}')
print(f'{"z 最大值":<20} {lidar["z"].max():>12.4f} {mmwave["z"].max():>12.4f} {z_mmwave_completed.max():>12.4f}')
print(f'{"z 均值":<20} {lidar["z"].mean():>12.4f} {mmwave["z"].mean():>12.4f} {z_mmwave_completed.mean():>12.4f}')
print(f'{"z 标准差":<20} {lidar["z"].std():>12.4f} {mmwave["z"].std():>12.4f} {z_mmwave_completed.std():>12.4f}')
print('=' * 60)
print('全部完成！')