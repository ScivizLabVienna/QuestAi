"""Build two bare ARMv8-A images and compare against native scalar runs.
Requires clang++, ld.lld, llvm-{nm,objdump,objcopy,readelf}, c++ and
qemu-system-aarch64 in PATH. No cross sysroot or guest OS. From repo root:
python3 bare/verify.py
"""
from pathlib import Path
import subprocess as sp
import re


def run(*args, data=b''):
    return sp.run(args, input=data, stdout=sp.PIPE, check=True, timeout=30).stdout


def prove(ok, what):
    if not ok:
        raise RuntimeError(what)


def build(name):
    out = Path('build/bare')
    out.mkdir(exist_ok=True, parents=True)
    host, elf, img = [out/(name+suffix) for suffix in ('-host', '.elf', '.bin')]
    options = ['-std=c++17', '-O2', '-ffp-contract=off', '-fno-math-errno',
               '-Icore', '-Imodels', '-Itests', '-Wall', '-Wextra', '-Werror',
               '-DMATERIAL='+name, '-DART_MODEL="'+name+'.h"', 'bare/board.cpp']
    run('c++', *options, '-DSKIN_SCALAR', '-o', host)
    run('clang++', '--target=aarch64-none-elf', '-march=armv8-a', '-fuse-ld=lld',
        '-ffreestanding', '-nostdlib', '-fno-exceptions', '-fno-rtti', '-fno-unwind-tables',
        '-fno-stack-protector', '-fno-builtin', '-DVIRTUAL_BOARD', *options,
        'bare/start.S', '-Wl,-T,bare/virt.ld', '-Wl,--build-id=none', '-o', elf)
    run('llvm-objcopy', '-O', 'binary', elf, img)
    prove(not run('llvm-nm', '-u', elf).strip(), 'unresolved symbol')
    hdr=run('llvm-readelf','-hl',elf)
    prove(b'AArch64' in hdr and b'0x40080000' in hdr and b'INTERP' not in hdr and b'DYNAMIC' not in hdr,'ELF')
    dis=run('llvm-objdump','-d',elf)
    prove(all(op in dis for op in (b'smull2',b'sadalp',b'addv')) and b'\tsvc\t' not in dis,'kernel')
    # Input arrives via an emulated UART, not a compiled-in answer. Test a
    # far pad, a real contact, lift, and repeats on each of the ten fingers.
    feed=b'!.'+b''.join(b'!'+bytes([48+i,128,128,210])+b'.'+bytes([48+i,128,128,182])+b'.'+bytes([97+i])+b'.' for i in range(10))+b'q'
    expected=run(host,data=feed)
    actual=run('qemu-system-aarch64','-M','virt','-cpu','cortex-a57','-m','64M',
               '-accel','tcg','-nodefaults','-display','none','-nic','none','-monitor','none',
               '-serial','stdio','-kernel',elf,data=feed)
    prove(actual==expected, 'AArch64 differs from host: '+repr((actual[:230],expected[:230])))
    boot,serial=actual.split(b'READY\n')
    prove(len(boot.splitlines())==12 and serial.endswith(b'END\n'),'boot schedule')
    rows=serial.splitlines()[1:-1]
    prove(len(rows)==30 and all(re.fullmatch(b'[0-9a-f]{8} [0-9a-f]{8}',r) for r in rows),'UART transcript')
    masks=[int(r[9:],16) for r in rows]
    for i in range(10):
        prove(masks[3*i:3*i+3]==[0,1<<i,0], 'serial pad mask')
    print(name,img.stat().st_size,'image bytes / zero imports / 1080 frames / 10 serial contacts / scalar-NEON identical / last boot digest',boot.splitlines()[-1].decode())
    return boot


if __name__=='__main__':
    prove(build('nacre')!=build('ember'),'material substitution had no effect')
