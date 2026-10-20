"""Decode an original synthetic Protracker fixture; no downloaded music/ROMs."""
import pathlib
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory(prefix="retrorun-module-probe-") as directory:
    root = pathlib.Path(directory)
    module = bytearray(1084 + 1024 + 64)
    module[:20] = b"RetroRun test tone   "
    module[42:44] = (32).to_bytes(2, "big")
    module[45] = 32
    module[48:50] = (32).to_bytes(2, "big")
    module[950] = 1
    module[1080:1084] = b"M.K."
    module[1084:1088] = bytes([1, 0xAC, 0x10, 0])
    module[-64:] = bytes(64 if i % 32 < 16 else 192 for i in range(64))
    valid = root / "synthetic.mod"
    valid.write_bytes(module)
    result = subprocess.run([sys.argv[1], str(valid)], capture_output=True, text=True, timeout=10)
    assert result.returncode == 0 and "nonzero=1" in result.stdout, result
    corrupt = root / "invalid.mod"
    corrupt.write_bytes(b"invalid module")
    for path in [corrupt, root / "missing.mod"]:
        assert subprocess.run([sys.argv[1], str(path)], capture_output=True, timeout=10).returncode != 0
print("Synthetic MOD decoding and invalid/missing module rejection passed")
