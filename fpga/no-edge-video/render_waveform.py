import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.animation import FFMpegWriter
from matplotlib.font_manager import FontProperties, fontManager

parser = argparse.ArgumentParser(description="Render the local NO_EDGE waveform.")
parser.add_argument("output_dir", type=Path)
parser.add_argument("--font", type=Path, required=True)
args = parser.parse_args()
base = args.output_dir
with (base / "no-edge-trace.csv").open() as trace:
    rows = list(csv.DictReader(trace))
events = [(int(row["time_ns"]), int(row["a"]), int(row["b"]), row["event"]) for row in rows]
assert sum(kind == "EDGE" for _, _, _, kind in events) == 2840
assert events[-2][0] == 2_000_000_000 and events[-2][3] == "HOLD"
assert events[-2][1:3] == events[-3][1:3]
assert events[-1] == (7_000_000_000, 0, 0, "END")

fontManager.addfont(args.font)
plt.rcParams.update({"font.family": FontProperties(fname=args.font).get_name(), "axes.unicode_minus": False})
start, marker, end = 1993.0, 2000.0, 2011.0
colors = ("#6DE4F4", "#B8E775")
background, axes_bg, main, muted = "#101724", "#151F30", "#F4F7FC", "#AEBED4"
times = [ns / 1_000_000 for ns, *_ in events]
point_before = max(i for i, ms in enumerate(times) if ms <= start)
points = [(ms, a, b) for ms, (_, a, b, _) in zip(times, events) if start < ms < end]

fig = plt.figure(figsize=(16, 9), dpi=120, facecolor=background)
fig.text(.08, .925, "CAN DO  /  FPGA RTL 시뮬레이션", color=muted, fontsize=16)
fig.text(.08, .842, "NO_EDGE  ·  엔코더 피드백 누락", color=main, fontsize=31, weight="bold")
fig.text(.08, .786, "Basys3 로컬 모드  /  실측 엔코더 프로파일 재생  /  주입 전후 확대",
         color=muted, fontsize=17)
fig.text(.08, .066, "로컬 시험 전체: 2.000 s부터 7.000 s 종료까지 A/B 레벨 유지", color=muted, fontsize=15)
status = fig.text(.92, .066, "", ha="right", color="#FFCD83", fontsize=18, weight="bold")
axes = []
lines = []
for channel, (label, tint) in enumerate(zip(("A  /  JA1", "B  /  JA2"), colors)):
    ax = fig.add_axes([.16, .529 - channel * .277, .76, .19], facecolor=axes_bg)
    axes.append(ax)
    ax.set(xlim=(start, end), ylim=(-.27, 1.28), xticks=[1994, 1996, 1998, 2000, 2002, 2004, 2006, 2008, 2010],
           yticks=[0, 1], yticklabels=["LOW", "HIGH"])
    ax.tick_params(axis="both", colors=muted, labelsize=14, length=0, pad=9)
    ax.grid(color="#304057", alpha=.65)
    for spine in ax.spines.values():
        spine.set_visible(False)
    fig.text(.077, .620 - channel * .277, label, color=tint, fontsize=18, weight="bold")
    if channel == 0:
        ax.tick_params(labelbottom=False)
    else:
        ax.set_xlabel("시나리오 경과 시간 (ms)", color=muted, fontsize=16, labelpad=14)
    lines.append(ax.step([], [], where="post", lw=2.1, color=tint)[0])

markers = [ax.axvline(marker, color="#FFBD65", lw=2, linestyle="--", visible=False) for ax in axes]
marker_text = axes[0].text(marker, 1.31, "2,000 ms  ·  누락 주입", color="#FFCD83",
                          ha="center", va="bottom", fontsize=16, visible=False)
holds = [ax.axvspan(marker, end, color="#FFBD65", alpha=.10, visible=False) for ax in axes]

def draw(until):
    initial = events[point_before][1:3]
    visible = [(start, *initial), *(point for point in points if point[0] <= until)]
    visible.append((until, *visible[-1][1:]))
    for i, line in enumerate(lines):
        line.set_data([point[0] for point in visible], [point[i + 1] for point in visible])
    injected = until >= marker
    for artist in [*markers, *holds, marker_text]:
        artist.set_visible(injected)
    status.set_text("A/B 전이 없음" if injected else "정상 A/B 전이")

draw(end)
fig.savefig(base / "fpga-no-edge.png", dpi=120, facecolor=background)

writer = FFMpegWriter(fps=30, codec="libx264",
                     extra_args=["-crf", "17", "-pix_fmt", "yuv420p", "-movflags", "+faststart"])
with writer.saving(fig, str(base / "fpga-no-edge.mp4"), dpi=120):
    for frame in range(180):
        began = min(frame / 107, 1.0)
        draw(start + (end - start) * began)
        writer.grab_frame(facecolor=background)
