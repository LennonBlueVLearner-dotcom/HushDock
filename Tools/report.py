"""Write a short Chinese test report from exported engine measurements."""
from pathlib import Path
import json


def build(doc):
    data = json.loads((doc / "Measured/results.json").read_text(encoding="utf-8"))
    mission = data["routes"]
    ref = data["reference"]
    frames = data["frames"]
    timings = {r["operation"]: r for r in data["timings"]}
    conditions = [
        ("打开 07 号门", "door_open", "舱门内侧"),
        ("关门，保留连廊", "door_detour", "连廊东口"),
        ("只留漏声门", "door_leak", "舱门内侧"),
        ("完全密封", "door_sealed", "不派发事件"),
        ("密封，直线对照", "door_baseline", "声源本身")]
    visual = [
        ("开灯站立", "cover_lit"), ("开灯蹲下", "cover_low"),
        ("关灯站立", "cover_dark"), ("走出掩体", "cover_clear"), ("单点对照", "cover_baseline")]
    labels = [
        ("echo_one", "3 门，单个听者"),
        ("echo_32_single", "3 门，逐个求解 32 次"),
        ("echo_32_batch", "3 门，32 个听者一次求解"),
        ("echo_112g_32ears", "112 门，32 个听者，开口 5 点"),
        ("echo_112g_32ears_center", "112 门，32 个听者，仅中心"),
        ("shade_1_cold", "1 灯，单个观察者"),
        ("shade_16_cold", "1 灯，16 个观察者各自计算"),
        ("shade_16_shared", "1 灯，16 个观察者共享受光"),
        ("shade_64lamps_16_cold", "64 灯，16 个观察者各自计算"),
        ("shade_64lamps_16_shared", "64 灯，16 个观察者共享受光")]
    total = data["checks"]+data["missions"]+data["controls"]
    lines = [
        "# 静港 · 实测记录",
        "",
        f"**{data['engine']}　/　{data['profile']}**　以下数据从这次引擎运行的 CSV、事件日志和主混音自动汇总。"
        "查看 [复现方法与适用范围](测试与复现.md)、[交互对照](index.html)、[七次启动复测](性能复测.md) 或 [独立蓝图工程](../Examples/README.md)。",
        "",
        "## 通过情况",
        "",
        f"- **{total} 项运行时检查**通过。包含 [组件与场景](Measured/checks.csv) {data['checks']} 项、"
        f"[关卡规则](Measured/mission.csv) {data['missions']} 项、[控制器输入](Measured/controls.csv) {data['controls']} 项。",
        f"- [独立穷举对照](Measured/reference.csv) 在上述组件检查中计为一项。"
        f"随机取样 {ref['cases']} 组，误差大于 0.0001 dB 的有 {ref['mismatches']} 组，最大绝对误差 {ref['max_db_error']} dB。",
        f"- **{data['editor']} 项编辑器测试**通过，包括蓝图可见性、线索、光锥与计时。见 [Automation 结果](Measured/automation.csv)。",
        "- **7 项主混音验收**通过。覆盖声道、门缝衰减、高频占比、密封、改道与削波。"
        "下表使用真实 PCM 录音，路径计算和声音输出分别核对。",
        "",
        "## 连续移动能否完成任务",
        "",
        "| 更新频率 | 取匣并撤离 | 用时 | 守卫收到的事件 | 最高警觉 |",
        "| --- | --- | --- | --- | --- |"]
    for r in mission:
        lines.append(f"| {r['fps']} Hz | 成功 | {r['time']} s | {r['events']} | {float(r['max_alert']):.1%} |")
    lines += [
        "",
        "测试角色全程蹲行，经过北侧连廊。每步都检查墙体约束和任务状态。更新频率是逻辑时间步的倒数，"
        "没有测量画面帧率。见 [路径记录](Measured/extraction.csv)。",
        "",
        "## 两秒直线移动的脚步事件",
        "",
        "同一条直路上，角色分别用 30、60、120 Hz 更新两秒。每格显示发声次数和最后一次发声距起点的厘米数。"
        "脚步和腿部运动使用同一个步态进度，发声位置按这一步内的触地时刻插值。见 [九次实测](Measured/strides.csv)。",
        "",
        "| 状态 | 30 Hz | 60 Hz | 120 Hz |",
        "| --- | --- | --- | --- |"]
    for name, label in (("walk", "走路"), ("run", "跑步"), ("crouch", "蹲行")):
        cells = []
        for hz in ("30", "60", "120"):
            row = next(r for r in data["strides"] if r["mode"] == name and r["fps"] == hz)
            cells.append(f"{row['steps']} 次 · {float(row['last_cm']):g} cm")
        lines.append("| " + " | ".join([label] + cells) + " |")
    lines += [
        "",
        "## 门对调查位置的影响",
        "",
        "声源初值为 82 dB，守卫阈值为 27 dB。这里的 dB 是关卡自定的损耗标尺。",
        "",
        "| 实拍条件 | 路径损耗 | 接收值 | 调查点 |",
        "| --- | --- | --- | --- |"]
    for label, name, goal in conditions:
        value = float(frames[name]['loss'])
        result = f"{value:.2f} dB | {82-value:.2f} dB" if frames[name]['heard'] == "1" else "断路 | 无信号"
        lines.append(f"| [{label}](Frames/{name}.png) | {result} | {goal} |")
    lines += [
        "", "## 位置相同，灯光和姿态不同", "",
        "| 实拍条件 | 多点可见权重 | 可见部位亮度 | 实际用于判定的证据 |",
        "| --- | --- | --- | --- |"]
    for label, name in visual:
        row = frames[name]
        lines.append(f"| [{label}](Frames/{name}.png) | {float(row['visible']):.0%} | "
                     f"{float(row['light']):.1%} | {float(row['active_evidence']):.1%} |")
    lines += ["",
        "本关证据阈值为 11.5%。最后一行只按角色中心判定，为了看清差异，后台仍同时计算多点数值。"
        "前两列显示多点诊断。见 [原始读数](Measured/shots.csv)。",
        "",
        "## 录到的声道与高频",
        "",
        "这是另一个固定听点实验。数值为两个声道的 RMS dBFS，峰值相对于满刻度。静音或极低信号按 −120 dBFS 下限记录。"
        "高频占比取两声道单边频谱的 3 kHz 及以上能量除以总能量。静音段不计算比例。",
        "",
        "| 条件 | 左 | 右 | 峰值 | 高频占比 |",
        "| --- | --- | --- | --- | --- |"]
    for label, row in zip(("开门","漏声门","同室右侧","密封","绕行"),data["audio"]):
        hf = f"{row['high_band_fraction']:.2%}" if row["peak"] else "—"
        lines.append(f"| {label} | {row['left_rms_dbfs']:.2f} | {row['right_rms_dbfs']:.2f} | {row['peak']:.6f} | {hf} |")
    lines += ["",
        "[PCM 读数](Measured/mixer.csv)　·　[音频代理参数](Measured/mixer-paths.csv)　·　[在本地生成五段混音](测试与复现.md)",
        "",
        "## 游戏线程微基准",
        "",
        "每行按一次完整调用组计时。单位是微秒，1000 微秒等于 1 毫秒。16 个观察者都在同一帧看同一目标。"
        "不含渲染、音频设备、导航和行为树。样本来自单次本机运行，后台进程会影响结果。",
        "",
        "| 场景 | 组数 | 中位数 μs | P95 μs | P99 μs |",
        "| --- | --- | --- | --- | --- |"]
    for name, label in labels:
        t = timings[name]
        lines.append(f"| {label} | {t['iterations']} | {t['p50_us']} | {t['p95_us']} | {t['p99_us']} |")
    lines += ["",
        "只采门中心会改变路径精度。共享受光仍逐观察者检查视线。见 [全部计时与校验和](Measured/timings.csv)、"
        "[功能测试源码](../Source/HushDock/DockChecks.cpp) 和 [复现方法](测试与复现.md)。", ""]
    (doc / "测试记录.md").write_text("\n".join(lines), encoding="utf-8")


if __name__ == "__main__":
    build(Path(__file__).resolve().parents[1]/"Docs")
