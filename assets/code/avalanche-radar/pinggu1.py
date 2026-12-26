"""
pinggu1.py
==========
基于五因子风险模型 + 坡度加权的综合雪崩风险评估。
height 改为实时计算: z_lidar - z_mmwave (LiDAR表面到mmWave穿透层的垂直距离)

五因子风险公式 (0~1):
  risk = 0.30 * is_danger
       + 0.20 * norm(height)          # height = z_lidar - z_mmwave
       + 0.20 * norm(lidar_z)
       + 0.10 * norm(1 - |mmwave_z|)
       + 0.20 * norm(slope_angle)

输出: risk_scored_slope.csv

用法:
  python pinggu1.py
"""

import os
import sys
import numpy as np
import pandas as pd
from scipy.spatial import cKDTree
from scipy.stats import pearsonr

# =========================================================================
# USER SETTINGS
# =========================================================================
DATA_DIR    = r'C:\Users\Administrator\Desktop\brain-test\dakeng4'
MMWAVE_FILE = 'mmwave_completed.csv'
LIDAR_FILE  = 'lidar_processed.csv'
OUTPUT_FILE = 'risk_model4.csv'

K_NEIGHBORS = 15

# 五因子风险权重 (总和 = 1.0)
W_DANGER    = 0.30
W_HEIGHT    = 0.20
W_LIDAR_Z   = 0.20
W_PENETRATE = 0.10
W_SLOPE     = 0.20

# =========================================================================
# 工具函数
# =========================================================================

def minmax_norm(arr):
    mn, mx = np.min(arr), np.max(arr)
    if mx - mn < 1e-12:
        return np.zeros_like(arr)
    return (arr - mn) / (mx - mn)

