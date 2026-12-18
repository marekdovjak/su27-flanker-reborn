#!/usr/bin/env python3
r"""A small console client for CODA, the debug agent on Symbian Belle phones, over WLAN (TCP).

CODA speaks TCF: each message is fields separated by NUL and ends with the bytes 03 01. A command is
"C", token, service, command, then each argument as JSON; the answer is "R", token, then JSON values; events are
"E", service, event, JSON values. The phone greets with the event Locator Hello and the list of its services; the
client answers with its own Hello. Facts: .claude/docs/architecture.md "Running on the phone without hands: CODA".

    python coda.py HOST:PORT hello                                 the phone's services
    python coda.py HOST:PORT put LOCAL PHONE_PATH                  copy a file to the phone
    python coda.py HOST:PORT get PHONE_PATH [LOCAL]                copy a file from the phone (or print it)
    python coda.py HOST:PORT remove PHONE_PATH [--missing-ok]      delete a file on the phone
    python coda.py HOST:PORT install PACKAGE.sisx [DRIVE]          copy to C:\Data and install, no questions asked
    python coda.py HOST:PORT run EXE [ARG ...] [--timeout S] [--after S] [--poll S]
                                                                   start a program in \sys\bin, wait for its end
                                                                   (asks nothing for --after s, then every --poll s)
    python coda.py HOST:PORT call SERVICE COMMAND [JSON ...]      one raw command, its answer and events printed

The address is the one CODA shows on the phone when its connection is WLAN. Add -v to see every message.
"""

import base64
import json
import math
import socket
import sys
import time

END = b"\x03\x01"


class CodaError(Exception):
    pass


class Coda:
    def __init__(self, address, timeout=20.0, verbose=False):
        host, port = address.rsplit(":", 1)
        self.socket = socket.create_connection((host, int(port)), timeout=timeout)
        self.socket.settimeout(timeout)
        self.timeout = timeout
        self.buffer = b""
        self.token = 0
        self.events = []
        self.verbose = verbose
        self.services = []
        hello = self.wait_event(lambda service, name, values: service == "Locator" and name == "Hello")
        self.services = hello[2][0] if hello[2] else []
        self.send(b"E\x00Locator\x00Hello\x00" + json.dumps(["Locator"]).encode() + b"\x00")

    def close(self):
        self.socket.close()

    def send(self, body):
        if self.verbose:
            print("send", body.replace(b"\x00", b"|")[:300], file=sys.stderr)
        self.socket.sendall(body + END)

    def receive(self):
        while END not in self.buffer:
            data = self.socket.recv(65536)
            if not data:
                raise CodaError("the phone closed the connection")
            self.buffer += data
        message, self.buffer = self.buffer.split(END, 1)
        if self.verbose:
            print("recv", message.replace(b"\x00", b"|")[:300], file=sys.stderr)
        # 03 02: the phone could not read the last message; it closes the connection after this.
        if message[:2] == b"\x03\x02":
            raise CodaError("the phone rejected the message: " + message[2:].rstrip(b"\x00").decode("utf-8", "replace"))
        return message

    @staticmethod
    def fields(message):
        parts = message.split(b"\x00")
        if parts and parts[-1] == b"":
            parts.pop()
        return parts

    @staticmethod
    def decode(field):
        if field == b"":
            return None
        try:
            return json.loads(field.decode("utf-8", "replace"))
        except ValueError:
            return field.decode("utf-8", "replace")

    def handle_event(self, message):
        parts = self.fields(message)
        service = parts[1].decode() if len(parts) > 1 else ""
        name = parts[2].decode() if len(parts) > 2 else ""
        values = [self.decode(field) for field in parts[3:]]
        event = (service, name, values)
        self.events.append(event)
        return event

    def wait_event(self, wanted, timeout=None):
        for event in self.events:
            if wanted(*event):
                self.events.remove(event)
                return event
        deadline = None if timeout is None else time.monotonic() + timeout
        while True:
            if deadline is not None:
                left = deadline - time.monotonic()
                if left <= 0:
                    raise CodaError("no such event in time")
                self.socket.settimeout(left)
            try:
                message = self.receive()
            except socket.timeout:
                raise CodaError("no such event in time")
            if message[:1] == b"E":
                event = self.handle_event(message)
                if wanted(*event):
                    self.events.remove(event)
                    return event

    def command(self, service, name, *arguments):
        """Sends one command and returns its answer's values; events met on the way are kept in self.events."""
        self.token += 1
        token = str(self.token).encode()
        body = b"C\x00" + token + b"\x00" + service.encode() + b"\x00" + name.encode() + b"\x00"
        # Compact JSON: CODA's parser rejects the space json.dumps puts after a comma ("JSON syntax error").
        body += b"".join(json.dumps(argument, separators=(",", ":")).encode() + b"\x00" for argument in arguments)
        self.socket.settimeout(self.timeout)
        self.send(body)
        while True:
            message = self.receive()
            kind = message[:1]
            if kind == b"E":
                self.handle_event(message)
                continue
            parts = self.fields(message)
            # Only "R" (the answer) and "N" (unknown command) end a command; "P" (progress) and "F" (flow control)
            # do not.
            if kind not in (b"R", b"N") or len(parts) < 2 or parts[1] != token:
                continue
            if kind == b"N":
                raise CodaError(f"{service} {name}: the phone does not know this command")
            return [self.decode(field) for field in parts[2:]]

    @staticmethod
    def error_of(value):
        if isinstance(value, dict) and ("Code" in value or "Format" in value):
            return value
        return None


