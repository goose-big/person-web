# -*- coding: utf-8 -*-
"""验证"姿势不对"检测器：按 10 秒窗口统计 稳态帧数 与 承重帧数，找出可分离三组的参数 K。"""
import os, glob, sqlite3
import numpy as np
import pandas as pd

HERE = os.path.dirname(os.path.abspath(__file__))
def find_db(name):
    p = os.path.join(HERE, name)
    if os.path.exists(p):
        return p
    root = os.path.abspath(os.path.join(HERE, "..", ".."))
    cands = glob.glob(os.path.join(root, "**", name), recursive=True)
    return cands[0]

DBS = {0: find_db("normal_foot_data.db"), 1: find_db("abnormal_foot_data.db"), 2: find_db("replace_foot_data.db")}
names = {0: "正常", 1: "姿势不对", 2: "塌陷"}

OUT = []
def log(*s): OUT.append(" ".join(str(x) for x in s))

log("=" * 62)
log("【10秒窗口统计】(每帧50ms, 窗口=200帧)")
W = 200
all_stats = {}
for lb, path in DBS.items():
    conn = sqlite3.connect(path)
    df = pd.read_sql_query("SELECT * FROM raw_records", conn)
    conn.close()
    v = df[[f"ch{i}_volt" for i in range(6)]].values.astype(float)
    total = v.sum(axis=1)
    steady = (np.min(v[:, [0, 1, 3, 5]], axis=1) > 0.5) & (total > 1.0)
    contact = total > 0.3
    n = len(total)
    n_win = n // W
    steady_cnt = np.array([int(steady[i*W:(i+1)*W].sum()) for i in range(n_win)])
    contact_cnt = np.array([int(contact[i*W:(i+1)*W].sum()) for i in range(n_win)])
    both = (contact_cnt >= 60)          # 窗口内"确实有承重行走"
    log(f"  {names[lb]}: {n}帧/{n//20}秒, {n_win}个10s窗口")
    log(f"    承重帧(窗口内total>0.3V计数): 均值{contact_cnt.mean():.0f} 中位{int(np.median(contact_cnt))}")
    log(f"    稳态帧计数: 均值{steady_cnt.mean():.1f} P10={np.percentile(steady_cnt,10):.0f} P90={np.percentile(steady_cnt,90):.0f} min={steady_cnt.min()}")
    log(f"    [有承重的窗口中] 稳态帧: 均值{steady_cnt[both].mean():.1f} P10={np.percentile(steady_cnt[both],10):.0f} P90={np.percentile(steady_cnt[both],90):.0f} (占{both.sum()}/{n_win}窗口)")
    all_stats[lb] = (steady_cnt, contact_cnt, both)

log("")
log("【姿势不对检测器判定模拟: 有承重(>=60帧) 且 稳态帧<K -> 报'姿势不对'】")
for K in [3, 5, 8, 10, 15]:
    row = []
    for lb in [0, 1, 2]:
        s, c, both = all_stats[lb]
        fires = int(((c >= 60) & (s < K)).mean() * 100)
        row.append(f"{names[lb]}触发{fires}%窗口")
    log(f"  K={K:>2}: " + "   ".join(row))

report = "\n".join(OUT)
print(report)
for d in (HERE, os.path.abspath(os.path.join(HERE, "..", ".."))):
    try:
        open(os.path.join(d, "detector_validation.txt"), "w", encoding="utf-8").write(report)
        break
    except OSError:
        pass
