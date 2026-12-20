"""Execute linked firmware code with libgcc and libc standing in for chip ROM."""
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_RISCV, UC_MODE_RISCV32, UcError
from unicorn.riscv_const import UC_RISCV_REG_A0 as A0,UC_RISCV_REG_PC as PC,UC_RISCV_REG_SP as SP,UC_RISCV_REG_GP as GP,UC_RISCV_REG_RA as RA
import sys,math,json,struct,hashlib,pathlib
u=Uc(UC_ARCH_RISCV,UC_MODE_RISCV32)
def load(p):
    with open(p,'rb') as f:
        elf=ELFFile(f)
        for seg in elf.iter_segments():
            if seg['p_type']!='PT_LOAD' or not seg['p_filesz']:continue
            v=seg['p_vaddr']
            u.mem_map(v&~4095,((v&4095)+seg['p_memsz']+4095)&~4095)
            u.mem_write(v,seg.data())
        return {s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols() if s.name}
print('ELF SHA256',hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())
sy=load(sys.argv[1]);rom=load('simulator/build/rom.elf')
u.mem_map(0x40000000,0x4000)
for name,dst in rom.items():
    addr=sy.get(name,0)
    if not 0x40000000<=addr<0x40004000:continue
    rel=dst-addr
    assert 0<rel<0x100000
    # jal x0,rel at the ROM entry, preserving link register.
    ins=0x6f | (rel&0x7fe)<<20 | (rel&0x800)<<9 | (rel&0xff000)
    u.mem_write(addr,struct.pack('<I',ins))
G=0x60000000; END=G+0xff000
u.mem_map(G,0x100000)
u.reg_write(GP,sy['__global_pointer$'])
def call(name,*args):
    for i,v in enumerate(args):u.reg_write(A0+i,int(v)&0xffffffff)
    u.reg_write(SP,END-0x100);u.reg_write(RA,END)
    try:u.emu_start(sy[name],END,count=2000000)
    except UcError:
        print(name,'pc',hex(u.reg_read(PC)),'ra',hex(u.reg_read(RA)));raise
    assert u.reg_read(PC)==END,(name,hex(u.reg_read(PC)))
    return u.reg_read(A0)
def state():
    # Save 760, then page, 11 integers, and x/y/vx/vy. Enforced by the host layout test.
    return struct.unpack('<12i4f',u.mem_read(G+760,64))
def screen(name):
    raw=bytearray()
    for y in range(0,320,20):
        u.mem_write(G+1536,struct.pack('<4i',0,y,240,20))
        call('paint_window',G,G+1536,G+4096)
        raw.extend(u.mem_read(G+4096,9600))
    expected=pathlib.Path('reports','frames',name+'.rgb565')
    assert raw==expected.read_bytes(),name
    print(name,'rendered',len(raw),'bytes',hashlib.sha256(raw).hexdigest()[:14])
def step(x=0,y=0):
    call('tick',G,1,int(y),-int(x),-int(math.sqrt(8192**2-int(x)**2-int(y)**2)))
call('init_game',G,0)
start=sy['_binary_art_bin_start']
assert call('mount_art',start,sy['_binary_art_bin_end']-start)
call('begin_motion_check',G)
screen('checking')
for _ in range(32): call('tick',G,0,0,0,0)
call('update_motion_check',G,1)
for k in [0,1,2,0,1,2]:call('key',G,k)
call('update_motion_check',G,0)
assert state()[0]==17 and call('sound_mix',G)==0
screen('standard')
call('init_game',G,0)
call('begin_motion_check',G)
for _ in range(32): call('tick',G,0,0,0,0)
call('update_motion_check',G,2);screen('sensor_bus')
call('key',G,2)
for _ in range(32): call('tick',G,0,0,0,0)
call('update_motion_check',G,3);screen('sensor_stale')
call('update_motion_check',G,0)
assert state()[0]==0 and call('sound_mix',G)==0x68
print('PASS RV32 Motion-only startup, no retry on Standard, separate fault recovery')
screen('home')
# Four simultaneous effects over Clockworks, in the exact 15 ms device blocks.
synth=G+0x10000
pcm=G+0x18000
offset=int(pathlib.Path('simulator/build/speed.offset').read_text())
u.mem_write(synth+offset,struct.pack('<i',190))
for effect,force in [(4,0),(6,3),(11,0),(2,230)]:
    call('play_fx',synth,effect,force)
