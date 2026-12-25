#!/usr/bin/env python3
r"""CODA over USB for coda.py: a bridge on Windows between the phone's serial port and a TCP port of this PC.

CODA on the phone set to USB listens on the serial port Nokia's cable driver makes ("Nokia E7-00 USB Serial Port", a
COM port); the bridge serves it as CODA serves WLAN, so coda.py and every script stay as they are:

    python -I tools/symbian/coda/usb_bridge.py COM3            then coda.py 127.0.0.1:1534 hello
    python -I tools/symbian/coda/usb_bridge.py COM3 1535       another TCP port
    python -I tools/symbian/coda/usb_bridge.py test            the framing's own check, without a phone

It listens on 127.0.0.1 only: WSL reaches that address when its networking is mirrored (.wslconfig). One client at a
time, the port open only while a client is there; a client may be silent as long as it likes, every wait for the port
ends by itself. Ctrl+C ends the bridge. Add -v to see every message.

The frame on the serial line: 01, a protocol's number (92 for CODA's TCF), the length in two bytes, the high one
first, the message without TCP's end 03 01. A message of 1022 bytes or more goes in chunks of at most 1022 bytes, each
in a frame of its own behind two bytes: FE for the first chunk and 00 for the next ones, then how many are still to
come. The PC asks with FC 1F whether CODA is there, CODA answers with FC F1 and its version. Facts:
.claude/docs/architecture.md "Running on the phone without hands: CODA".
"""

import ctypes
import os
import socket
import sys
import threading
import time

END = b"\x03\x01"
START = 0x01
TCF = 0x92
PING, PONG = b"\xfc\x1f", b"\xfc\xf1"
CHUNK = 0x400 - 2       # what a chunk holds behind its two bytes
LONGEST = 256 * CHUNK   # the count of the chunks still to come is one byte
HELLO = b'E\x00Locator\x00Hello\x00["Locator"]\x00'


class BridgeError(Exception):
    pass


def frame(message):
    """A message as it goes on the serial line: one frame, or a frame for each chunk."""
    def one(body):
        return bytes((START, TCF)) + len(body).to_bytes(2, "big") + body

    if len(message) < CHUNK:
        return one(message)
    if len(message) > LONGEST:
        raise BridgeError(f"a message of {len(message)} bytes: the serial line takes {LONGEST}")
    pieces = [message[at:at + CHUNK] for at in range(0, len(message), CHUNK)]
    return b"".join(one(bytes((0x00 if index else 0xFE, len(pieces) - 1 - index)) + piece)
                    for index, piece in enumerate(pieces))


class Unframer:
    """Takes the serial line's bytes as they come and gives the whole messages."""

    def __init__(self):
        self.buffer = bytearray()
        self.long = None        # the chunks of a long message so far

    def feed(self, data):
        self.buffer += data
        messages = []
        while len(self.buffer) >= 4:
            if self.buffer[0] != START or not 0x90 <= self.buffer[1] <= 0x95:
                # Not a frame's start (a line joined in the middle): on to the next byte that may be one.
                following = self.buffer.find(START, 1)
                del self.buffer[:following if following > 0 else len(self.buffer)]
                continue
            length = int.from_bytes(self.buffer[2:4], "big")
            if len(self.buffer) < 4 + length:
                break
            protocol, body = self.buffer[1], bytes(self.buffer[4:4 + length])
            del self.buffer[:4 + length]
            if protocol != TCF or not body:
                continue
            if len(body) > 2 and body[0] in (0xFE, 0x00):
                if body[0] == 0xFE:
                    self.long = bytearray()
                if self.long is None:
                    continue    # its first chunk was before our time
                self.long += body[2:]
                if body[1] == 0:
                    messages.append(bytes(self.long))
                    self.long = None
            else:
                messages.append(body)
        return messages


class DCB(ctypes.Structure):
    _fields_ = [("DCBlength", ctypes.c_uint32), ("BaudRate", ctypes.c_uint32), ("flags", ctypes.c_uint32),
                ("wReserved", ctypes.c_uint16), ("XonLim", ctypes.c_uint16), ("XoffLim", ctypes.c_uint16),
                ("ByteSize", ctypes.c_uint8), ("Parity", ctypes.c_uint8), ("StopBits", ctypes.c_uint8),
                ("XonChar", ctypes.c_char), ("XoffChar", ctypes.c_char), ("ErrorChar", ctypes.c_char),
                ("EofChar", ctypes.c_char), ("EvtChar", ctypes.c_char), ("wReserved1", ctypes.c_uint16)]


