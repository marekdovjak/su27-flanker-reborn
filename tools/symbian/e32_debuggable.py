#!/usr/bin/env python3
r"""Marks an E32 image (a Symbian EXE or DLL) as debuggable: in place, or its copy inside an unsigned SIS package.

Belle's CODA on the 808 debugs only images with the flag KImageDebuggable (0x800 in the header's flags at 0x2C; the
SDK's elf2e32 sets it with --debuggable, the MMP keyword DEBUGGABLE). symbian-platform has no setting for it, and
its `symbian package` refuses an image with the flag ("Unsupported E32 image profile"), so B's build marks the
image inside the package it made, before signing.

The image's header CRC (at 0x14) covers the header (up to the code's offset, at 0x64) with the CRC field holding
0xC90FDAA2 while it is computed: a reflected CRC-32 (polynomial 0xEDB88320) that starts from 0 and is not inverted.
In the package, the controller holds each file's SHA-1, and SISContents starts with two CRC-16 fields (CCITT,
polynomial 0x1021, starting from 0, not reflected): type 34 over the whole controller field, type 35 over the whole
data field. The image must be stored uncompressed (symbian-platform stores it so). Every old value is checked
first, so a file of another layout is refused, not damaged.

    python e32_debuggable.py IMAGE.exe                     mark the image
    python e32_debuggable.py --sis PACKAGE.sis IMAGE.exe   mark IMAGE's copy in the unsigned PACKAGE (IMAGE is
                                                           not changed)
"""

import hashlib
import os

import struct
import sys

SIGNATURE = b"EPOC"
FLAGS, CRC, CODE_OFFSET = 0x2C, 0x14, 0x64
DEBUGGABLE = 0x800
CRC_WHILE_COMPUTED = 0xC90FDAA2


def header_crc(header):
    data = bytearray(header)
    struct.pack_into("<I", data, CRC, CRC_WHILE_COMPUTED)
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xEDB88320 if crc & 1 else 0)
    return crc


def marked(image, name):
    """The image with the flag set (and its CRC), or None when it already has it."""
    image = bytearray(image)
    if len(image) < 0x80 or image[0x10:0x14] != SIGNATURE:
        raise ValueError(f"{name}: not an E32 image")
    size, = struct.unpack_from("<I", image, CODE_OFFSET)
    if not 0x7C <= size <= len(image):
        raise ValueError(f"{name}: a header of {size} bytes")
    if header_crc(image[:size]) != struct.unpack_from("<I", image, CRC)[0]:
        raise ValueError(f"{name}: the header's CRC does not match; not changed")
    flags, = struct.unpack_from("<I", image, FLAGS)
    if flags & DEBUGGABLE:
        return None
    struct.pack_into("<I", image, FLAGS, flags | DEBUGGABLE)
    struct.pack_into("<I", image, CRC, header_crc(image[:size]))
    return bytes(image)


def replace_file(path, data):
    """Writes the whole file anew beside the old one, then puts it in its place: never a half-written file."""
    temporary = path + ".writing"
    with open(temporary, "wb") as file:
        file.write(data)
        file.flush()
        os.fsync(file.fileno())
    os.replace(temporary, path)


def mark(path):
    image = marked(open(path, "rb").read(), path)
    if image is None:
        return False
    replace_file(path, image)
    return True


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def sis_field(data, offset, limit):
    """(type, start of the body, end of the body) of the SIS field at offset, which must end by `limit`."""
    if offset + 8 > limit:
        raise ValueError("a SIS field's header runs past its parent")
    kind, length = struct.unpack_from("<II", data, offset)
    body = offset + 8
    if length & 0x80000000:
        if body + 4 > limit:
            raise ValueError("a SIS field's header runs past its parent")
        high, = struct.unpack_from("<I", data, body)
        length = (length & 0x7FFFFFFF) | (high << 31)
        body += 4
    if body + length > limit:
        raise ValueError("a SIS field runs past its parent")
    return kind, body, body + length