def compute_slope_angles(x, y, z, k=K_NEIGHBORS):
    """
    使用局部邻域 PCA 计算每个点的坡度角 (度)

    算法:
      1. 对每个点，找到 k 个最近邻
      2. 用 SVD 拟合局部平面
      3. 坡度角 = arccos(|n_z|) * 180/pi
         其中 n_z 是法向量的 z 分量

    返回: slope_angles (degrees, 0~90)
    """
    n = len(x)
    pts = np.column_stack([x, y, z])

    print(f'  Building KD-Tree for {n} points ... ', end='', flush=True)
    tree = cKDTree(pts)
    print('DONE')

    print(f'  Querying {k} nearest neighbors per point ... ', end='', flush=True)
    distances, indices = tree.query(pts, k=k)
    print('DONE')

    slope_angles = np.zeros(n, dtype=float)

    print(f'  Computing local plane normals ...')
    report_step = max(1, n // 10)

    for i in range(n):
        neighbor_idx = indices[i]
        neighbor_pts = pts[neighbor_idx]

        centroid = np.mean(neighbor_pts, axis=0)
        centered = neighbor_pts - centroid

        U, S, Vt = np.linalg.svd(centered, full_matrices=False)
        normal = Vt[-1, :]

        if normal[2] < 0:
            normal = -normal

        nz = np.abs(normal[2])
        nz = np.clip(nz, -1.0, 1.0)
        angle_rad = np.arccos(nz)
        slope_angles[i] = np.degrees(angle_rad)

        if (i + 1) % report_step == 0:
            pct = 100.0 * (i + 1) / n
            print(f'    {pct:.0f}% ({i+1}/{n}) ... '
                  f'slope range [{slope_angles[:i+1].min():.1f}, '
                  f'{slope_angles[:i+1].max():.1f}] deg')

    print(f'  Slope DONE. Range: [{slope_angles.min():.2f}, '
          f'{slope_angles.max():.2f}] deg')
    return slope_angles

def compute_risk(is_danger, height, lidar_z, mmwave_z_abs, slope_deg):
    """
    计算综合雪崩风险分数 (五因子)
    """
    n = len(is_danger)

    score_danger    = is_danger.astype(float)
    score_height    = minmax_norm(height)
    score_lidar_z   = minmax_norm(lidar_z)

    depth_max = np.max(mmwave_z_abs)
    depth_min = np.min(mmwave_z_abs)
    if depth_max - depth_min < 1e-12:
        score_penetrate = np.zeros(n)
    else:
        score_penetrate = 1.0 - (mmwave_z_abs - depth_min) / (depth_max - depth_min)

    score_slope = minmax_norm(slope_deg)

    risk = (W_DANGER    * score_danger +
            W_HEIGHT    * score_height +
            W_LIDAR_Z   * score_lidar_z +
            W_PENETRATE * score_penetrate +
            W_SLOPE     * score_slope)

    risk = np.clip(risk, 0.0, 1.0)

    return risk, score_danger, score_height, score_lidar_z, score_penetrate, score_slope

def classify_risk(risk):
    cls = np.full(len(risk), 'low', dtype=object)
    cls[risk >= 0.3] = 'medium'
    cls[risk >= 0.6] = 'high'
    cls[risk >= 0.8] = 'critical'
    cls[risk == 1.0] = 'max'
    return cls

# =========================================================================
# 主流程
# =========================================================================

if __name__ == '__main__':
    print('========== Avalanche Risk Scorer (Slope-Weighted) ==========')
    print(f'  Weights: danger={W_DANGER} height={W_HEIGHT} '
          f'lidar_z={W_LIDAR_Z} penetrate={W_PENETRATE} slope={W_SLOPE}')
    print(f'  K-Neighbors for PCA: {K_NEIGHBORS}')
    print()

    mm_path = os.path.join(DATA_DIR, MMWAVE_FILE)
    ld_path = os.path.join(DATA_DIR, LIDAR_FILE)

    for p in [mm_path, ld_path]:
        if not os.path.isfile(p):
            print(f'[ERROR] File not found: {p}')
            sys.exit(1)

    print(f'Loading: {MMWAVE_FILE} ... ', end='', flush=True)
    mm = pd.read_csv(mm_path)
    print(f'{len(mm)} rows | cols: {list(mm.columns)}')

    print(f'Loading: {LIDAR_FILE}  ... ', end='', flush=True)
    ld = pd.read_csv(ld_path)
    print(f'{len(ld)} rows | cols: {list(ld.columns)}')

    nm, nl = len(mm), len(ld)
    print(f'  mmWave={nm} rows, LiDAR={nl} rows')

    is_danger = ld['is_danger'].to_numpy(dtype=int)
    lidar_z   = ld['z'].to_numpy(dtype=float)
    lidar_x   = ld['x'].to_numpy(dtype=float)
    lidar_y   = ld['y'].to_numpy(dtype=float)

    mm_x       = mm['x'].to_numpy(dtype=float)
    mm_y       = mm['y'].to_numpy(dtype=float)
    mm_z       = mm['z_mmwave'].to_numpy(dtype=float)
    mm_pts     = np.column_stack([mm_x, mm_y])
    lidar_pts  = np.column_stack([lidar_x, lidar_y])

    print(f'  Matching {nl} LiDAR points to {nm} mmWave points via KDTree ... ', end='', flush=True)
    tree = cKDTree(mm_pts)
    dist, idx = tree.query(lidar_pts, k=1)
    print('DONE')

    mmwave_z_raw = mm_z[idx]
    mmwave_z_abs = np.abs(mmwave_z_raw)
    height       = lidar_z - mmwave_z_raw

    n = nl
    print(f'  Processed: {n} points (all LiDAR preserved)')

    print(f'\n  height = z_lidar - z_mmwave  computed: '
          f'[{height.min():.4f}, {height.max():.4f}] m')

    print(f'\n========== Step 1: Computing Slope Angles ==========')
    slope_deg = compute_slope_angles(lidar_x, lidar_y, lidar_z, k=K_NEIGHBORS)

    print(f'\n========== Step 2: Computing Risk Scores ==========')
    print(f'Computing risk scores for {n} points ... ', end='', flush=True)
    risk, s1, s2, s3, s4, s5 = compute_risk(
        is_danger, height, lidar_z, mmwave_z_abs, slope_deg
    )
    risk_class = classify_risk(risk)
    print('DONE')

    n_critical = np.sum(risk_class == 'critical') + np.sum(risk_class == 'max')
    n_high     = np.sum(risk_class == 'high')
    n_medium   = np.sum(risk_class == 'medium')
    n_low      = np.sum(risk_class == 'low')

    print(f'\n========== Risk Distribution ==========')

    def bar(label, count, pct):
        bar_str = chr(9608) * max(1, int(pct / 2))
        print(f'  {label:<10s} {count:>6d} ({pct:5.1f}%)  {bar_str}')

    bar('CRITICAL', n_critical, 100*n_critical/n)
    bar('HIGH',    n_high,     100*n_high/n)
    bar('MEDIUM',  n_medium,   100*n_medium/n)
    bar('LOW',     n_low,      100*n_low/n)

    print(f'\n  Risk score: [{risk.min():.4f}, {risk.max():.4f}]')
    print(f'  Mean: {risk.mean():.4f}  Median: {np.median(risk):.4f}  Std: {risk.std():.4f}')

    print(f'\n  Slope angle (deg): [{slope_deg.min():.2f}, {slope_deg.max():.2f}]')
    print(f'  Slope mean: {slope_deg.mean():.2f} deg  median: {np.median(slope_deg):.2f} deg')

    print(f'\n  Sub-score statistics:')
    print(f'    danger     mean={s1.mean():.3f}  max={s1.max():.1f}')
    print(f'    height     mean={s2.mean():.3f}  max={s2.max():.3f}')
    print(f'    lidar_z    mean={s3.mean():.3f}  max={s3.max():.3f}')
    print(f'    penetrate  mean={s4.mean():.3f}  max={s4.max():.3f}')
    print(f'    slope      mean={s5.mean():.3f}  max={s5.max():.3f}')

    if n > 1:
        print(f'\n  Pearson correlation with risk_score:')
        for name, arr in [('danger', s1), ('height', s2), ('lidar_z', s3),
                          ('penetrate', s4), ('slope', s5)]:
            r, p = pearsonr(risk, arr)
            stars = '***' if p < 0.001 else ('**' if p < 0.01 else ('*' if p < 0.05 else ''))
            print(f'    {name:<12s} r={r:+.4f}  p={p:.4f} {stars}')

    print(f'=========================================\n')

    df_out = pd.DataFrame({
        'x':                  lidar_x,
        'y':                  lidar_y,
        'z_lidar':            lidar_z,
        'z_mmwave':           mmwave_z_raw,
        'height_above_ground': np.round(height, 6),
        'is_danger':          is_danger,
        'slope_deg':          np.round(slope_deg, 2),
        'risk_score':         np.round(risk, 6),
        'risk_class':         risk_class,
        'sub_danger':         np.round(s1, 4),
        'sub_height':         np.round(s2, 4),
        'sub_lidar_z':        np.round(s3, 4),
        'sub_penetrate':      np.round(s4, 4),
        'sub_slope':          np.round(s5, 4),
    })

    out_path = os.path.join(DATA_DIR, OUTPUT_FILE)
    df_out.to_csv(out_path, index=False, encoding='utf-8-sig')
    print(f'Output: {out_path}')
    print(f'  Columns: {list(df_out.columns)}')
    print(f'  height = z_lidar - z_mmwave  (realtime computed)')
    print(f'  New column "slope_deg": slope angle in degrees')
    print(f'  New column "sub_slope": normalized slope risk sub-score')