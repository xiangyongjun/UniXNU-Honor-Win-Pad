from unicorn import Uc,UC_ARCH_ARM64,UC_MODE_ARM
from unicorn.arm64_const import UC_ARM64_REG_PC
from pathlib import Path
import os
rev = os.environ.get('HES_REV', '88')
assert rev in ('88', '89', '90', '91', '92', '93', '94', '95', '96', '97', '98', '99', '100', '101', '102', '103', '104', '107','108','110','111','112','113','114','115','116','117','118','119','120','121','122','124','125','126','127','128','129','130','131','132','133','134','135','136','137','138','139','141','142','143','144','145','146','147','148','149','150','151','152','153','154','155','156','157','159','164','165','166','167','168','169','170','171','172','173','174','175','176','177','178','179','180','181','182','183','184','185','186','187','188','189','190','191','192','193','194','195','196','197','198','199','200','201','202','203','204','205','206','207','208','209','210','211','212','213','214','215','216','217','218','219','220','221','222','223','224','225','226','227','228','229','230','231','232','233','234','235','236','237','238','239','240','241','242','243')
image=Path(f'private/hes-d{rev}/hes-w00-d{rev}-debug-v4.img').read_bytes()[4096:]
for base in [0xc7800000,0x82800000,0xaa000000]:
 u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
 for addr,size in [(0xaa000000,0x4000000)] + ([(base,len(image))] if base!=0xaa000000 else []):
  u.mem_map(addr,size)
 u.mem_map(0xfc800000,0x100000)
 u.mem_write(base,image)
 fd=0xaa100000
 if base==0xaa000000:
  u.emu_start(base,fd,count=13)
  pc=u.reg_read(UC_ARM64_REG_PC)
  assert bytes(u.mem_read(pc,4)) in [bytes.fromhex('5f2003d5'),bytes.fromhex('ffffff17')],hex(pc)
  assert u.mem_read(fd,4096)==image[0x100000:0x101000]
  print('overlap guard OK')
 else:
  u.emu_start(base,fd,timeout=5000000)
  assert u.reg_read(UC_ARM64_REG_PC)==fd
  assert u.mem_read(fd,0x300000)==image[4096:0x101000]+bytes([255])*0x200000
  assert u.mem_read(0xab000000,0x2600000)==image[0x101000:]
  assert u.mem_read(0xfc8b4000,0x24000)==b'\x00\xff\0\0'*18432+b'\xff\xff\0\0'*18432
  print(hex(base),'FD, FAT, entry OK')
