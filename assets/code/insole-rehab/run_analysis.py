# -*- coding: utf-8 -*-
"""质检三个 .db 数据并计算 v2 占比双向阈值（voltage_analysis.py 的 CLI 版）。
- 先打印数据质量报告
- 再用 KDE（scipy 可用则用 scipy，否则 numpy 手写）求交点阈值
- 有 matplotlib 则保存曲线图 v2_ratio_analysis.png
结果写入 analysis_result.txt，避免控制台编码问题。
"""
import os, sqlite3, sys, glob
import numpy as np
import pandas as pd

HERE = os.path.dirname(os.path.abspath(__file__))
def find_db(name):
    """优先在脚本所在目录找；找不到就在整个工作区递归找，避免嵌套目录问题。"""
    local = os.path.join(HERE, name)
    if os.path.exists(local):
        return local
    root = os.path.abspath(HERE + os.sep + os.path.pardir + os.sep + os.path.pardir)
    for cand in glob.glob(os.path.join(root, "**", name), recursive=True):
        return cand
    return local
DB_FILES = {
    0: find_db("normal_foot_data.db"),
    1: find_db("abnormal_foot_data.db"),
    2: find_db("replace_foot_data.db"),
}
OUT = []
def log(*s):
    OUT.append(" ".join(str(x) for x in s))

