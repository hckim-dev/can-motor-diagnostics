from pathlib import Path
import argparse
import os
import subprocess

from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description="Assemble the CAN DO NO_EDGE presentation video.")
parser.add_argument("--work-dir", type=Path,
                    default=Path(__file__).resolve().parents[2] / ".local/no-edge-video")
args = parser.parse_args()
out = args.work_dir.resolve() / "edit"
out.mkdir(parents=True, exist_ok=True)
source = out.parent
W, H = 1920, 1080
BG, PANEL, BORDER = "#101724", "#172234", "#34445B"
WHITE, MUTED, BLUE, GREEN, AMBER = "#F2F6FC", "#ADC0D7", "#6DE4F4", "#B8E775", "#FFCD83"
FONT = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts" / "malgun.ttf"
BOLD = FONT.with_name("malgunbd.ttf")


def text(draw, xy, value, size, color=WHITE, bold=False):
    draw.text(xy, value, fill=color, font=ImageFont.truetype(BOLD if bold else FONT, size))


def canvas():
    image = Image.new("RGB", (W, H), BG)
    return image, ImageDraw.Draw(image)


def paste(image, item, x, y, w, h):
    item = item.copy()
    item.thumbnail((w, h), Image.Resampling.LANCZOS)
    image.paste(item, (x + (w - item.width) // 2, y + (h - item.height) // 2))


def enlarging_paste(image, item, x, y, w, h):
    factor = min(w / item.width, h / item.height)
    paste_size = (round(item.width * factor), round(item.height * factor))
    item = item.resize(paste_size, Image.Resampling.LANCZOS)
    image.paste(item, (x + (w - item.width) // 2, y + (h - item.height) // 2))


def frame(draw, box, tint=BORDER):
    draw.rounded_rectangle(box, radius=23, fill=PANEL, outline=tint, width=2)


def heading(draw, label, title, detail):
    text(draw, (92, 62), label, 29, BLUE, True)
    text(draw, (92, 115), title, 60, WHITE, True)
    text(draw, (94, 207), detail, 31, MUTED)


def steps(draw, y):
    names = ["FPGA 신호 누락 주입", "STM32 에지 누락 감지", "CAN 보고 → Jetson 판정"]
    for i, label in enumerate(names):
        x = 92 + i * 589
        frame(draw, (x, y, x + 558, y + 110), BORDER)
        text(draw, (x + 27, y + 33), label, 33, BLUE if i == 0 else WHITE, True)


result = Image.open(out / "qt-motion/qt-no-edge-result.png").convert("RGB")
wave = Image.open(source / "fpga-waveform/fpga-no-edge.png").convert("RGB")
assert result.size == (1440, 900) and wave.size == (1920, 1080)

image, draw = canvas()
text(draw, (112, 178), "CAN DO", 47, BLUE, True)
text(draw, (106, 298), "엔코더 피드백이", 102, WHITE, True)
text(draw, (106, 427), "끊기면 어떻게 감지할까?", 102, WHITE, True)
text(draw, (111, 633), "NO_EDGE 시나리오 · 모터 전원 차단 시험 설계", 43, MUTED)
text(draw, (111, 887), "FPGA RTL 시뮬레이션 및 Qt 목업 화면", 35, AMBER, True)
image.save(out / "01-title.png")

image, draw = canvas()
heading(draw, "01 / Qt 목업", "시험 준비", "촬영용 backend에 연결한 Qt에서 시험 준비 버튼을 누릅니다.")
frame(draw, (91, 275, 1283, 1026))
frame(draw, (1320, 275, 1829, 1026))
text(draw, (1360, 407), "시험 준비 요청", 35, MUTED, True)
text(draw, (1360, 485), "ARM_TEST", 50, WHITE, True)
text(draw, (1360, 617), "준비 확인", 35, MUTED, True)
text(draw, (1360, 691), "TEST_ARMED", 50, BLUE, True)
image.save(out / "02-qt-armed.png")

image, draw = canvas()
heading(draw, "02 / FPGA RTL 시뮬레이션", "A/B 전이 중단", "2,000 ms에서 누락을 주입합니다. 아래는 그 결과를 전달하도록 설계한 경로입니다.")
frame(draw, (92, 284, 1830, 824))
enlarging_paste(image, wave.crop((132, 262, 1782, 906)), 115, 307, 1690, 490)
steps(draw, 885)
image.save(out / "04-detection-flow.png")

image, draw = canvas()
heading(draw, "03 / Qt 목업", "예상 고장 확인", "FAULT는 모의 제어보드 상태입니다. 예상한 FEEDBACK_MISSING을 확인해 시험 결과는 PASS입니다.")
frame(draw, (92, 295, 1200, 1000))
frame(draw, (1235, 295, 1830, 1000))
paste(image, result, 109, 314, 1074, 665)
text(draw, (1268, 321), "시험 결과", 33, MUTED, True)
text(draw, (1268, 378), "NO_EDGE / PASS", 54, GREEN, True)
enlarging_paste(image, result.crop((1096, 363, 1416, 659)), 1267, 485, 532, 489)
image.save(out / "05-qt-result.png")

image, draw = canvas()
heading(draw, "CAN DO", "신호 누락에서 진단 결과까지", "FPGA 파형과 Qt 판정은 각각 확보한 화면입니다.")
frame(draw, (92, 292, 1170, 876))
frame(draw, (1201, 292, 1830, 876))
text(draw, (126, 329), "FPGA RTL 시뮬레이션", 33, BLUE, True)
text(draw, (1237, 329), "Qt 목업", 33, GREEN, True)
enlarging_paste(image, wave.crop((132, 263, 1782, 906)), 118, 418, 1025, 391)
enlarging_paste(image, result.crop((1096, 363, 1416, 574)), 1232, 418, 566, 391)
text(draw, (125, 922), "2,000 ms: 엔코더 A/B 전이 중단", 30, MUTED)
text(draw, (1236, 922), "NO_EDGE 예상 고장 확인", 30, MUTED)
image.save(out / "06-comparison.png")

segments = [
    ("01-title.png", 4),
    ("qt-preparation-motion.mp4", 4),
    (source / "fpga-waveform/fpga-no-edge.mp4", 6),
    ("04-detection-flow.png", 4),
    ("05-qt-result.png", 5),
    ("06-comparison.png", 5),
]


def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", *map(str, args)],
                   cwd=out, check=True)


ffmpeg("-loop", "1", "-framerate", "30", "-i", "02-qt-armed.png",
       "-framerate", "12", "-i", "qt-motion/frame-%03d.png",
       "-filter_complex", "[1:v]scale=1168:730,setsar=1[qt];[0:v][qt]overlay=103:286",
       "-t", 4, "-an", "-r", 30, "-c:v", "libx264", "-crf", 17,
       "-pix_fmt", "yuv420p", "qt-preparation-motion.mp4")

clips = []
for i, (file, duration) in enumerate(segments):
    clip = f"cut-{i + 1:02d}.mp4"
    clips.append(clip)
    loop = ["-loop", "1", "-framerate", "30"] if str(file).endswith(".png") else []
    ffmpeg(*loop, "-i", file, "-t", duration, "-an", "-r", 30, "-c:v", "libx264",
           "-preset", "fast", "-crf", 17, "-pix_fmt", "yuv420p", clip)
(out / "cuts.txt").write_text("".join(f"file '{clip}'\n" for clip in clips), encoding="ascii")
ffmpeg("-f", "concat", "-safe", 0, "-i", "cuts.txt", "-c", "copy",
       "-movflags", "+faststart", "can-do-no-edge-reviewed.mp4")
