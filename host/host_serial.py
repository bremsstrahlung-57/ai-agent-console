"""Terminal host for the agent console (serial version).

    pip install pyserial
    python host/host_serial.py COM5            # Windows (the ESP32-S3 UART port)
    python host/host_serial.py /dev/ttyACM0    # Linux / mac
    python host/host_serial.py none            # no device: answer here, e.g.  refactor y

Device buttons: btn1 (GPIO7) = ALLOW, btn2 (GPIO15) = DENY.
Tasks run harmless echo commands; edit TASKS to change the demo.
"""
import json
import os
import queue
import subprocess
import sys
import threading
import time

os.system("")  # enables ANSI colors in Windows terminals
PORT = sys.argv[1] if len(sys.argv) > 1 else "none"
GREEN, AMBER, CYAN, RED, DIM, END = "\033[92m", "\033[93m", "\033[96m", "\033[91m", "\033[2m", "\033[0m"

TASKS = [
    {"id": "refactor", "task": "Refactor auth module", "steps": [
        ("log", "scanning 212 files"), ("wait", 3),
        ("ask", "Delete 14 unused files in /auth/legacy?", "echo deleted 14 files - simulated"),
        ("log", "rewriting token refresh"), ("wait", 4), ("log", "type check passed")]},
    {"id": "ci-fix", "task": "Fix flaky CI tests", "steps": [
        ("log", "pulled last 30 runs"), ("wait", 5),
        ("ask", "Re-run the full test suite on main? (~12 min)", "echo suite started - simulated"),
        ("log", "pinned seed in test_cache"), ("wait", 3), ("log", "all green x10")]},
    {"id": "papers", "task": "Summarize 40 papers", "steps": [
        ("log", "fetching PDFs"), ("wait", 6),
        ("ask", "Download 40 PDFs (1.2 GB)?", "echo download started - simulated"),
        ("log", "clustering by topic"), ("wait", 4), ("log", "digest.md written")]},
]

print_lock = threading.Lock()
write_lock = threading.Lock()
answers = {}
ser = None


def say(color, text):
    with print_lock:
        print(f"{color}{time.strftime('%H:%M:%S')}  {text}{END}", flush=True)


def send(obj):
    if not ser:
        return
    with write_lock:
        ser.write((json.dumps(obj, separators=(",", ":")) + "\n").encode())
        ser.flush()


def device_reader():
    buf = b""
    while True:
        buf += ser.read(256)
        while b"\n" in buf:
            raw, buf = buf.split(b"\n", 1)
            raw = raw.strip()
            if not raw.startswith(b"{"):
                continue
            try:
                ev = json.loads(raw)
            except ValueError:
                continue
            if ev.get("t") == "answer" and ev.get("id") in answers:
                answers[ev["id"]].put(bool(ev.get("approve")))


def stdin_reader():
    for line in sys.stdin:
        parts = line.split()
        if len(parts) == 2 and parts[0] in answers:
            answers[parts[0]].put(parts[1].lower().startswith("y"))


def run_agent(t, delay):
    aid = t["id"]
    time.sleep(delay)
    send({"t": "reg", "id": aid, "task": t["task"]})
    say(CYAN, f"[{aid}] started: {t['task']}")
    for step in t["steps"]:
        kind = step[0]
        if kind == "log":
            say(DIM, f"[{aid}] {step[1]}")
            send({"t": "log", "id": aid, "text": step[1]})
        elif kind == "wait":
            time.sleep(step[1])
        elif kind == "ask":
            q = answers[aid]
            while not q.empty():
                q.get_nowait()  # drop stale button presses
            say(AMBER, f"[{aid}] BLOCKED, needs permission: {step[1]}")
            send({"t": "ask", "id": aid, "q": step[1]})
            if q.get():
                say(GREEN, f"[{aid}] ALLOWED")
                r = subprocess.run(step[2], shell=True, capture_output=True, text=True)
                say(DIM, f"[{aid}] $ {step[2]}  ->  {(r.stdout or r.stderr).strip()}")
                send({"t": "log", "id": aid, "text": "allowed, command ran"})
            else:
                say(RED, f"[{aid}] DENIED, step skipped")
                send({"t": "log", "id": aid, "text": "denied, step skipped"})
            send({"t": "state", "id": aid, "s": "running"})
    send({"t": "state", "id": aid, "s": "done"})
    say(GREEN, f"[{aid}] done")


if __name__ == "__main__":
    if PORT != "none":
        try:
            import serial
            ser = serial.Serial(PORT, 115200, timeout=0.1)
        except Exception as e:
            sys.exit(f"could not open {PORT}: {e}\nclose Arduino's serial monitor and check the port name")
        time.sleep(2.5)  # the board resets when the port opens
    for t in TASKS:
        answers[t["id"]] = queue.Queue()
    if ser:
        threading.Thread(target=device_reader, daemon=True).start()
    else:
        say(DIM, "no device: answer by typing   <agent> y   or   <agent> n")
        threading.Thread(target=stdin_reader, daemon=True).start()
    threads = [threading.Thread(target=run_agent, args=(t, i * 2)) for i, t in enumerate(TASKS)]
    for th in threads:
        th.start()
    for th in threads:
        th.join()
    say(GREEN, "all tasks finished")
