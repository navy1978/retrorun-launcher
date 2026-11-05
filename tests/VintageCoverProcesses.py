"""Exercise stable vectors and atomic cross-process scrape/UI cache publication."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess, sys, tempfile
exe, source = map(Path, sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-vintage-processes-') as temp:
    def run():
        result = subprocess.run([str(exe),str(source),temp,'--vector'],capture_output=True,text=True,check=True,timeout=20)
        vector = result.stdout.strip()
        assert vector.startswith('cbf29ce484222325 af63dc4c8601ec8c '),vector
        return vector
    with ThreadPoolExecutor(max_workers=2) as pool:
        a,b=list(pool.map(lambda _:run(),range(2)))
    assert a==b==run(),(a,b)
    cache=Path(temp)/'cache'
    assert len(list(cache.glob('*.png')))==1
    assert not list(cache.glob('*.tmp.*'))
    print('Three independent processes agree:',a)