samples=bytearray()
for _ in range(40):
    call('mix_audio',synth,0x3aa,pcm,240)
    samples.extend(u.mem_read(pcm,480))
assert samples==pathlib.Path('simulator/build/overlap.pcm').read_bytes()
print('PASS RV32 audio matches 9600 host samples, four simultaneous effects and rolling')
for n,b in enumerate(json.load(open('tests/boards.json'))):
    call('key',G,2);assert state()[0]==4
    if not n:screen('calibrate')
    for j in range(36):step()
    assert state()[0]==5 and state()[2]==n,state()
    screen('level%02d'%(n+1))
    route=b['route'];i=1
    for j in range(5000):
        info=state()
        if info[0]!=5:break
        x,y,vx,vy=info[-4:]
        dx,dy=route[i][0]-x,route[i][1]-y
        if i+1<len(route) and math.hypot(dx,dy)<4.8:i+=1;continue
        ax,ay=dx*9-vx,dy*9-vy
        k=min(1,85/max(math.hypot(ax,ay),1))
        step(ax*k*23,ay*k*23)
    assert state()[0]==6 and state()[4]==0,state()
    for j in range(24):step()
    assert state()[0]==8 and state()[2]==n,state()
    if not n:
        screen('clear')
        for j in range(150):step()
        screen('flawless')
    if n==7:screen('chapter')
    print('%02d clear in %.2fs'%(n+1,state()[3]*.01))
call('key',G,2);assert state()[0]==9
screen('finale')
def keys(*seq):
    for k in seq:call('key',G,k)
keys(2)
# Simulate reboot with just the 760-byte record returned by the game.
u.mem_write(G+2048,bytes(u.mem_read(G,760)));call('init_game',G,G+2048)
call('init_game',G,0)
keys(0,2)
assert u.mem_read(G+471,1)[0] == 1
u.mem_write(G+3072,bytes(u.mem_read(G,760)));call('init_game',G,G+3072)
screen('home_en')
keys(0,0,2);screen('more_en')
keys(0,0,2);screen('guide_en')
keys(2,1,1,2);screen('options_en')
keys(0,2,2);screen('zero_en')
for j in range(36):step()
screen('play_en')
keys(2);screen('pause_en')
keys(0,2,0,2)
assert u.mem_read(G+471,1)[0] == 0
print('PASS RV32 bilingual home and language reload')
call('init_game',G,G+2048)
keys(1,2);screen('choose')
keys(1,2,0,0,2);screen('more');keys(0,0,2);screen('guide')
keys(2,1,1,2);screen('options')
keys(2);screen('muted')
keys(1,2,0);screen('music')
keys(2,1,2,*([1]*8));screen('effects')
keys(2,1,2,1,2,2)
for j in range(36):step()
keys(2);screen('pause')
assert call('sound_mix',G)==0x470
keys(0,0,2,1,1,2,0)
assert state()[0]==3 and call('sound_mix',G)==0x471
keys(2,1,1,2)
assert state()[0]==7 and call('sound_mix',G)==0x471
keys(2)
for j in range(150):call('tick',G,0,0,0,0)
screen('fault')
for j in range(50):step()
assert state()[0]==5
# Replay the exact accelerometer samples from the host collection run.
assert 'hints' not in sy and 'trail' not in sy
call('init_game',G,0)
for line in pathlib.Path('simulator/build/collect.txt').read_text().splitlines():
    fields=line.split()
    if fields[0]=='start':
        keys(2)
    elif fields[0]=='bank':
        n=int(fields[1])
        assert state()[0]==8 and state()[2]==n and state()[4]==0
        assert u.mem_read(G+136+n,1)[0]==7
        assert u.mem_read(G+168+n,1)[0]==7
        screen('bank%02d'%(n+1))
    else:
        call('tick',G,1,*map(int,fields))