class Overlapped(ctypes.Structure):
    _fields_ = [("Internal", ctypes.c_void_p), ("InternalHigh", ctypes.c_void_p), ("Offset", ctypes.c_uint32),
                ("OffsetHigh", ctypes.c_uint32), ("hEvent", ctypes.c_void_p)]


class SerialPort:
    """A COM port of Windows; reading and writing may go on at the same time in two threads. Every wait ends."""

    def __init__(self, name):
        self.kernel = kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateFileW.restype = kernel.CreateEventW.restype = ctypes.c_void_p
        self.name = name
        self.handle = kernel.CreateFileW("\\\\.\\" + name, ctypes.c_uint32(0xC0000000), 0, None, 3, 0x40000000, None)
        if self.handle == ctypes.c_void_p(-1).value:
            error = ctypes.get_last_error()
            raise BridgeError(f"{name}: " + {2: "no such port", 5: "in use by another program"}.get(
                error, ctypes.FormatError(error)))
        self.handle = ctypes.c_void_p(self.handle)
        self.events = [ctypes.c_void_p(kernel.CreateEventW(None, True, False, None)) for _ in range(2)]
        state = DCB(DCBlength=ctypes.sizeof(DCB))
        # 115200 8N1 (USB does not care), binary, no flow control. A read ends with the first bytes there are, or
        # empty after 100 ms.
        timeouts = (ctypes.c_uint32 * 5)(0xFFFFFFFF, 0xFFFFFFFF, 100, 0, 0)
        ok = kernel.GetCommState(self.handle, ctypes.byref(state))
        state.BaudRate, state.flags = 115200, 1
        state.ByteSize, state.Parity, state.StopBits = 8, 0, 0
        if not (ok and kernel.SetCommState(self.handle, ctypes.byref(state)) and
                kernel.SetCommTimeouts(self.handle, timeouts)):
            error = ctypes.get_last_error()
            self.close()
            raise BridgeError(f"{name}: not set up: {ctypes.FormatError(error)}")
        kernel.PurgeComm(self.handle, 0x0C)

    def transfer(self, function, event, buffer, count, timeout):
        """One overlapped read or write; the bytes done. After `timeout` seconds it is given up."""
        overlapped, done = Overlapped(hEvent=event), ctypes.c_uint32()
        self.kernel.ResetEvent(event)
        if not function(self.handle, buffer, count, None, ctypes.byref(overlapped)):
            error = ctypes.get_last_error()
            if error != 997:    # ERROR_IO_PENDING
                raise BridgeError(f"{self.name}: {ctypes.FormatError(error)}")
            if self.kernel.WaitForSingleObject(event, int(timeout * 1000)) != 0:
                self.kernel.CancelIoEx(self.handle, ctypes.byref(overlapped))
        if not self.kernel.GetOverlappedResult(self.handle, ctypes.byref(overlapped), ctypes.byref(done), True):
            error = ctypes.get_last_error()
            if error != 995:    # ERROR_OPERATION_ABORTED: given up above
                raise BridgeError(f"{self.name}: {ctypes.FormatError(error)}")
        return done.value

    def read(self):
        """The bytes that came, at most 0.1 s waited; empty when none did."""
        buffer = ctypes.create_string_buffer(65536)
        count = self.transfer(self.kernel.ReadFile, self.events[0], buffer, len(buffer), 2.0)
        return buffer.raw[:count]

    def write(self, data):
        done = self.transfer(self.kernel.WriteFile, self.events[1], data, len(data), 20.0)
        if done != len(data):
            raise BridgeError(f"{self.name}: {done} of {len(data)} bytes written in 20 s")

    def close(self):
        for handle in [self.handle] + self.events:
            self.kernel.CloseHandle(handle)


def show(verbose, direction, message):
    if verbose:
        print(f"{time.monotonic():.3f} {direction} {len(message)}", message.replace(b"\x00", b"|")[:200], flush=True)


