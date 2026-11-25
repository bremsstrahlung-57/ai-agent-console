"""Choose an MP3 on the PC and stream decoded audio to the ESP32 over USB.

Usage: python pc_mp3_player.py COM5
Requires FFmpeg and pyserial. The encoder button pauses/resumes playback;
turning the encoder changes the device-side volume.
"""
import argparse
import shutil
import subprocess
import sys
import threading
import time
import tkinter as tk
from tkinter import filedialog

try:
    import serial
except ImportError:
    sys.exit("pyserial is required; install it with: python -m pip install pyserial")

SAMPLE_RATE = 22050
FRAMES_PER_CHUNK = 512
CHUNK_BYTES = FRAMES_PER_CHUNK * 2  # mono, signed 16-bit PCM
CHUNK_SECONDS = FRAMES_PER_CHUNK / SAMPLE_RATE
BAUD_RATE = 921600

paused = threading.Event()
stopping = threading.Event()


def choose_mp3():
    root = tk.Tk()
    root.withdraw()
    path = filedialog.askopenfilename(
        title="Choose an MP3 file",
        filetypes=[("MP3 audio", "*.mp3"), ("All files", "*.*")],
    )
    root.destroy()
    return path


def read_device_messages(port):
    while not stopping.is_set():
        line = port.readline().decode("utf-8", errors="replace").strip()
        if not line:
            continue
        if line == "CTRL:PAUSE":
            paused.set()
            print("Paused")
        elif line == "CTRL:PLAY":
            paused.clear()
            print("Playing")
        elif line.startswith("CTRL:VOLUME:"):
            print(f"Volume {line.rsplit(':', 1)[1]}%")
        elif line.startswith("ERR:"):
            print(line, file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description="Play a PC MP3 through the ESP32 speaker")
    parser.add_argument("port", help="ESP32 UART port, for example COM5")
    args = parser.parse_args()

    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        sys.exit("FFmpeg was not found on PATH. Install FFmpeg, then run this script again.")

    mp3_path = choose_mp3()
    if not mp3_path:
        return

    decoder = subprocess.Popen(
        [
            ffmpeg, "-hide_banner", "-loglevel", "error", "-i", mp3_path,
            "-vn", "-f", "s16le", "-acodec", "pcm_s16le",
            "-ac", "1", "-ar", str(SAMPLE_RATE), "pipe:1",
        ],
        stdout=subprocess.PIPE,
        stderr=sys.stderr,
        bufsize=0,
    )

    try:
        with serial.Serial(args.port, BAUD_RATE, timeout=0.1, write_timeout=2) as port:
            time.sleep(2.5)  # Opening the ESP32 USB-UART port resets the board.
            port.reset_input_buffer()
            print("Connected. Press the encoder to pause or resume; turn it to change volume.")
            threading.Thread(target=read_device_messages, args=(port,), daemon=True).start()

            while True:
                while paused.is_set() and not stopping.is_set():
                    time.sleep(0.02)
                if stopping.is_set():
                    break

                pcm = decoder.stdout.read(CHUNK_BYTES)
                if not pcm:
                    break

                while paused.is_set() and not stopping.is_set():
                    time.sleep(0.02)
                if stopping.is_set():
                    break

                if len(pcm) < CHUNK_BYTES:
                    pcm += bytes(CHUNK_BYTES - len(pcm))

                started = time.monotonic()
                port.write(pcm)
                port.flush()
                remaining = CHUNK_SECONDS - (time.monotonic() - started)
                if remaining > 0:
                    time.sleep(remaining)

            print("Playback finished")
    except serial.SerialException as exc:
        sys.exit(f"Could not use {args.port}: {exc}. Close Arduino Serial Monitor and check the port.")
    finally:
        stopping.set()
        if decoder.poll() is None:
            decoder.terminate()
            decoder.wait(timeout=2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        stopping.set()
        print("Stopped")