# TCF FileSystem open flags.
READ, WRITE, CREATE, TRUNCATE = 0x01, 0x02, 0x08, 0x10
CHUNK = 32 * 1024


def check(values, what):
    error = Coda.error_of(values[0]) if values else None
    if error:
        raise CodaError(f"{what}: {error.get('Format', error)}")
    return values


def put(coda, local, remote):
    data = open(local, "rb").read()
    handle = check(coda.command("FileSystem", "open", remote, WRITE | CREATE | TRUNCATE, {}), f"open {remote}")[1]
    try:
        for offset in range(0, len(data), CHUNK):
            chunk = base64.b64encode(data[offset:offset + CHUNK]).decode()
            check(coda.command("FileSystem", "write", handle, offset, chunk), f"write {remote}")
    except BaseException:
        coda.command("FileSystem", "close", handle)
        raise
    check(coda.command("FileSystem", "close", handle), f"close {remote}")
    return len(data)


def get(coda, remote):
    handle = check(coda.command("FileSystem", "open", remote, READ, {}), f"open {remote}")[1]
    data = b""
    try:
        while True:
            # The answer is data (base64), error, end of file.
            values = coda.command("FileSystem", "read", handle, len(data), CHUNK)
            if len(values) < 3:
                raise CodaError(f"read {remote}: an answer of {len(values)} values")
            error = Coda.error_of(values[1])
            if error:
                raise CodaError(f"read {remote}: {error.get('Format', error)}")
            if values[0]:
                data += base64.b64decode(values[0])
            if values[2] or not values[0]:
                break
    finally:
        coda.command("FileSystem", "close", handle)
    return data


def remove(coda, remote, missing_ok=False):
    """Deletes a file on the phone; with missing_ok a file that is not there is no error."""
    error = Coda.error_of(coda.command("FileSystem", "remove", remote)[0])
    # Symbian's KErrNotFound (-1) comes as AltCode 0xFFFFFFFF.
    if error and not (missing_ok and error.get("AltCode") in (-1, 0xFFFFFFFF)):
        raise CodaError(f"remove {remote}: {error.get('Format', error)}")


def install(coda, package, drive="C"):
    name = package.replace("\\", "/").rsplit("/", 1)[-1]
    remote = "C:\\Data\\" + name
    put(coda, package, remote)
    try:
        check(coda.command("SymbianInstall", "install", remote, drive), f"install {name}")
    finally:
        remove(coda, remote, missing_ok=True)
    return remote