# ---------- 1. 数据质检 ----------
ratio_map = {}
log("=" * 64)
log("【数据质检】")
for label, path in DB_FILES.items():
    if not os.path.exists(path):
        log(f"  库{label}: 文件不存在!")
        continue
    log(f"  库{label} 文件: {path}")
    conn = sqlite3.connect(path)
    tables = [r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type='table'")]
    if "raw_records" not in tables:
        log(f"  库{label}: 空库/无 raw_records 表 (tables={tables})，跳过")
        conn.close()
        continue
    df = pd.read_sql_query("SELECT * FROM raw_records", conn)
    conn.close()
    n = len(df)
    if n == 0:
        log(f"  库{label}: 空库")
        continue
    span = (df["timestamp"].max() - df["timestamp"].min()) / 60.0
    volts = df[[f"ch{i}_volt" for i in range(6)]].values
    total = np.sum(volts, axis=1)
    # 严格稳态过滤：4 个非核心通道全 >0.5V 且 total>1.0V（剔除步态过渡帧）
    valid = (np.min(volts[:, [0, 1, 3, 5]], axis=1) > 0.5) & (total > 1.0)
    v2r = (volts[valid, 2] / total[valid]) * 100.0 if valid.sum() > 0 else np.array([])
    ratio_map[label] = v2r
    ch4 = df["ch4_volt"].values
    ch4_alive = np.mean(ch4) > 0.005 or np.max(ch4) > 0.05
    log(f"  库{label}: 总帧数={n}, 时长={span:.1f}min, 有效全触地帧={int(valid.sum())}")
    log(f"    ch4(H_In): max={ch4.max():.3f}V -> {'有读数 OK' if ch4_alive else '仍接近0(传感器未恢复!)'}")
    if len(v2r) > 0:
        q = np.percentile(v2r, [5, 25, 50, 75, 95])
        log(f"    v2占比 %: 均值={v2r.mean():.1f}  P5={q[0]:.1f} P25={q[1]:.1f} P50={q[2]:.1f} P75={q[3]:.1f} P95={q[4]:.1f}")
    else:
        log(f"    v2占比: 无有效帧(total>0.15)，全悬空/接触不足!")

if len(ratio_map) < 3:
    log("【结论】数据不足三组有效数据，无法计算阈值。请补录缺失库。")
    print("\n".join(OUT))
    open(os.path.join(HERE, "analysis_result.txt"), "w", encoding="utf-8").write("\n".join(OUT))
    sys.exit(0)

# ---------- 2. KDE 阈值 ----------
v0, v1, v2 = ratio_map[0], ratio_map[1], ratio_map[2]
means = {0: (v0.mean() if len(v0) else 0.0), 1: (v1.mean() if len(v1) else 0.0), 2: (v2.mean() if len(v2) else 0.0)}
log("")
log("=" * 64)
log("【KDE 阈值计算】")

def kde_fallback(x, grid, bw):
    g = np.zeros_like(grid)
    for xi in x:
        g += np.exp(-0.5 * ((grid - xi) / bw) ** 2)
    g /= (len(x) * bw * np.sqrt(2 * np.pi))
    return g

def silverman(x):
    s = np.std(x)
    iqr = np.subtract(*np.percentile(x, [75, 25]))
    a = min(s, iqr / 1.34) if iqr > 0 else s
    if a < 1e-6:
        a = max(s, 0.05)
    return 0.9 * a * len(x) ** -0.2

try:
    from scipy.stats import gaussian_kde
    def make_kde(x):
        x = np.asarray(x)
        if len(x) <= 5 or np.var(x) < 1e-4:
            x = x + np.random.normal(0, 0.01, size=len(x))
        return gaussian_kde(x)
    K = "scipy.gaussian_kde"
except Exception:
    def make_kde(x):
        return (np.asarray(x), silverman(np.asarray(x)))
    K = "numpy-fallback-kde"

def eval_kde(k, grid):
    if isinstance(k, tuple):
        x, bw = k
        return kde_fallback(x, grid, bw)
    return k(grid)

def intersect(ka, kb, ma, mb, lo, hi, tag):
    grid = np.linspace(lo, hi, 2000)
    ya, yb = eval_kde(ka, grid), eval_kde(kb, grid)
    diff = ya - yb
    sign = np.diff(np.sign(diff))
    idx = np.where(sign != 0)[0]
    if len(idx) > 0:
        return grid[idx[len(idx) // 2]]
    return grid[np.argmin(np.abs(diff))]

empty_groups = [lb for lb in (0, 1, 2) if len(ratio_map.get(lb, [])) < 20]
if empty_groups:
    log(f"  [警告] 组 {empty_groups} 严格稳态帧不足 20 帧，无法算 KDE 交点；"
        f"请重点看下方【姿势检测器】统计与各组百分位对比")
else:
    ka, kb, kc = make_kde(v0), make_kde(v1), make_kde(v2)
    lo = min(means.values())
    hi = max(means.values())
    pad = max(2.0, (hi - lo) * 0.25)
    th_low = intersect(kb, ka, means[1], means[0], lo - pad, hi + pad, "low")
    th_high = intersect(ka, kc, means[0], means[2], lo - pad, hi + pad, "high")

    order_ok = th_low < th_high
    log(f"  使用的KDE: {K}")
    log(f"  均值: 正常={means[0]:.1f}%  姿势不对={means[1]:.1f}%  塌陷={means[2]:.1f}%")
    log(f"  >>> TH_LOW  = {th_low:.1f}%")
    log(f"  >>> TH_HIGH = {th_high:.1f}%")
    log(f"  阈值顺序: {'正常(TH_LOW < TH_HIGH)' if order_ok else '异常! TH_LOW>TH_HIGH，分布重叠，需重录或加大条件差异'}")
    log("")
    log("【回填到 .ino 的固件代码】")
    log(f"const float TH_LOW  = {th_low:.1f};")
    log(f"const float TH_HIGH = {th_high:.1f};")

# ---------- 2.5 姿势检测器参数验证（10s 窗口） ----------
log("")
log("【姿势检测器: 10s窗口统计 (重载=total>1.0V, 稳态=min(v0,v1,v3,v5)>0.5V 且 total>1.0V)】")
W = 200
det = {}
for label, path in DB_FILES.items():
    if not os.path.exists(path):
        continue
    conn = sqlite3.connect(path)
    df = pd.read_sql_query("SELECT * FROM raw_records", conn)
    conn.close()
    volts = df[[f"ch{i}_volt" for i in range(6)]].values.astype(float)
    total = volts.sum(axis=1)
    steady = (np.min(volts[:, [0, 1, 3, 5]], axis=1) > 0.5) & (total > 1.0)
    heavy = total > 1.0
    n_win = len(total) // W
    s_cnt = np.array([int(steady[i*W:(i+1)*W].sum()) for i in range(n_win)])
    h_cnt = np.array([int(heavy[i*W:(i+1)*W].sum()) for i in range(n_win)])
    t_std = np.array([float(total[i*W:(i+1)*W].std()) for i in range(n_win)])
    det[label] = (s_cnt, h_cnt, t_std, n_win)
    log(f"  库{label}: {n_win}个窗口 | 稳态帧/10s 均值{s_cnt.mean():.1f}(min={s_cnt.min()}) | 重载帧 均值{h_cnt.mean():.0f} | std 均值{t_std.mean():.2f}")

if len(det) == 3:
    s0, h0, t0, n0 = det[0]
    s1, h1, t1, n1 = det[1]
    s2, h2, t2, n2 = det[2]
    log("  [姿势不对判定模拟: 重载>=80 且 std>=0.5 且 稳态帧<K]")
    for K in [3, 5, 8]:
        f0 = int(((h0 >= 80) & (t0 >= 0.5) & (s0 < K)).mean() * 100)
        f1 = int(((h1 >= 80) & (t1 >= 0.5) & (s1 < K)).mean() * 100)
        f2 = int(((h2 >= 80) & (t2 >= 0.5) & (s2 < K)).mean() * 100)
        log(f"    K={K}: 正常误报{f0}%  姿势不对触发{f1}%  塌陷误报{f2}%")

# ---------- 3. 画图（可选） ----------
try:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams["font.sans-serif"] = ["SimHei", "Microsoft YaHei"]
    plt.rcParams["axes.unicode_minus"] = False
    fig, ax = plt.subplots(figsize=(10, 6))
    grid = np.linspace(max(0, lo - pad), min(100, hi + pad), 1000)
    for k, v, c, lab in [(ka, v0, "g", "正常"), (kb, v1, "orange", "姿势不对"), (kc, v2, "r", "塌陷")]:
        ax.plot(grid, eval_kde(k, grid), color=c, lw=2, label=f"{lab} (均值{np.mean(v):.1f}%)")
    ax.axvline(th_low, color="blue", ls="--", label=f"TH_LOW {th_low:.1f}%")
    ax.axvline(th_high, color="purple", ls="-.", label=f"TH_HIGH {th_high:.1f}%")
    ax.set_xlabel("v2 电压占比 (%)")
    ax.set_ylabel("概率密度")
    ax.set_title("v2 占比三分布 KDE 与双向阈值")
    ax.legend()
    png = os.path.join(HERE, "v2_ratio_analysis.png")
    fig.savefig(png, dpi=150)
    log("")
    log(f"【图】已保存: {png}")
except Exception as e:
    log(f"【图】未生成(matplotlib 不可用或失败): {e}")

report = "\n".join(OUT)
import tempfile
for target_dir in (HERE, os.path.abspath(os.path.join(HERE, "..", "..")), tempfile.gettempdir()):
    try:
        with open(os.path.join(target_dir, "analysis_result.txt"), "w", encoding="utf-8") as fh:
            fh.write(report)
        log(f"\n[报告文件: {os.path.join(target_dir, 'analysis_result.txt')}]")
        break
    except OSError as e:
        log(f"[报告文件写入 {target_dir} 失败: {e}]")
print("\n".join(OUT))
