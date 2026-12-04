"""Restore compressed SAVE files with a legacy tail and with live records above 4 GiB."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def run_gdl(directory, expression):
    result = subprocess.run([*sys.argv[1:], "-quiet", "-e", expression], cwd=directory,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode or "OFFSET_TEST_OK" not in result.stdout.splitlines():
        raise RuntimeError(result.stdout)


def enable_sparse(stream):
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        import msvcrt

        handle = wintypes.HANDLE(msvcrt.get_osfhandle(stream.fileno()))
        returned = wintypes.DWORD()
        # Windows requires FSCTL_SET_SPARSE before creating a hole on NTFS.
        if not ctypes.windll.kernel32.DeviceIoControl(handle, 0x900C4, None, 0, None, 0,
                                                       ctypes.byref(returned), None):
            error = ctypes.WinError()
            if error.winerror not in (1, 50):  # invalid function / not supported
                raise error
            return False
        return True

    # Check for holes on this filesystem before extending by several GiB.
    stream.truncate(1024 * 1024)
    return os.fstat(stream.fileno()).st_blocks * 512 < 1024 * 1024


with tempfile.TemporaryDirectory() as directory:
    path = Path(directory) / "fixture.sav"
    run_gdl(directory, "p=ptr_new([17L,-23L,42L]) & save,p,filename='fixture.sav',/compress"
                       " & print,'OFFSET_TEST_OK'")
    restore = ("restore,'fixture.sav' & if ptr_valid(p) then "
               "if array_equal(*p,[17L,-23L,42L]) then print,'OFFSET_TEST_OK'")
    with path.open("r+b") as stream:
        original = bytearray(stream.read())
        if not enable_sparse(stream):
            print("Temporary filesystem does not support sparse files")
            sys.exit(77)
        stream.truncate((1 << 31) + 4096)
    run_gdl(directory, restore)

    # Insert a START_MARKER before the original records and relocate their absolute links.
    # Both RESTORE passes must seek to HEAP_DATA and the variable at their new offsets.
    first = (1 << 32) + 4096
    offset = 4
    while struct.unpack_from(">I", original, offset)[0] != 6:  # END_MARKER
        next_offset = struct.unpack_from(">I", original, offset + 4)[0]
        if not offset < next_offset < len(original):
            raise ValueError("Unexpected record offset in the small source file")
        relocated = next_offset + first - 4
        struct.pack_into(">II", original, offset + 4, relocated & 0xffffffff, relocated >> 32)
        offset = next_offset
    with path.open("r+b") as stream:
        stream.seek(4)
        stream.write(struct.pack(">IIII", 0, first & 0xffffffff, first >> 32, 0))
        stream.seek(first)
        stream.write(original[4:])
    run_gdl(directory, restore)
