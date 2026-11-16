"""The actual GUI lookup rejects ABI 1, even with its old cached library variable."""
from pathlib import Path
import subprocess,sys,tempfile
source=Path(sys.argv[1]);cmake=sys.argv[2] if len(sys.argv)>2 else 'cmake'
text=(source/'CMakeLists.txt').read_text()
start=text.index('    find_library(RETRORUN_FRONTEND_BACKEND_ABI7_LIBRARY')
lookup=text[start:text.index('    add_library(retrorun-frontend-backend',start)]
with tempfile.TemporaryDirectory(prefix='rr-backend-abi-') as directory:
    root=Path(directory);lib=root/'usr/lib';lib.mkdir(parents=True)
    (lib/'libretrorun-frontend-backend.so.1').write_bytes(b'old ABI fixture')
    (lib/'libretrorun-frontend-backend.so.2').write_bytes(b'old ABI 2 fixture')
    (lib/'libretrorun-frontend-backend.so.3').write_bytes(b'old ABI 3 fixture')
    (lib/'libretrorun-frontend-backend.so.4').write_bytes(b'old ABI 4 fixture')
    (lib/'libretrorun-frontend-backend.so.5').write_bytes(b'previous player layout fixture')
    (lib/'libretrorun-frontend-backend.so.6').write_bytes(b'previous overlay layout fixture')
    (lib/'libretrorun-frontend-backend.so').symlink_to('libretrorun-frontend-backend.so.1')
    script=root/'check.cmake';script.write_text(f'''set(CMAKE_FIND_ROOT_PATH "{root}")
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_LIBRARY_PATH /usr/lib)
set(CMAKE_FIND_LIBRARY_PREFIXES lib)
set(CMAKE_FIND_LIBRARY_SUFFIXES .so .dylib)
set(RETRORUN_FRONTEND_BACKEND_LIBRARY "{lib}/libretrorun-frontend-backend.so" CACHE FILEPATH "legacy cache")
set(RETRORUN_FRONTEND_BACKEND_ABI2_LIBRARY "{lib}/libretrorun-frontend-backend.so.2" CACHE FILEPATH "previous ABI cache")
set(RETRORUN_FRONTEND_BACKEND_ABI5_LIBRARY "{lib}/libretrorun-frontend-backend.so.5" CACHE FILEPATH "previous player ABI cache")
set(RETRORUN_FRONTEND_BACKEND_ABI6_LIBRARY "{lib}/libretrorun-frontend-backend.so.6" CACHE FILEPATH "previous overlay ABI cache")
{lookup}
message(STATUS "Resolved: ${{RETRORUN_FRONTEND_BACKEND_ABI7_LIBRARY}}")
''')
    old=subprocess.run([cmake,'-P',str(script)],capture_output=True,text=True,timeout=10)
    assert old.returncode!=0 and 'ABI 7' in old.stderr,(old.stdout,old.stderr)
    (lib/'libretrorun-frontend-backend.so.7').write_bytes(b'new ABI fixture')
    new=subprocess.run([cmake,'-P',str(script)],capture_output=True,text=True,timeout=10)
    assert new.returncode==0 and str(lib/'libretrorun-frontend-backend.so.7') in new.stdout,(new.stdout,new.stderr)
print('GUI refuses ABI 1–6 and requires ABI 7 despite a stale legacy cache')
