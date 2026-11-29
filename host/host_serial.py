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
MAX_CONSOLE_TASKS = 3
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


def poll_opencode(projects):
    active = {}
    errors = {}
    review_on_laptop = False
    for index, project in enumerate(projects):
        try:
            requests = project.pending()
        except OpenCodeError as error:
            errors[project.directory] = str(error)
            continue
        if not requests:
            continue
        command = console_command(requests)
        if not command or len(active) >= MAX_CONSOLE_TASKS:
            review_on_laptop = True
            continue
        task_id = f"opencode-{index}"
        title = "Shell command"
        if len(projects) > 1:
            folder = os.path.basename(project.directory) or project.directory
            # The screen reads plain ASCII labels and accepts up to 24 characters.
            title = folder.encode("ascii", "replace").decode("ascii")[:24]
        task = {"t": "task", "id": task_id, "title": title, "s": "waiting", "text": "", "q": command}
        active[task_id] = (project, requests[0], task)

    status = "ready"
    if len(errors) == len(projects):
        status = "offline"
    elif review_on_laptop:
        status = "desktop"
    return active, status, errors


def run_opencode(connection, projects):
    session = uuid4().hex[:16]
    active = {}
    tasks = {}
    errors = {}
    status = None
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

        previous = (session, status, tasks)
        now = time.monotonic()
        if now >= next_check:
            current, current_status, current_errors = poll_opencode(projects)
            for directory, error in current_errors.items():
                if errors.get(directory) != error:
                    print(f"{directory}: {error}", flush=True)
            if status in (None, "offline") and current_status != "offline":
                print("OpenCode connected. Watching for permission requests.", flush=True)
            if current_status == "desktop" and status != "desktop":
                print("Review the remaining requests in the OpenCode terminal.", flush=True)
            # fixed: replaced or removed rows need a new USB session to clear the screen and reject old answers.
            if any(task_id not in current or current[task_id] != active.get(task_id) for task_id in tasks):
                session = uuid4().hex[:16]
            active, status, errors = current, current_status, current_errors
            tasks = {task_id: task for task_id, (_, _, task) in active.items()}
            next_check = time.monotonic() + 0.5

        task_id = event.get("id") if event is not None else None
        if (isinstance(task_id, str) and task_id in active and event.get("t") == "answer"
                and event.get("session") == session
                and type(event.get("approve")) is bool):
            approve = event["approve"]
            project, permission, task = active.pop(task_id)
            tasks = tasks.copy()
            try:
                accepted = project.reply(permission, approve)
            except OpenCodeError as error:
                print(f"{project.directory}: {error}", flush=True)
                accepted = False
                if len(projects) == 1:
                    status = "offline"
            if accepted:
                result = "approved" if approve else "denied"
                tasks[task_id] = {**task, "s": result, "text": task["q"], "q": ""}
            else:
                session = uuid4().hex[:16]
                del tasks[task_id]
            next_check = 0

        if hello or previous != (session, status, tasks):
            send_snapshot(connection, session, tasks.values(), opencode_status=status)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", default="none", help="serial port or 'none' for the terminal demo")
    parser.add_argument("--opencode", action="store_true", help="show live requests from the local OpenCode 2 server")
    parser.add_argument("--directory", action="append", metavar="PATH",
                        help="OpenCode project to watch. Repeat for each project. Defaults to the current folder.")
    args = parser.parse_args()
    port = args.port
    projects = []
    if args.directory and not args.opencode:
        parser.error("--directory requires --opencode")
    if args.opencode:
        if port == "none":
            parser.error("--opencode requires a serial port, such as COM9")
        password = os.environ.get("OPENCODE_PASSWORD")
        if not password:
            parser.error("Set OPENCODE_PASSWORD to the local OpenCode server password.")
        directories = {}
        for path in args.directory or [os.getcwd()]:
            directory = os.path.abspath(path)
            if not os.path.isdir(directory):
                parser.error(f"OpenCode project folder does not exist: {directory}")
            directories.setdefault(os.path.normcase(directory), directory)
        projects = [OpenCodePermissions(password, directory) for directory in directories.values()]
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
            if projects:
                run_opencode(connection, projects)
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