keys(2)
screen('master')
u.mem_write(G+2048,bytes(u.mem_read(G,760)));call('init_game',G,G+2048)
screen('fullhouse')
keys(1,2);screen('album')
keys(2)
for j in range(55):step()
screen('silver')
# Enter board 9 with a regular completed eight-board save and roll into the vortex.
save=struct.pack('<33I4B32B',0x53540104,*([1111]*8+[0]*24),8,8,2,1,*([0]*32))
u.mem_write(G+2048,save);assert call('load_record',G+2048,168);call('init_game',G,G+2048)
keys(2)
for j in range(55):step()
for line in pathlib.Path('simulator/build/warp.txt').read_text().splitlines():
    call('tick',G,1,*map(int,line.split()))
screen('vortex')
keys(2)
for j in range(100):step()
keys(2)
for j in range(145):call('tick',G,0,0,0,0)
assert state()[0]==10
for j in range(54):step()
screen('landed')
# Actual target menu navigation and per-mode tilt replay. Only the saved
# progress is supplied: every live level starts via key + sensor inputs.
def completed(date=0,current=31):
    save=struct.pack('<33I4B32B32B2BH2I',0x53540105,*([9999]*32),31,current,2,1,*([7]*64),0,0,0,date,0)
    assert len(save)==212
    u.mem_write(G+2048,save)
    assert call('load_record',G+2048,len(save))
    call('init_game',G,G+2048)
def choose(n):
    keys(*([1]*n+[2]))
def launch(mode):
    completed(20240229)
    choose(3);choose(0)
    choose(mode-1)
def wait(n):
    for _ in range(n):step()
def clear_trial(mirror=False):
    route=json.load(open('tests/boards.json'))[state()[2]]['route']
    i=1
    for _ in range(5000):
        info=state()
        if info[0]!=5:break
        x,y,vx,vy=info[-4:]
        dx,dy=route[i][0]-x,route[i][1]-y
        if i+1<len(route) and math.hypot(dx,dy)<4.8:i+=1;continue
        ax,ay=dx*9-vx,dy*9-vy
        k=min(1,85/max(math.hypot(ax,ay),1))
        step(ax*k*23*(-1 if mirror else 1),ay*k*23)
    assert state()[0]==6 and state()[4]==0,state()
    wait(24)
    assert state()[0]==8 and struct.unpack('<I',u.mem_read(G+4+4*state()[2],4))[0]==9999
call('init_game',G,0);choose(3);choose(0);screen('locked')
completed();choose(3);choose(0);screen('trials')
completed();choose(3);choose(2);wait(56);screen('steel')
completed();choose(3);choose(2);keys(*([1]*8));screen('skin8')
keys(2);assert u.mem_read(G+200,1)[0]==8
completed();keys(0,0,2,0,0,2,1);screen('guide2');keys(1);screen('guide3')
completed();choose(3);choose(1);screen('logbook');keys(1);screen('grades');keys(1);screen('badges');keys(1);screen('empty_days')
completed();keys(0,0,2,0,0,2,1,1,1);screen('guide4');keys(1);screen('guide5');keys(1);screen('guide6')
completed();choose(3);choose(0);choose(4);keys(2,1,2,2,1,2,2,1);screen('lab');keys(2);choose(4);wait(55);screen('custom');clear_trial()
completed();choose(3);choose(0);choose(4);choose(4);wait(55);screen('rush');clear_trial()
print('PASS RV32 logbook, guides, custom and expedition')
completed(current=4);keys(2);wait(201);screen('bridge')
for n in (5,7,9):
    completed(current=n);keys(2);wait(55)
    if n==9:screen('blue')
    if n==7:screen('relic')
    for line in pathlib.Path(f'simulator/build/side{n}.txt').read_text().splitlines():
        op,*args=line.split()
        if op=='screen':screen(args[0])
        elif op=='wait':wait(int(args[0]))
        elif op=='land':assert state()[-4:-2]==tuple(map(int,args))
        elif op=='clear':
            elapsed,seals,score,distance=map(int,args)
            assert state()[0]==8 and state()[3:5]==(elapsed,0)
            assert u.mem_read(G+468,1)[0]==seals and u.mem_read(G+472+n,1)[0]==score
            assert struct.unpack('<I',u.mem_read(G+752,4))[0]==distance
        else:step(int(op),int(args[0]))
    assert state()[0]==8
    if n==7:screen('relic_win')
