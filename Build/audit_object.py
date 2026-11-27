"""Audit the shipped ARM relocatable object. Usage: python3 audit_object.py /path/arm-none-eabi-
This inspects metadata/ABI; it does not emulate the firmware loader.
"""
from pathlib import Path
import struct,hashlib,subprocess,sys,re
root=Path(__file__).resolve().parent.parent
obj=root/'Plugin/NT_Dub_Machine.o'; blob=obj.read_bytes()
header=root/'Vendor/distingnt/api.h'
assert hashlib.sha256(header.read_bytes()).hexdigest()=='ec609acff01f5b4f2afcc09ee4af1ee45807f19324c98e503f31b51c2d7da411','Vendor api.h is not the audited v1.19.0 header'
assert blob[:7]==b'\x7fELF\x01\x01\x01','Expected ELF32 little endian'
h=struct.unpack_from('<HHIIIIIHHHHHH',blob,16)
assert h[0]==1 and h[1]==40,'Expected ARM relocatable object'
assert h[6]>>24==5,'Expected ARM EABI5'
shoff,shentsize,shnum,shstrndx=h[5],h[10],h[11],h[12]
sections=[struct.unpack_from('<IIIIIIIIII',blob,shoff+i*shentsize) for i in range(shnum)]
def data(s):return blob[s[4]:s[4]+s[5]]
def string(b,offset):return b[offset:b.index(b'\0',offset)].decode()
names=data(sections[shstrndx]); secnames=[string(names,s[0]) for s in sections]
symbols={}
for sec in sections:
 if sec[1]!=2:continue
 strings=data(sections[sec[6]])
 for off in range(sec[4],sec[4]+sec[5],sec[9]):
  n,v,z,info,other,idx=struct.unpack_from('<IIIBBH',blob,off)
  if n:symbols[string(strings,n)]=(v,z,info,idx)
v,z,info,idx=symbols['pluginEntry']
assert info==0x12 and v&1 and secnames[idx]=='.text','Expected global Thumb function in normal .text'
fv,fsize,_,fidx=symbols['_ZL7factory']
assert fsize==96,'Expected complete API14 factory layout (96 bytes on ARM)'
assert struct.unpack_from('<I',data(sections[fidx]),fv)[0]==0x3162444e,'Algorithm GUID changed'
assert '.text.nt_dram' not in secnames,'Unexpected _NT_DRAM_SECTION use'
prefix=sys.argv[1] if len(sys.argv)>1 else 'arm-none-eabi-'
attrs=subprocess.check_output([prefix+'readelf','-A',str(obj)],text=True)
for expected in ['v7E-M','Thumb-2','FPv5','VFP registers']:assert expected in attrs
asm=subprocess.check_output([prefix+'objdump','-dr',str(obj)],text=True)
entry=asm.split('<pluginEntry>:',1)[1].split('\n\n',1)[0]
assert re.search(r'moveq\s+r0, #14\b',entry),'Inspect generated version-selector code'
undefined=subprocess.check_output([prefix+'nm','-u',str(obj)],text=True)
actual={line.split()[-1] for line in undefined.splitlines() if line.strip()}
# Since b14 (built-in sounds): the parameter setter and its two index helpers, all in API 14
# and proven on firmware 1.19.0 with b9.
# b16 (step 7, own controls): NT_setParameterFromUi, NT_requestSetupUi, NT_drawShapeI.
allowed={'NT_drawText','NT_setParameterFromUi','NT_requestSetupUi','NT_drawShapeI','NT_globals','NT_intToString','_GLOBAL_OFFSET_TABLE_','expf','memset',
 'NT_setParameterFromAudio','NT_algorithmIndex','NT_parameterOffset'}
assert actual==allowed,actual^allowed
print('PASS vendored api.h is the official v1.19.0 header (API14)')
print('PASS ELF32 ARM EABI / Cortex-M7 Thumb-2 / FPv5 hard-float')
print('PASS pluginEntry global Thumb function in .text; version branch returns 14')
print('PASS factory size 96 bytes; GUID NDb1 (0x3162444e)')
print('PASS expected API14/runtime imports only')
print('SHA256',hashlib.sha256(blob).hexdigest())
print('Size',len(blob),'bytes')
print('\nGenerated pluginEntry:'+entry)
print('\n'+undefined)
