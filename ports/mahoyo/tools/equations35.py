"""Sample the original Equations.dll scalar easing functions in an isolated x86 VM.
No plugin entry point, import or game code is executed.
"""
from pathlib import Path
import struct,re,functools
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_INTR
from unicorn.x86_const import UC_X86_REG_ESP,UC_X86_REG_EBP
class Equations:
 def __init__(self,path):
  self.vm=Uc(UC_ARCH_X86,UC_MODE_32);b=Path(path).read_bytes();pe=struct.unpack_from('<I',b,60)[0];n=struct.unpack_from('<H',b,pe+6)[0];optsize=struct.unpack_from('<H',b,pe+20)[0];opt=pe+24;self.base=struct.unpack_from('<I',b,opt+28)[0];sz=struct.unpack_from('<I',b,opt+56)[0]
  self.vm.mem_map(self.base,(sz+4095)&~4095);self.vm.mem_write(self.base,b[:1024])
  for i in range(n):
   at=opt+optsize+40*i;vsize,va,rs,rp=struct.unpack_from('<4I',b,at+8)
   if rs:self.vm.mem_write(self.base+va,b[rp:rp+rs])
  self.wrapper=0x20000000;self.stack=0x21000000;self.out=0x22000000
  for a in [self.wrapper,self.stack,self.out]:self.vm.mem_map(a,0x10000)
  self.vm.hook_add(UC_HOOK_INTR,lambda uc,num,data:uc.emu_stop())
  dis=(Path(path).parent/'Equations-disassembly.txt').read_text();st=dis.index('10001280:');ed=dis.index('100013c3:');txt=dis[st:ed]
  self.table={int(off or '0',16)//4:int(addr,16) for off,addr in re.findall(r'mov\s+DWORD PTR \[eax(?:\+0x([0-9a-f]+))?\],0x([0-9a-f]+)',txt)}
 @functools.lru_cache(maxsize=30000)
 def calc(self,index,t):
  t=max(0.,min(1.,float(t)));addr=self.table[int(index)]
  # fninit; call scalar(t,b,c,d); fstp qword [out]; int 3
  code=b'\xdb\xe3\xe8'+struct.pack('<i',addr-(self.wrapper+7))+b'\xdd\x1d'+struct.pack('<I',self.out)+b'\xcc'
  self.vm.mem_write(self.wrapper,code);self.vm.ctl_remove_cache(self.wrapper,self.wrapper+64);sp=self.stack+0x8000;self.vm.mem_write(sp,struct.pack('<4d',t,0.,1.,1.));self.vm.reg_write(UC_X86_REG_ESP,sp);self.vm.reg_write(UC_X86_REG_EBP,sp+0x1000)
  self.vm.emu_start(self.wrapper,self.wrapper+len(code),count=100000)
  return struct.unpack('<d',self.vm.mem_read(self.out,8))[0]
if __name__=='__main__':
 e=Equations(Path(__file__).resolve().parent.parent/'mahoyo-review/Equations.dll')
 for n in [0,1,2,3,6,10,32,36]:print(n,[round(e.calc(n,t),8) for t in [0,.25,.5,.75,1]])
