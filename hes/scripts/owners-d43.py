import struct,pathlib
import sys,os
p=pathlib.Path(sys.argv[1])
b=bytearray(p.read_bytes())
def u(i):return struct.unpack_from('>I',b,i)[0]
def h(i):return struct.unpack_from('>H',b,i)[0]
block=u(1064)
cat=1024+272
start=u(cat+16)*block
size=h(start+32)
node=u(start+24)
print(block,start,size,node)
seen=set()
while node:
 assert node not in seen
 seen.add(node)
 a=start+node*size
 assert b[a+8]==255 and (node+1)*size<=u(cat+20)*block
 for i in range(h(a+10)):
  k=a+h(a+size-2*i-2)
  v=k+2+h(k)
  if h(v) in (1,2) and u(v+32)==os.getuid():
   struct.pack_into('>II',b,v+32,0,0)
 node=u(a)
p.write_bytes(b)
