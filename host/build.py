"""Build the engine natively on a Linux PC (see host_pin.cpp) and set up a run
directory. Usage (Linux / WSL): python3 host/build.py <sdk> <out-dir>
The run directory gets romfs/ (the engine files), save:/ and the binary
scratch-host; copy a project in as "game:test.sb3" and run ./scratch-host there."""
import glob, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

sdk, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
proj = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
b = json.load(open(os.path.join(proj, 'pin.json'), encoding='utf-8'))['build']
objdir = os.path.join(out, 'obj')
os.makedirs(objdir, exist_ok=True)

srcs = []
for pat in b['sources']:
    srcs += sorted(glob.glob(os.path.join(proj, pat)))
srcs = [s for s in srcs if not s.endswith(os.path.join('ScratchEverywhere', 'source', 'main.cpp'))]  # upstream's main()
srcs.append(os.path.join(proj, 'host', 'host_pin.cpp'))
inc = ['-I', os.path.join(proj, 'host')]
for i in b['include']:
    inc += ['-I', os.path.join(proj, i)]
inc += ['-I', os.path.join(sdk, 'include')]
defs = ['-D' + d for d in b['defines'] if not d.startswith('__STDC_NO')] + ['-DPIN_HOST', '-DSE_NO_LIBDLGMOD'] + (['-DPIN_HOST_DEBUG'] if os.environ.get('HOST_DEBUG') else [])
common = ['-O1', '-g', '-w', '-include', os.path.join(proj, 'host', 'host_decls.h')] + defs + inc

def compile_one(src):
    rel = os.path.relpath(src, proj).replace('/', '_').replace('\\', '_')
    obj = os.path.join(objdir, rel + '.o')
    if os.path.exists(obj) and os.path.getmtime(obj) > os.path.getmtime(src) and src.endswith('.c'):
        return obj, None
    if src.endswith('.c'):
        cmd = ['gcc', '-std=gnu11'] + common + ['-c', src, '-o', obj]
    else:
        cmd = ['g++', '-std=c++17', '-fno-exceptions', '-fno-rtti'] + common + ['-c', src, '-o', obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return obj, (r.stderr if r.returncode else None)

with ThreadPoolExecutor(os.cpu_count()) as ex:
    res = list(ex.map(compile_one, srcs))
bad = [(o, e) for o, e in res if e]
for o, e in bad:
    print('==', o)
    print('\n'.join([l for l in e.splitlines() if 'error' in l][:8]))
if bad:
    sys.exit(f'{len(bad)} failed')
exe = os.path.join(out, 'scratch-host')
r = subprocess.run(['g++', '-o', exe] + [o for o, _ in res] + ['-static-libstdc++', '-lm'], capture_output=True, text=True)
if r.returncode:
    print('\n'.join(r.stderr.splitlines()[:40]))
    sys.exit('link failed')
run = os.path.join(out, 'run')
os.makedirs(os.path.join(run, 'save:'), exist_ok=True)
romfs = os.path.join(run, 'romfs')
if not os.path.exists(romfs):
    os.makedirs(romfs)
    os.symlink(os.path.join(proj, 'vendor', 'ScratchEverywhere', 'gfx'), os.path.join(romfs, 'gfx'))
print('built', exe)
