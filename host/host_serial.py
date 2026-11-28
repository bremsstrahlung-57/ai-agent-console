"""Run the scripted USB console demo. All task activity is simulated."""

import json
import queue
import sys
import threading
import time
from dataclasses import dataclass
from uuid import uuid4

BAUD_RATE = 115200
SCRIPTS = (
    ("auth", "Auth cleanup", "Checking the sample project.", 3,
     "Remove 3 unused files from the demo project?", "File removal simulated."),
    ("ci", "CI checks", "Reading sample test results.", 6,
     "Run the sample test suite again?", "Test run simulated."),
    ("papers", "Paper digest", "Reading the sample paper list.", 9,
     "Download 5 papers for the sample digest?", "Paper download simulated."),
)


@dataclass
class Task:
    id: str
    title: str
    activity: str
    delay: int
    question: str
    approval_activity: str
    state: str = "running"

    def message(self):
        return {
            "t": "task",
            "id": self.id,
            "title": self.title,
            "s": self.state,
            "text": self.activity,
            "q": self.question if self.state == "waiting" else "",
        }

    def decide(self, approve):
        if self.state != "waiting":
            return False
        self.state = "approved" if approve else "denied"
        self.activity = self.approval_activity if approve else "Demo action skipped."
        print(f"[{self.id}] {self.state.capitalize()}. {self.activity}", flush=True)
        return True


def serial_messages(connection):
    buffer = bytearray()
    dropping = False
    while True:
        chunk = connection.read(256)
        for byte in chunk:
            if byte == 10:
                if not dropping:
                    try:
                        event = json.loads(buffer)
                    except ValueError:
                        pass
                    else:
                        if isinstance(event, dict):
                            yield event
                buffer.clear()
                dropping = False
            elif not dropping:
                if len(buffer) < 255:
                    buffer.append(byte)
                else:
                    dropping = True
        yield None


def terminal_messages():
    commands = queue.Queue()

    def read_commands():
        for line in sys.stdin:
            commands.put(line)
        commands.put(None)

    threading.Thread(target=read_commands, daemon=True).start()
    print("Type <task> y to approve or <task> n to deny. Tasks: auth, ci, papers.", flush=True)
    while True:
        try:
            line = commands.get(timeout=0.1)
        except queue.Empty:
            yield None
            continue
        if line is None:
            return
        parts = line.lower().split()
        if len(parts) == 2 and parts[1] in ("y", "n"):
            yield {"t": "answer", "id": parts[0], "approve": parts[1] == "y"}
        else:
            print("Use <task> y or <task> n.", flush=True)
            yield None


def send_snapshot(connection, session, tasks):
    messages = [{"t": "demo", "session": session}, *(task.message() for task in tasks.values())]
    packet = "".join(json.dumps(message, separators=(",", ":")) + "\n" for message in messages)
    connection.write(packet.encode("ascii"))


def run_demo(connection=None):
    tasks = {script[0]: Task(*script) for script in SCRIPTS}
    session = uuid4().hex[:16]
    started_at = None
    finished = False
    if connection is not None:
        print("Waiting for the console to connect...", flush=True)
        messages = serial_messages(connection)
    else:
        messages = terminal_messages()

    for event in messages:
        now = time.monotonic()
        hello = event is not None and event.get("t") == "hello"
        if started_at is None:
            if connection is not None and not hello:
                continue
            started_at = now
            print("Demo started. All task activity is simulated.", flush=True)

        changed = False
        for task in tasks.values():
            if task.state == "running" and now - started_at >= task.delay:
                task.state = "waiting"
                print(f"[{task.id}] Review: {task.question}", flush=True)
                changed = True

        if event is not None and event.get("t") == "answer":
            task_id = event.get("id")
            approve = event.get("approve")
            if (isinstance(task_id, str) and task_id in tasks and type(approve) is bool
                    and (connection is None or event.get("session") == session)):
                accepted = tasks[task_id].decide(approve)
                changed = changed or accepted
                if connection is None and not accepted:
                    print(f"[{task_id}] No request waiting.", flush=True)

        if connection is not None and (hello or changed):
            send_snapshot(connection, session, tasks)

        if not finished and all(task.state in ("approved", "denied") for task in tasks.values()):
            print("Demo complete.", flush=True)
            if connection is None:
                return
            finished = True
            print("Press Ctrl+C to close the demo.", flush=True)


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "none"
    if port == "none":
        run_demo()
        return

    try:
        import serial
    except ImportError:
        sys.exit(f"Run from the repo root: uv run --project host host/host_serial.py {port}")
    try:
        with serial.Serial(port, BAUD_RATE, timeout=0.1, write_timeout=1) as connection:
            run_demo(connection)
    except serial.SerialException as error:
        sys.exit(f"Serial connection to {port} failed: {error}\n"
                 "Close Arduino's serial monitor and check the port name.")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