print('PASS RV32 switch bonus, seal and paired portal with return to goal')
for mode,label in [(1,'timed'),(3,'mirror')]:
    launch(mode);choose(21);wait(55);screen(label);clear_trial(mode==3)
    assert struct.unpack('<I',u.mem_read(G+212+(128 if mode==3 else 0)+21*4,4))[0]==state()[3]
    if mode==3:
        wait(65);screen('mirror_win')
launch(2);wait(55);clear_trial();assert u.mem_read(G+201,1)[0]==1
launch(1);choose(0);wait(1551);screen("countdown");wait(949);screen('timeout')
launch(4);keys(2,2);screen('date');keys(2,2);wait(55);clear_trial()
completed();keys(1,2,0,0,0,0,0,2);wait(185);screen('sealed');wait(119);screen('warning')
call('init_game',G,0);choose(3);choose(2);keys(1);screen('skin_goal')
completed();keys(1,2,1,1,2)
wait(51);call('tick',G,1,0,0,8192);screen('turnover')
wait(51);keys(2)
for _ in range(15):call('tick',G,0,0,0,0)
wait(50);screen('pause_lost');keys(2);assert state()[0]==4
launch(1);choose(0);wait(2050);assert state()[0]==5
wait(1);assert state()[0]==14
# Replay raw tilt without position fixtures against the linked physics core.
def fresh_start():
    call('init_game',G,0);keys(2);wait(51)
    assert state()[0]==5
fresh_start()
x0=state()[-4]
for _ in range(60):step(300)
assert abs(state()[-4]-x0-4.359)<.01,state()
fresh_start()
for _ in range(12):step(1600)
x0=state()[-4]
for _ in range(8):step(-1600)
assert state()[-2]>0
step(-1600)
assert state()[-2]<=0 and abs(state()[-4]-x0-2.225)<.01,state()
fresh_start()
x0,y0=state()[-4:-2]
for _ in range(1200):step(52,36)
assert state()[-4:-2]==(x0,y0)
fresh_start()
j=0
for _ in range(2000):
    if state()[0]!=5:break
    x,y,vx,vy=state()[-4:]
    px,py=[(39,218),(141,218),(141,168)][j]
    if j<2 and math.hypot(px-x,py-y)<3:
        j+=1
        continue
    ax,ay=8*(px-x)-vx,8*(py-y)-vy
    k=min(1,70/max(1,math.hypot(ax,ay)))
    step(ax*k*24,ay*k*24)
assert state()[0]==6 and state()[4]==1
wait(24)
assert state()[0]==5 and state()[-4:]==(x0,y0,0.,0.)
for name, x, y in [('east',2000,0),('west',-2000,0),('north',0,-2000),('south',0,2000),('banked',1650,-1650)]:
    fresh_start()
    for _ in range(27):
        step(x,y)
    screen(name)
print('PASS RV32 tray projection in four directions and diagonal')
print('PASS RV32 fine tilt, 90ms braking, neutral stability and pit reset')
print('PASS RV32 face down, paused dropout, skin goal and exact deadline')
print('PASS RV32 trial clears in four modes, timer, skin, date, guides and closed pit')
print('PASS RV32 firmware game code 32/32, 96/96 crystals, portal recovery, reboot, navigation, RGB565 match')
