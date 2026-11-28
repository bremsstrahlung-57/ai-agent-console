"""Run the scripted demo or relay live OpenCode permission requests over USB."""

import argparse
import json
import os
import queue
import sys
import threading
import time
from dataclasses import dataclass
from uuid import uuid4

from opencode_permissions import OpenCodeError, OpenCodePermissions, console_command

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


def send_snapshot(connection, session, tasks, *, opencode_status=None):
    hello = {"t": "demo", "session": session}
    if opencode_status is not None:
        hello.update(mode="opencode", status=opencode_status)
    messages = [hello, *tasks]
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
            send_snapshot(connection, session, (task.message() for task in tasks.values()))

        if not finished and all(task.state in ("approved", "denied") for task in tasks.values()):
            print("Demo complete.", flush=True)
            if connection is None:
                return
            finished = True
            print("Press Ctrl+C to close the demo.", flush=True)


def run_opencode(connection, opencode):
    session = uuid4().hex[:16]
    active = None
    status = None
    task = None
    next_check = 0
    connected = False
    print("Waiting for the console to connect...", flush=True)

    for event in serial_messages(connection):
        hello = event is not None and event.get("t") == "hello"
        if not connected:
            if not hello:
                continue
            connected = True
            print("Console connected.", flush=True)

        previous = (session, status, task)
        now = time.monotonic()
        if now >= next_check:
            try:
                requests = opencode.pending()
            except OpenCodeError as error:
                if status != "offline":
                    print(error, flush=True)
                requests = []
                current_status = "offline"
            else:
                current_status = "ready"
                if status in (None, "offline"):
                    print("OpenCode connected. Watching for permission requests.", flush=True)
            command = console_command(requests)
            current = requests[0] if command else None
            if requests and not command:
                current_status = "desktop"
            if current != active or current_status != status:
                if current_status == "desktop":
                    print("Review the pending requests in the OpenCode terminal.", flush=True)
                # fixed: a decision for an old request cannot apply to the next one.
                session = uuid4().hex[:16]
                active, status = current, current_status
                task = ({"t": "task", "id": "opencode", "title": "Shell command", "s": "waiting",
                         "text": "", "q": command} if command else None)
            next_check = time.monotonic() + 0.5

        if (active is not None and event is not None and event.get("t") == "answer"
                and event.get("session") == session and event.get("id") == "opencode"
                and type(event.get("approve")) is bool):
            approve = event["approve"]
            try:
                accepted = opencode.reply(active, approve)
            except OpenCodeError as error:
                print(error, flush=True)
                accepted = False
                status = "offline"
            if accepted:
                result = "approved" if approve else "denied"
                task = {**task, "s": result, "text": task["q"], "q": ""}
            else:
                session = uuid4().hex[:16]
                task = None
            active = None
            next_check = 0

        if hello or previous != (session, status, task):
            send_snapshot(connection, session, [task] if task else [], opencode_status=status)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", default="none", help="serial port or 'none' for the terminal demo")
    parser.add_argument("--opencode", action="store_true", help="show live requests from the local OpenCode 2 server")
    args = parser.parse_args()
    port = args.port
    opencode = None
    if args.opencode:
        if port == "none":
            parser.error("--opencode requires a serial port, such as COM9")
        password = os.environ.get("OPENCODE_PASSWORD")
        if not password:
            parser.error("Set OPENCODE_PASSWORD to the local OpenCode server password.")
        opencode = OpenCodePermissions(password, os.getcwd())
    if port == "none":
        run_demo()
        return

    try:
        import serial
    except ImportError:
        mode = " --opencode" if args.opencode else ""
        sys.exit(f"Run from the repo root: uv run --project host host/host_serial.py {port}{mode}")
    try:
        with serial.Serial(port, BAUD_RATE, timeout=0.1, write_timeout=1) as connection:
            if opencode is not None:
                run_opencode(connection, opencode)
            else:
                run_demo(connection)
    except serial.SerialException as error:
        sys.exit(f"Serial connection to {port} failed: {error}\n"
                 "Close Arduino's serial monitor and check the port name.")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
