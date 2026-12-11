"""Parallel compile for this engine with the SDK's own flags (pin.py's compile_one),
so `pin build` afterwards only links. Usage: python tools/pbuild.py <sdk> [-j N]
Prints each failing source with its first errors; exit 1 if any failed."""
import argparse, glob, importlib.util, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ap = argparse.ArgumentParser()
ap.add_argument('sdk')
ap.add_argument('-j', type=int, default=os.cpu_count() or 8)
ap.add_argument('--errors', type=int, default=6)
a = ap.parse_args()

spec = importlib.util.spec_from_file_location('pin', os.path.join(a.sdk, 'tools', 'pin.py'))
P = importlib.util.module_from_spec(spec)
sys.argv = ['pin']
spec.loader.exec_module(P)

class Fail(Exception):
    pass

def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise Fail(r.stderr)
P.run = run

proj_dir = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
proj = json.load(open(os.path.join(proj_dir, 'pin.json'), encoding='utf-8'))
b = proj['build']
tc = P.Toolchain()
P.build_sdk_libs(tc)
srcs = []
for pat in b['sources']:
    srcs += sorted(glob.glob(os.path.join(proj_dir, pat), recursive=True))
flags = P.base_cflags(tc) + ['-O2']
std = b.get('cxx_stdlib', 'pinstant')
if std == 'libstdc++':
    flags = P.stdlib_cflags(flags)
for inc in b.get('include', []):
    flags += ['-I', os.path.join(proj_dir, inc)]
for d in b.get('defines', []):
    flags.append('-D' + d)
flags += b.get('cflags', [])
flags += ['-DPINSTANT=1', f'-DPIN_GAME_ID="{proj["manifest"]["id"]}"']
objdir = os.path.join(proj_dir, 'build', 'obj')
hdr = P.newest(P.sdk_headers() + glob.glob(os.path.join(proj_dir, '**', '*.h'), recursive=True) +
               glob.glob(os.path.join(proj_dir, '**', '*.hpp'), recursive=True) + [os.path.join(proj_dir, 'pin.json')])

def one(s):
    rel = P.relp(s, proj_dir).replace(os.sep + os.sep, '').replace(':', '').replace(os.sep, '_').replace('..', 'up')
    o = os.path.join(objdir, rel + '.o')
    try:
        P.compile_one(tc, s, o, flags, hdr, b.get('cxx_std', 'c++17'), std)
        return None
    except Fail as e:
        lines = [l for l in str(e).splitlines() if 'error' in l]
        return (P.relp(s, proj_dir), lines)

with ThreadPoolExecutor(a.j) as ex:
    res = [r for r in ex.map(one, srcs) if r]
for name, lines in res:
    print(f'== {name}')
    for l in lines[:a.errors]:
        print('   ' + l.replace(proj_dir, ''))
print(f'{len(srcs) - len(res)}/{len(srcs)} compiled')
sys.exit(1 if res else 0)
