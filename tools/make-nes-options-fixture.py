#!/usr/bin/env python3
"""Create original, non-game mapper-0 content for the developer metadata probe.

No commercial ROM/BIOS bytes: iNES header, a five-byte idle loop, blank CHR.
The probe loads/unloads this fixture without executing emulated frames.
"""
from pathlib import Path
import sys


def content():
    header = b'NES\x1a' + bytes([1, 1]) + bytes(10)
    program = bytearray([0xEA]) * 16384
    program[:5] = bytes([0x78, 0xD8, 0x4C, 0x02, 0x80])  # SEI; CLD; JMP $8002
    program[-6:] = bytes([0x02, 0x80, 0x00, 0x80, 0x02, 0x80])
    return header + program + bytes(8192)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: make-nes-options-fixture.py OUTPUT.nes')
    # Refuse replacement of existing content, including user games.
    with Path(sys.argv[1]).open('xb') as output:
        output.write(content())
