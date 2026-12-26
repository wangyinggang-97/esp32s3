"""Compile the actual LVGL screens and media reader with GCC, without an ESP32."""
import concurrent.futures
import os
from pathlib import Path
import struct
import subprocess
import zlib

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
BUILD = Path("build/host")
BUILD.mkdir(parents=True, exist_ok=True)
LVGL = Path("managed_components/lvgl__lvgl")
CC = os.environ.get("HOST_CC", "gcc")
CFLAGS = [CC, "-std=gnu11", "-finput-charset=UTF-8", "-fexec-charset=UTF-8", "-Imain/player"]


def compile_c(src):
    obj = BUILD / (src.stem + ".o")
    if not obj.exists() or src.stat().st_mtime > obj.stat().st_mtime:
        subprocess.run(CFLAGS + ["-c", str(src), "-o", str(obj)], check=True)
    return obj


def save_png(name):
    raw = (BUILD / (name + ".rgb")).read_bytes()
    assert len(raw) == 480 * 272 * 2
    data = bytearray()
    for i, (c,) in enumerate(struct.iter_unpack("<H", raw)):
        if not i % 480:
            data.append(0)
        data.extend([(c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31])

    def chunk(key, payload):
        return (struct.pack(">I", len(payload)) + key + payload +
                struct.pack(">I", zlib.crc32(key + payload)))

    (BUILD / (name + ".png")).write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 480, 272, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    subprocess.run(CFLAGS + ["-Wall", "-Wextra", "-Werror", "main/player/media.c",
                              "tests/test_media.c", "-o", str(BUILD / "test_media.exe")], check=True)
    subprocess.run([str(BUILD / "test_media.exe")], check=True)
    assert (LVGL / "lvgl.h").is_file(), "Run idf.py reconfigure first"
    (BUILD / "esp_err.h").write_text("typedef int esp_err_t;\n")
    CFLAGS += ["-I" + str(LVGL), "-I" + str(BUILD), "-Imain/ui", "-DLV_CONF_SKIP",
               "-DLV_COLOR_DEPTH=16", "-DLV_MEM_CUSTOM=1", "-DLV_USE_USER_DATA=1",
               "-DLV_FONT_MONTSERRAT_18=1", "-DLV_FONT_MONTSERRAT_22=1", "-DLV_FONT_MONTSERRAT_28=1"]
    files = sorted((LVGL / "src").rglob("*.c"))
    files += list(Path("main/ui").glob("*.c")) + [Path("tests/test_ui.c")]
    assert len(set(p.stem for p in files)) == len(files)
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        objects = list(pool.map(compile_c, files))
    rsp = BUILD / "objects.rsp"
    rsp.write_text("\n".join(p.as_posix() for p in objects))
    subprocess.run([CC, "@" + str(rsp), "-lm", "-o", str(BUILD / "test_ui.exe")], check=True)
    subprocess.run([str(BUILD / "test_ui.exe")], check=True, timeout=20)
    for screen in ("playing", "library", "no_card"):
        save_png(screen)
    print("LVGL touch tests passed. Screenshots in", BUILD)
