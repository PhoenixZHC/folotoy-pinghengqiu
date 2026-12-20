"""Validate every sprite and alpha plane against an uncompressed content digest."""
from pathlib import Path
import re,struct,hashlib,sys
def decode(path):
    meta=(path/'art.h').read_text()
    data=(path/'art.bin').read_bytes()
    entries=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+),(\d+)\}',meta)]
    offsets={n:int(v) for n,v in re.findall(r'unsigned (\w+)=(\d+);',meta)}
    surfaces=re.search(r'Sprite surface\[\]=\{(.+)\};',meta)[1]
    maps=re.findall(r'\{(\d+),240,269\}',surfaces)
    assert len(maps)==32 and all(int(x)+240*269<=len(data)//2 for x in maps)
    end=offsets.get('tiles_offset',len(data)//2)
    assert len(data)==offsets['art_bytes']==2*end+32*offsets.get('tile_count',0)
    # Sweep all nine finishes and all shrink frames, including near-transparent edge pixels.
    for frame in range(81):
        for pixel in range(576):
            if not (3<=pixel%24<23 and 3<=pixel//24<23):
                pos=2*offsets['marble_offset']+4*(frame*576+pixel)
                assert data[pos+2:pos+4]==bytes(2)
    digest=hashlib.sha256()
    last=0
    for off,w,h in entries:
        ref=off&0x3fffffff
        assert last<=ref<end
        digest.update(data[last*2:ref*2]) # alpha planes between sprite groups
        if off==ref:
            last=ref+w*h
            digest.update(data[ref*2:last*2])
        else:
            assert w%16==0
            last=ref+w*h//16
            for index, in struct.iter_unpack('<H',data[2*ref:2*last]):
                start=offsets.get('bank_start',offsets['tile_count'])
                if off&0x40000000:index+=start
                else:assert index<start
                assert index<offsets['tile_count']
                pos=2*end+index*32
                digest.update(data[pos:pos+32])
        assert last<=end
    # Every overlay is contiguous, points to a known source and clips to its row.
    sizes={off&0x3fffffff:(w,h) for off,w,h in entries}
    patches=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',meta)]
    assert len(patches)==297
    prev=-1
    for (src,start),(_,stop) in zip(patches,patches[1:]+[(0,end)]):
        assert prev<src and last<=start<stop<=end
        prev=src
        w,h=sizes[src]
        patch=data[2*start:2*stop]
        cursor=32+2*h
        for pos in struct.unpack_from('<%dH'%h,patch,32):
            if not pos:continue
            assert pos==cursor
            x,n=patch[pos:pos+2]
            assert n>0 and x+n<=w
            cursor+=2+(n+1)//2
        assert cursor+(cursor%2)==len(patch)
    digest.update(data[last*2:end*2])
    return digest.hexdigest(),len(entries)
if __name__=='__main__':
    digest,count=decode(Path('firmware/main/orbit'))
    if len(sys.argv)>1:
        assert (digest,count)==decode(Path(sys.argv[1]))
    assert digest==Path('tests/artwork.sha256').read_text().strip()
    print('PASS',count,'opaque sprites and all interleaved alpha planes. Decoded SHA256',digest)
