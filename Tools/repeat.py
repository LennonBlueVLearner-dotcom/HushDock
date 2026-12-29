"""Report repeated complete launches. Quantiles are calculated per launch, not pooled."""
from pathlib import Path
from statistics import median
import argparse
import csv
import json
import math
import re

DOC = Path(__file__).resolve().parents[1] / "Docs"
DATA = DOC / "Measured"
LABELS = {
    "echo_one": "3 扇门，1 个听者",
    "echo_32_single": "3 扇门，逐个查询 32 个听者",
    "echo_32_batch": "3 扇门，批量查询 32 个听者",
    "echo_112g_32ears": "112 扇门，32 个听者，五点开口",
    "echo_112g_32ears_center": "112 扇门，32 个听者，仅取门中心",
    "shade_1_cold": "1 盏灯，1 名守卫",
    "shade_16_cold": "1 盏灯，16 名守卫单独算光",
    "shade_16_shared": "1 盏灯，16 名守卫共享受光",
    "shade_64lamps_16_cold": "64 盏灯，16 名守卫单独算光",
    "shade_64lamps_16_shared": "64 盏灯，16 名守卫共享受光",
}
PAIRS = (
    ("echo_32_single", "echo_32_batch", "32 个听者合并寻路"),
    ("shade_16_cold", "shade_16_shared", "1 盏灯，16 名守卫复用受光"),
    ("shade_64lamps_16_cold", "shade_64lamps_16_shared", "64 盏灯，16 名守卫复用受光"),
)


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def save(path, rows):
    with path.open("w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def summarize(lines, count):
    require(len(lines) == len(LABELS)*count and count >= 3, "Unexpected measurement count")
    groups = {}
    results = []
    for op in LABELS:
        group = {int(r["trial"]):r for r in lines if r["operation"] == op}
        require(set(group) == set(range(1,count+1)), "Trials missing for " + op)
        require(len({r["iterations"] for r in group.values()}) == 1, "Unequal iteration counts")
        require(len({r["checksum"] for r in group.values()}) == 1, "Workload changed " + op)
        for r in group.values():
            require(0 < float(r["p50_us"]) <= float(r["p95_us"]) <= float(r["p99_us"]) < 1e9 and
                    math.isfinite(float(r["checksum"])), "Timing order " + op)
        groups[op] = group
        p50 = [float(r["p50_us"]) for r in group.values()]
        p95 = [float(r["p95_us"]) for r in group.values()]
        p99 = [float(r["p99_us"]) for r in group.values()]
        results.append(dict(operation=op, launches=count, iterations=group[1]["iterations"],
                            p50_low_us=min(p50),p50_median_us=median(p50),p50_high_us=max(p50),
                            p95_median_us=median(p95),p99_median_us=median(p99)))
    paired = []
    for base, opt, label in PAIRS:
        quotients = []
        for idx in range(1,count+1):
            a, b = groups[base][idx], groups[opt][idx]
            if base.startswith("shade"):
                require(a["checksum"] == b["checksum"], "Cache affected the answers")
            quotients.append(float(a["p50_us"])/float(b["p50_us"]))
        paired.append(dict(label=label, low=min(quotients), mid=median(quotients), high=max(quotients)))
    return results, paired


def report(path, sha, count):
    require(re.fullmatch("[a-f0-9]{64}", sha), "Invalid archive digest")
    with path.open(encoding="utf-8-sig", newline="") as f:
        lines = list(csv.DictReader(f))
    results, paired = summarize(lines, count)
    save(DATA/"repeat.csv", lines)
    save(DATA/"repeat-summary.csv", results)
    (DATA/"repeat.json").write_text(json.dumps(dict(trials=count, archive_sha256=sha, comparisons=paired),
                                              indent=2, ensure_ascii=False)+"\n", encoding="utf-8")
    md = [
        "# 七次启动的游戏线程开销" if count == 7 else f"# {count} 次启动的游戏线程开销", "",
        f"从同一个 Windows 试玩包解压，在本机顺序启动 {count} 个独立游戏进程。每个进程都通过 129 项检查。"
        "同一调用组先预热 50 次，再由引擎记录耗时。每次启动先求各组中位数、P95 和 P99，下表对各次启动的对应分位数取中位数。"
        "没有把分位数当作原始样本拼在一起。", "",
        "## 按相同任务比较", "",
        "每次用独立计算的中位耗时除以同一次运行中优化后的中位耗时。数值大于 1 说明这一组计算耗时缩短。", "",
        "| 任务 | 耗时比中位数 | 各次范围 |", "| --- | --- | --- |"]
    for row in paired:
        md.append(f"| {row['label']} | {row['mid']:.2f} 倍 | {row['low']:.2f} 至 {row['high']:.2f} 倍 |")
    md += ["",
        "合并寻路适合同一个声源向多名听者发出事件。视觉复用只发生在多个观察者于同一帧观察同一目标时。每名守卫的视线仍独立检测。"
        "共享受光前后的累计证据校验值逐次相同。改变门洞的采样点数会改变求解精度，因此五点与单点单列。", "",
        "## 每组微秒数", "",
        "| 场景 | 每次启动的组数 | 中位耗时 | 中位耗时范围 | P95 | P99 |", "| --- | --- | --- | --- | --- | --- |"]
    for row in results:
        md.append(f"| {LABELS[row['operation']]} | {row['iterations']} | {row['p50_median_us']:.2f} | "
                  f"{row['p50_low_us']:.2f}–{row['p50_high_us']:.2f} | "
                  f"{row['p95_median_us']:.2f} | {row['p99_median_us']:.2f} |")
    md += ["",
        "使用 UE 5.9.0 Win64 Development，NullRHI，固定 60 Hz。每组测量的是游戏线程上这一组查询的实际墙钟时间，"
        "不含渲染、音频设备、行为树或其他角色逻辑。计时顺序固定，CPU 调频和后台负载会带来波动。不能用这张表推算整款游戏的帧率。", "",
        "[原始记录](Measured/repeat.csv)　·　[统计结果](Measured/repeat-summary.csv)　·　[复现与硬件](测试与复现.md)　·　[单次详细记录](测试记录.md)", "",
        f"本次试玩包 SHA-256 为 {sha}。", ""]
    (DOC/"性能复测.md").write_text("\n".join(md), encoding="utf-8")
    for row in paired:
        print(row)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--csv", type=Path, required=True)
    p.add_argument("--sha", required=True)
    p.add_argument("--trials", type=int, required=True)
    a = p.parse_args()
    report(a.csv, a.sha, a.trials)
