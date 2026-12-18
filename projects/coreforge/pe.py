"""Fixed-base PE32+ for the freestanding console target when MinGW is absent."""
import struct, subprocess, sys
from pathlib import Path
p=Path(sys.argv[1])
base=0x400000
apis=['GetStdHandle','ReadFile','WriteFile','ExitProcess']
asm=''.join(f'.globl {name}\n{name}: jmp *iat+{i*8}(%rip)\n' for i,name in enumerate(apis))
(p/'import.s').write_text(asm+'.section .note.GNU-stack,"",@progbits\n')
(p/'map.ld').write_text("""SECTIONS {
 . = 0x401000;
 .text : { *(.text*) *(.rodata*) }
 . = 0x411000;
 .data : { *(.data*) }
 .bss (NOLOAD) : { *(.bss*) *(COMMON) }
 iat = 0x461040;
 /DISCARD/ : { *(.comment*) *(.note*) }
}""")
def run(*cmd):
    return subprocess.check_output(cmd,cwd=p)
run('as','import.s','-o','import.o')
run('ld','-T','map.ld','-o','app','main.o','import.o')
entry=next(int(l.split()[0],16) for l in run('nm','app').decode().splitlines() if l.endswith(' T start'))-base
run('objcopy','-O','binary','-j','.text','app','code')
code=(p/'code').read_bytes()
assert len(code)<65536
assert not any(' .data ' in line and 'PROGBITS' in line for line in run('readelf','-SW','app').decode().splitlines())
def pack(fmt,*args):return struct.pack('<'+fmt,*args)
imports=bytearray(512)
imports[:20]=pack('5I',0x61080,0,0,0x610c0,0x61040)
imports[192:205]=b'KERNEL32.dll\0'
for i,name in enumerate(apis):
    j=224+32*i
    imports[j+2:j+2+len(name)]=name.encode()
    for off in [64,128]:imports[off+8*i:off+8*i+8]=pack('Q',0x61000+j)
header=b'MZ'+bytes(58)+pack('I',64)+b'PE\0\0'+pack('HHIIIHH',0x8664,3,0,0,0,240,0x23)
code=code.ljust((len(code)+511)&~511,b'\0')
header+=pack('HBBIIIIIQII',0x20b,1,0,len(code),512,0x50000,entry,4096,base,4096,512)
header+=pack('6HIIIIHH',6,0,0,0,6,0,0,0x62000,512,0,3,0x8100)
header+=pack('4QII',0x100000,4096,0x100000,4096,0,16)
dirs=[(0,0)]*16
dirs[1]=(0x61000,40)
dirs[12]=(0x61040,40)
header+=b''.join(pack('II',*d) for d in dirs)
for name,size,addr,raw,off,flags in [(b'.text',len(code),4096,len(code),512,0x60000020),(b'.bss',0x50000,0x11000,0,0,0xc0000080),(b'.idata',512,0x61000,512,len(code)+512,0xc0000040)]:
    header+=pack('8sIIIIIIHHI',name,size,addr,raw,off,0,0,0,0,flags)
assert len(header)<=512
Path('CoreForge.exe').write_bytes(header.ljust(512,b'\0')+code+imports)
