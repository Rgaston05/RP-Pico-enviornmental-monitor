import struct, sys
from pathlib import Path
raw = Path(sys.argv[1]).read_bytes()
assert 256 < len(raw) <= 2*1024*1024
n = (len(raw)+255)//256
with open(sys.argv[2], 'wb') as out:
    for i in range(n):
        data = raw[256*i:256*(i+1)].ljust(256,b'\0')
        out.write(struct.pack('<8I',0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,n,0xe48bff56)+data+bytes(220)+struct.pack('<I',0x0ab16f30))