def sis_children(data, body, end):
    """The fields inside a field's body, as (start, type, body, end); each starts on a 4-byte boundary."""
    children = []
    offset = body
    while offset < end:
        child = sis_field(data, offset, end)
        children.append((offset,) + child)
        offset = child[2] + (-child[2] % 4)
    if offset != end + (-end % 4) and offset != end:
        raise ValueError("a SIS field's children do not fill it")
    return children


def mark_in_sis(package, image_path):
    data = bytearray(open(package, "rb").read())
    image = open(image_path, "rb").read()
    new_image = marked(image, image_path)
    if new_image is None:
        raise ValueError(f"{image_path}: already debuggable; mark the package's copy from the plain image")
    # The top level: the 16-byte header, then SISContents (12): the checksums (34, 35), the controller compressed
    # (3), the data (30).
    if len(data) < 16:
        raise ValueError(f"{package}: not a SIS file")
    kind, body, end = sis_field(data, 16, len(data))
    if kind != 12:
        raise ValueError(f"{package}: no SISContents")
    children = sis_children(data, body, end)
    kinds = [child[1] for child in children]
    if kinds != [34, 35, 3, 30] or any(child[3] - child[2] != 2 for child in children[:2]):
        raise ValueError(f"{package}: SISContents holds the fields {kinds}, not the two checksums, controller, data")
    (_, _, sum_controller_body, _), (_, _, sum_data_body, _) = children[0], children[1]
    (controller, _, controller_body, controller_end), (data_field, _, _, data_end) = children[2], children[3]
    # The controller stored uncompressed (algorithm 0), and not signed: a signature (39) would no longer match.
    if controller_end - controller_body < 12 or struct.unpack_from("<I", data, controller_body)[0] != 0:
        raise ValueError(f"{package}: the controller is compressed")
    inner_kind, inner_body, inner_end = sis_field(data, controller_body + 12, controller_end)
    if inner_kind != 13:
        raise ValueError(f"{package}: no SISController")
    if any(child[1] == 39 for child in sis_children(data, inner_body, inner_end)):
        raise ValueError(f"{package}: the package is signed; mark the unsigned package, then sign it")
    if struct.unpack_from("<H", data, sum_controller_body)[0] != crc16(data[controller:controller_end]) or \
            struct.unpack_from("<H", data, sum_data_body)[0] != crc16(data[data_field:data_end]):
        raise ValueError(f"{package}: its checksums do not match; not changed")
    # The image's bytes once in the data, its SHA-1 once in the controller.
    where = data.find(image, data_field, data_end)
    if where < 0 or data.find(image, where + 1, data_end) >= 0:
        raise ValueError(f"{package}: {image_path} is not stored once, uncompressed")
    digest = hashlib.sha1(image).digest()
    at = data.find(digest, controller, controller_end)
    if at < 0 or data.find(digest, at + 1, controller_end) >= 0:
        raise ValueError(f"{package}: the image's SHA-1 is not in the controller once (a compressed controller?)")
    data[where:where + len(image)] = new_image
    data[at:at + len(digest)] = hashlib.sha1(new_image).digest()
    struct.pack_into("<H", data, sum_controller_body, crc16(data[controller:controller_end]))
    struct.pack_into("<H", data, sum_data_body, crc16(data[data_field:data_end]))
    replace_file(package, bytes(data))


if __name__ == "__main__":
    arguments = sys.argv[1:]
    if not (len(arguments) == 1 or (len(arguments) == 3 and arguments[0] == "--sis")):
        print(__doc__)
        sys.exit(2)
    try:
        if len(arguments) == 3:
            mark_in_sis(arguments[1], arguments[2])
            print(arguments[1] + ": the copy of " + arguments[2] + " marked debuggable")
        else:
            print(arguments[0], "marked debuggable" if mark(arguments[0]) else "already debuggable")
    except (OSError, ValueError, struct.error) as error:
        print("e32_debuggable:", error, file=sys.stderr)
        sys.exit(1)
