"""Bounded matrix experiment on a local Omni projector. No model download."""
from pathlib import Path
import struct
import sys
import math
import tempfile
from verify import run, prove


def index(path):
    with path.open('rb') as f:
        def read(fmt):
            size=struct.calcsize('<'+fmt)
            if f.tell()+size>8*1024*1024:
                raise ValueError('oversize projector header')
            return struct.unpack('<'+fmt, f.read(size))[0]

        def string():
            length=read('Q')
            if length>65536:
                raise ValueError('oversize field')
            return f.read(length).decode()

        def value(t):
            if t==8:
                return string()
            if t==9:
                child,count=read('I'),read('Q')
                if count>8192 or child==9:
                    raise ValueError('oversize or nested array')
                return [value(child) for _ in range(count)]
            return read('BbHhIif?xxQqd'[t])

        if f.read(4)!=b'GGUF' or read('I')!=3:
            raise ValueError('expected GGUF v3')
        n,k=read('Q'),read('Q')
        if n>4096 or k>512:
            raise ValueError('unexpected header size')
        meta={string():value(read('I')) for _ in range(k)}
        tensors={}
        for _ in range(n):
            name,dims=string(),read('I')
            if dims>4 or name in tensors:
                raise ValueError('bad tensor descriptor')
            tensors[name]=([read('Q') for _ in range(dims)],read('I'),read('Q'))
        align=meta.get('general.alignment',32)
        if align!=32:
            raise ValueError('unexpected alignment')
        return meta,tensors,((f.tell()+31)//32)*32


def read_matrices(path):
    meta,tensors,offset=index(path)
    prove(meta.get('general.name')=='LFM3 Omni 2B' and
          meta.get('clip.audio.projector_type')=='lfm3a' and
          meta.get('clip.vision.projector_type')=='lfm3vl','unexpected Omni projector')
    with path.open('rb') as f:
        def take(name,shape,kind,n):
            dims,t,at=tensors[name]
            prove(dims==shape and t==kind and at%32==0 and at+n<=path.stat().st_size-offset,name)
            f.seek(offset+at)
            buf=f.read(n)
            prove(len(buf)==n,'truncated '+name)
            return buf
        for name,width in [('mm.2',4096),('mm.a.mlp.3',2048)]:
            weights=take(name+'.weight',[width,2048],8,2048*width//32*34)
            bias=take(name+'.bias',[2048],0,2048*4)
            yield width,weights,bias


def reference(width,weights,bias,test):
    # Python struct decodes the original F16 scales and signed bytes, without
    # using the ARM implementation. Match the explicit per-block F32 rounding.
    def f32(v):
        return struct.unpack('<f',struct.pack('<f',v))[0]
    x=[int(i==33)*64 if not test else (37*i+17*test)%251-125 for i in range(width)]
    blocks=struct.iter_unpack('<e32b',weights)
    out=bytearray()
    for (b,) in struct.iter_unpack('<f',bias):
        total=0.
        for start in range(0,width,32):
            scale,*q=next(blocks)
            s=sum(a*w for a,w in zip(x[start:start+32],q))
            total=f32(total+f32(scale*s/64))
        prove(math.isfinite(total+b),'non-finite reference')
        out.extend(struct.pack('<f',total+b))
    return out


def verify(path):
    mats=list(read_matrices(path))
    out=Path('build/bare');out.mkdir(exist_ok=True,parents=True)
    elf=out/'probe.elf'
    run('clang++','--target=aarch64-none-elf','-march=armv8-a','-fuse-ld=lld',
        '-ffreestanding','-nostdlib','-fno-exceptions','-fno-rtti','-fno-unwind-tables',
        '-fno-stack-protector','-fno-builtin','-ffp-contract=off','-Icore','-O2',
        '-std=c++17','-Wall','-Wextra','-Werror','bare/projection.cpp','bare/start.S',
        '-Wl,-T,bare/virt.ld','-Wl,--build-id=none','-o',elf)
    prove(not run('llvm-nm','-u',elf).strip(),'unresolved symbols')
    dis=run('llvm-objdump','-d',elf)
    prove(all(op in dis for op in (b'smull2',b'sadalp',b'addv')) and b'\tsvc\t' not in dis,'NEON')
    with tempfile.TemporaryDirectory(dir=out) as folder:
        blob=Path(folder)/'probe.bin'
        with blob.open('xb') as f:
            for i in (1,2):
                for mat in mats:
                    f.write(mat[i])
        actual=run('qemu-system-aarch64','-M','virt','-cpu','cortex-a57','-m','64M',
                   '-accel','tcg','-nodefaults','-display','none','-nic','none','-monitor','none',
                   '-serial','stdio','-kernel',elf,'-device',f'loader,file={blob},addr=0x41000000,force-raw=on')
    prove(len(actual)==3*2*2048*4,'wrong UART byte count: '+str(len(actual)))
    prove(len({actual[k:k+8192] for k in range(0,len(actual),8192)})==6,'unchanged outputs')
    pos=0
    for t in range(3):
        for mat in mats:
            expected=reference(*mat,t)
            prove(expected==actual[pos:pos+len(expected)],f'numeric difference at test {t}, width {mat[0]}')
            pos+=len(expected)
    print('PASS: LFM3-Omni Q8_0 mm.2 and mm.a.mlp.3, weights + biases, 3 synthetic input vectors per layer,',pos//4,'bit-exact FP32 results vs Python. No guest OS; no encoder or end-to-end inference.')


if __name__=='__main__':
    if len(sys.argv)!=2:
        sys.exit('Usage: python3 bare/probe_omni.py /path/to/mmproj-LFM3-Omni-2B-Q8_0.gguf')
    verify(Path(sys.argv[1]))