def run(coda, executable, arguments, timeout=60.0, after=0.0, poll=2.0):
    """Starts a program and waits for its end; returns (process id, True when it ended, False on timeout).

    CODA sends no "exited" event for a process it does not debug, and keeps an ended process's context while the
    connection that started it is open; so the client asks for the system's threads (SymbianOSData getThreads)
    until none belongs to the process. The exit code is not known this way. Asking stalls the phone for tens of
    milliseconds, which shows in a program's timing: nothing is asked for the first `after` seconds, then every `poll`
    seconds."""
    values = check(coda.command("Processes", "start", "", executable, arguments, [], False), f"start {executable}")
    process = values[1]["ID"]
    os_id = int(values[1]["OSID"])
    deadline = time.monotonic() + timeout
    time.sleep(min(after, timeout))
    # Asks right after the quiet time (also when it reached the deadline), then every `poll` seconds.
    while True:
        threads = check(coda.command("SymbianOSData", "getThreads"), "getThreads")[1] or []
        if not any(thread.get("p_os_id") == os_id for thread in threads):
            return process, True
        left = deadline - time.monotonic()
        if left <= 0:
            return process, False
        time.sleep(min(poll, left))


def main(arguments):
    if len(arguments) < 2:
        print(__doc__)
        return 2
    coda = Coda(arguments[0], verbose="-v" in arguments)
    arguments = [argument for argument in arguments if argument != "-v"]
    action = arguments[1]
    if action == "hello":
        print("services:", ", ".join(coda.services))
    elif action == "put":
        print(put(coda, arguments[2], arguments[3]), "bytes written")
    elif action == "remove":
        missing_ok = "--missing-ok" in arguments
        remove(coda, arguments[2], missing_ok)
        print("removed", arguments[2])
    elif action == "get":
        data = get(coda, arguments[2])
        if len(arguments) > 3:
            open(arguments[3], "wb").write(data)
            print(len(data), "bytes read")
        else:
            sys.stdout.write(data.decode("latin-1"))
    elif action == "install":
        print("installed", install(coda, arguments[2], arguments[3] if len(arguments) > 3 else "C"))
    elif action == "run":
        rest = arguments[3:]
        options = {"--timeout": 60.0, "--after": 0.0, "--poll": 2.0}
        for option in options:
            if rest.count(option) > 1:
                raise CodaError(f"{option} given twice")
            if option in rest:
                index = rest.index(option)
                if index + 1 >= len(rest):
                    raise CodaError(f"{option} needs a number of seconds")
                try:
                    options[option] = float(rest[index + 1])
                except ValueError:
                    raise CodaError(f"{option} {rest[index + 1]}: not a number")
                del rest[index:index + 2]
        # Checked before anything starts on the phone.
        if not (math.isfinite(options["--timeout"]) and options["--timeout"] > 0):
            raise CodaError("--timeout must be a positive number")
        if not (math.isfinite(options["--after"]) and options["--after"] >= 0):
            raise CodaError("--after must be zero or more")
        if not (math.isfinite(options["--poll"]) and options["--poll"] > 0):
            raise CodaError("--poll must be a positive number")
        timeout = options["--timeout"]
        started = time.monotonic()
        process, ended = run(coda, arguments[2], rest, timeout, options["--after"], options["--poll"])
        if not ended:
            print(process, "still running after", timeout, "s")
            coda.close()
            return 1
        print(process, "ended after about", round(time.monotonic() - started, 1), "s")
    elif action == "call":
        values = coda.command(arguments[2], arguments[3], *[json.loads(a) for a in arguments[4:]])
        print(json.dumps(values, indent=1))
        time.sleep(1)
        coda.socket.settimeout(1)
        try:
            while True:
                message = coda.receive()
                if message[:1] == b"E":
                    coda.handle_event(message)
        except (socket.timeout, CodaError):
            pass
        for event in coda.events:
            print("event", json.dumps(event)[:500])
    coda.close()
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (CodaError, OSError) as error:
        print("coda:", error, file=sys.stderr)
        sys.exit(1)