def greet(port, unframer, verbose, seconds=8.0):
    """Asks until CODA answers; its version. What came before the answer belongs to an older client."""
    deadline = time.monotonic() + seconds
    asked = 0.0
    while time.monotonic() < deadline:
        if time.monotonic() - asked >= 2.0:
            port.write(frame(PING))
            asked = time.monotonic()
        for message in unframer.feed(port.read()):
            show(verbose, "phone", message)
            if message.startswith(PONG):
                return message[len(PONG):].rstrip(b"\x00").decode("latin-1")
    raise BridgeError(f"CODA does not answer on {port.name}: is its connection on the phone set to USB?")


def serve(client, port, verbose):
    """One client from its connection to its end."""
    unframer = Unframer()
    version = greet(port, unframer, verbose)
    show(verbose, "pong", version.encode())
    port.write(frame(HELLO))
    failures = []
    over = threading.Event()

    def from_phone():
        try:
            while not over.is_set():
                for message in unframer.feed(port.read()):
                    show(verbose, "phone", message)
                    if not message.startswith(PONG):
                        client.sendall(message + END)
        except (BridgeError, OSError) as error:
            if not over.is_set():
                failures.append(error)
                try:
                    client.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

    reader = threading.Thread(target=from_phone, daemon=True)
    reader.start()
    try:
        buffer = b""
        while True:
            data = client.recv(65536)
            if not data:
                break
            buffer += data
            while END in buffer:
                message, buffer = buffer.split(END, 1)
                show(verbose, "client", message)
                port.write(frame(message))
    except OSError as error:
        if not failures:
            failures.append(error)
    finally:
        over.set()
        reader.join(5.0)
    if failures:
        raise BridgeError(str(failures[0]))


def test():
    """The framing without a phone: short and long messages, the line cut anywhere, rubbish before a frame."""
    messages = [b"E\x00Locator\x00Hello\x00", b"x", bytes(range(1, 256)) * 3, b"a" * (CHUNK - 1), b"b" * CHUNK,
                b"c" * (CHUNK + 1), os.urandom(CHUNK * 43 + 700)]
    assert frame(PING) == b"\x01\x92\x00\x02\xfc\x1f"
    assert frame(b"a" * CHUNK)[:6] == b"\x01\x92\x04\x00\xfe\x00"
    long = frame(b"a" * (CHUNK + 1))
    assert long[:6] == b"\x01\x92\x04\x00\xfe\x01" and long[-7:] == b"\x01\x92\x00\x03\x00\x00a"
    line = b"rubbish\x01\x02" + b"\x01\x90\x00\x01p" + b"".join(frame(message) for message in messages)
    for step in (1, 3, 1024, len(line)):
        unframer, found = Unframer(), []
        for at in range(0, len(line), step):
            found += unframer.feed(line[at:at + step])
        assert found == messages, step
    try:
        frame(b"a" * (LONGEST + 1))
    except BridgeError:
        pass
    else:
        raise AssertionError("a message too long was framed")
    print("the framing's check passed")


def main(arguments):
    verbose = "-v" in arguments
    arguments = [argument for argument in arguments if argument != "-v"]
    if arguments == ["test"]:
        test()
        return 0
    if not 1 <= len(arguments) <= 2 or (len(arguments) == 2 and not arguments[1].isdigit()):
        print(__doc__)
        return 2
    listener = socket.create_server(("127.0.0.1", int(arguments[1]) if len(arguments) == 2 else 1534))
    listener.settimeout(0.5)    # so that Ctrl+C is seen
    print(f"{arguments[0]} served at 127.0.0.1:{listener.getsockname()[1]}", flush=True)
    while True:
        try:
            client, _ = listener.accept()
        except socket.timeout:
            continue
        client.settimeout(None)
        port = None
        try:
            port = SerialPort(arguments[0])
            serve(client, port, verbose)
        except (BridgeError, OSError) as error:
            print(f"{time.strftime('%H:%M:%S')} {error}", file=sys.stderr, flush=True)
        finally:
            client.close()
            if port:
                port.close()


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except KeyboardInterrupt:
        sys.exit(0)
    except (BridgeError, OSError) as error:
        print("usb_bridge:", error, file=sys.stderr)
        sys.exit(1)
