# Drawn twice by art.py with shared fonts, layout and sprite ordering.
def home():
    im=sky();orb(im,120,56,19);txt(im,120,97,'星 轨',22,ivory,'serif')
    footer(im,'上 / 下  选择      确定  进入');return im
def option(word,active,width=176):
    im=canvas(width,26,dark)
    rect(im,(0,0,width-1,25),'#984619' if active else '#030e18',6)
    rect(im,(0,0,width-1,22.6),'#eda143' if active else '#14354b',5.5)
    rect(im,(1,.3,width-2,20.8),gold if active else '#17405a',5)
    rect(im,(1,.3,width-2,21.8),None,5,'#fff0c4' if active else '#346380',.7)
    stroke(im,(7,.65,width-8,.65),'#ffffed' if active else '#467593',.7)
    txt(im,width/2,11.2,word,13,dark if active else ivory)
    if active:star(im,15,12.5,4,'#825025');star(im,width-16,12.5,4,'#825025')
    return im
add('title_bg',home())
im=sky()
for x in [65,175]:
    star(im,x,75,5,gold)
    stroke(im,(x-24 if x<120 else x+24,75,x-10 if x<120 else x+10,75),line)
txt(im,120,75,'更多',22,ivory,'serif')
footer(im,'上 / 下  选择      确定  进入')
add('more_bg',im)
def motion_status(title,detail,action,icon,retry=False):
    im=sky()
    badge(im,120,31,'A I   P A S S P O R T    /    M O T I O N')
    for x in (25,215):star(im,x,31,4,gold)
    # Handheld tilted to the right with a small ball resting on the lower rail.
    card=Image.new('RGBA',scale((80,96)))
    rect(card,(11,6,68,89),'#061623',10,gold,1.5)
    rect(card,(15,10,64,75),'#12394a',7,line,1)
    stroke(card,(23,61,56,61),gold,2)
    stroke(card,(23,62,56,62),'#9c633d',2)
    dot(card,47,51,9,mint)
    dot(card,44,48,3,ivory)
    for x in (28,40,52):dot(card,x,82,2,gold)
    card=card.rotate(-18,Image.Resampling.BICUBIC,expand=True)
    im.paste(card,((im.width-card.width)//2,96*S-card.height//2),card)
    for x,y in ((70,72),(171,108)):
        stroke(im,(x-8,y,x+8,y),mint,1.4)
        stroke(im,(x-4,y-5,x+4,y-5),mint,1.1)
    if icon:
        dot(im,150,119,12,gold,dark,2)
        txt(im,150,119,'!',16,dark,'Black')
    txt(im,120,161,title,20,ivory,'serif')
    txt(im,120,192,detail,14,gold if icon else mint)
    txt(im,120,218,action,12,pale)
    if retry:
        rect(im,(51,249,189,279),gold,7,ivory,1)
        txt(im,120,264,'确定  重新检测',14,dark)
        footer(im,'也会自动重试')
    return im
many('motion_screens',[
    motion_status('正在检测体感','请稍候','',False),
    motion_status('未检测到体感芯片','本固件仅能在体感版上运行','普通版请刷入对应机型的固件',True),
    motion_status('体感通信异常','暂时无法读取体感芯片','请重试，或关机后重新开机',True,retry=True),
    motion_status('体感未就绪','未收到连续的体感数据','请稍候，或按确定重新检测',True,retry=True)
])
words=['继续挑战','选择关卡','游戏设置','玩法说明','继续游戏','重新校准','重玩本关','返回首页','下一关','完成旅程','声音    关闭','声音    仅音效','声音    音乐与音效','灵敏度    柔和','灵敏度    标准','灵敏度    灵敏','开始挑战','挑战模式','球体工坊','限时竞速','一命到底','镜像世界','每日挑战','重新出发','确认出发','修改日期','航行档案','自定义与远征','开始自定义','极限远征','返回挑战','返回自定义','重启远征','声音设置','更多','English']
many('choices',(option(s,k) for s in words for k in [0,1]))
im=sky();header(im,'选择关卡','S T A R   A T L A S');footer(im,'上 / 下  切换      确定  进入')
add('select_bg',im)
def cell(i,k):
    im=canvas(39,31,dark);rect(im,(0,0,38,30),[bg,'#14544e',gold,'#163747'][k],5,[line,mint,ivory,dim][k],.8)
    txt(im,19,11,str(i+1).zfill(2),14,[dim,mint,dark,ivory][k],'Black')
    return im
many('cells',(cell(i,k) for i in range(32) for k in range(4)))
im=sky();header(im,'游戏设置','S O U N D    /    T I L T')
# Brass level meter in the header
for i,height in enumerate((4,10,18,12,24,15,7)):
    x=158+i*6
    rect(im,(x,49-height/2,x+3,49+height/2),gold if i==4 else mint,1)
add('settings_bg',im)
def mixrow(label,value,state):
    im=canvas(208,33,dark)
    active=state==1
    ink=dark if active else ivory
    rect(im,(0,1,199,31),gold if active else '#11354a' if not state else '#0d4548',6,
         '#ffeabb' if active else line if not state else mint,.85)
    txt(im,15,16,label,13,ink,'cn','l')
    if value:txt(im,183,16,value,13,ink if active else mint,'cn','r')
    return im
many('audio_rows',(mixrow(a,b,k) for a,b in [('全部声音','关闭'),('全部声音','开启'),('背景音乐',''),('游戏音效',''),('灵敏度','柔和'),('灵敏度','标准'),('灵敏度','灵敏'),('返回首页',''),('返回暂停','')] for k in range(3)))
def volume_mark(v,state):
    im=mixrow('','',state)
    ink=dark if state==1 else mint if v else '#ffa977'
    for k in range(10):
        x=80+8*k
        rect(im,(x,10,x+5,22),ink if k<v else '#bd883f' if state==1 else '#335768',1)
    txt(im,177,16,str(v) if v else '关',14,ink,'Black' if v else 'cn')
    return im.crop(scale((77,4,189,29)))
many('volume_marks',(volume_mark(i,k) for i in range(11) for k in range(3)))
def mixhint(s):
    im=canvas(224,20,dark);txt(im,112,10,s,11,pale);return im
many('mix_hints',(mixhint(s) for s in ['上 / 下  选择     确定  更改','上加  下减     确定  保存','全部声音已关闭','调节音量将开启声音','上下调节，零档关闭']))
im=sky();header(im,'玩法说明','F I E L D   G U I D E')
for i,(a,b,icon) in enumerate([('屏幕朝上，拿稳定零','反倾刹车，上键校准，确定暂停',None),('进入绿星过关','掉洞回起点，计时不中断',None),('金晶可选，通关入册','每关三颗，银色表示已收集','gem'),('紫色虫洞随机传送','第九关起，落地后再倾斜','vortex')]):
    y=101+49*i
    if icon:
        decal=token(icon)
        im.paste(decal,scale((21,y-4)),decal)
    else:
        dot(im,33,y+7,11,None,line);txt(im,33,y+7,str(i+1),13,gold,'Black')
    txt(im,54,y,a,14,ivory,'cn','l');txt(im,54,y+20,b,11,pale,'light','l')
footer(im,'1 / 6    上下翻页    确定返回');add('guide_bg',im)
for page,lines in enumerate([
    [('红色弹墙','碰撞后强力反弹'),('冰面与沙地','浅蓝更滑，黄沙减速'),('活动挡板','等待黑黄栏杆收回再过'),('钥匙与锁门','拿到金钥匙才能进入星门')],
    [('磁力黑洞','靠近红圈会被吸引，反倾挣脱'),('呼吸黑洞','蓝盖可过，红色倒数后打开'),('加速带','沿绿色光带流动方向加速'),('三星与皮肤','无失误、集齐金晶各多一星')]]):
    im=sky();header(im,'机关手册','F I E L D   G U I D E')
    for i,(a,b) in enumerate(lines):
        y=103+i*49
        txt(im,22,y,a,14,gold,'cn','l');txt(im,22,y+20,b,12,ivory,'light','l')
    footer(im,f'{page+2} / 6    上下翻页    确定返回')
    add('guide'+str(page),im)
def panel(title,en,h=204):
    im=canvas(200,h,dark);rect(im,(0,0,199,h-1),bg,10,gold,1.4)
    rect(im,(5,5,194,h-6),None,7,line,.65)
    txt(im,100,28,title,21,ivory,'serif');badge(im,100,51,en)
    for x in [23,177]:star(im,x,30,5,gold)
    return im
im=panel('已暂停','',238)
stroke(im,(18,69,182,69),line,.7)
add('pause_box',im)
im=panel('体感未就绪','M O T I O N',148)
txt(im,100,99,'恢复后将自动校准',12,pale)
txt(im,100,124,'确定重试   上 / 下返回',11,gold);add('error_box',im)
im=panel('拿稳设备','C A L I B R A T E',150)
txt(im,100,78,'屏幕朝上，保持静止',14);txt(im,100,126,'上 / 下  返回首页',11,pale)
rect(im,(24,98,175,106),dark,4,line,1);add('zero_box',im)
def label(s,w=90,h=18,size=12,c=gold):
    im=canvas(w,h,dark);txt(im,w/2,h/2-1,s,size,c);return im
add('level_device',label('屏幕朝上，稍微放平',166,22,14,'#ffd48a'))
add('lost_pause',label('继续时将重新校准，请拿稳',188,16,11,'#ffbe7b'))
add('reclaim',label('回到起点',80,16,11,'#ffbf83'))
add('held',label('本局',34,18,12,pale))
add('trial_max',label('最佳',36,18,12,gold))
add('this_time',label('本次通过',64,18,12,pale))
add('missed',label('本局失误',64,18,12,pale))
add('improve',label('还差',38,18,12,pale))
add('note',label('上 / 下  选择       确定  进入',176,16,11,pale))
add('hold',label('确定  重新定零',150,16,11,pale))
add('page1',label('1 / 2',40,17,12,gold))
add('page2',label('2 / 2',40,17,12,gold))
add('home_count',label('/ 32',30,20,12,pale))
add('album_total',label('/96',24,18,11,pale))
add('master',label('金晶收藏大师',160,22,15,gold))
add('skin_award',label('新球解锁',66,22,13,mint))
add('all_modes',label('挑战模式已开放',160,20,13,mint))
add('key_taken',label('星门已开',70,16,11,mint))
add('key_needed',label('需要钥匙',70,16,11,gold))
add('remaining',label('剩余',33,16,11,pale))
add('last_secs',label('剩余',33,16,11,'#ff916b'))
add('score_count',label('通过',34,18,12,pale))
add('missing',label('未检测到体感芯片',168,18,13,ivory))
add('bus_error',label('体感总线通信异常',168,18,13,ivory))
add('lost_data',label('未收到有效体感数据',168,18,13,ivory))
for i in range(2):
    im=panel('星门开启',('N E W   R E C O R D' if i else 'C L E A R'),250)
    txt(im,32,75,'耗时',12,pale,'cn','l');txt(im,32,97,'失误',12,pale,'cn','l')
    txt(im,32,119,'本局',12,pale,'cn','l')
    add('result'+str(i),im)
im=sky();orb(im,120,88,38)
txt(im,120,212,'星途圆满',26,ivory,'serif')
add('all_stars',label('所有星门都已点亮',160,22,13,mint))
many('finished',(label(word,160,20,13,mint) for word in ['限时竞速','一命到底','镜像世界','每日挑战','自定义','极限远征']))
footer(im,'确定  返回首页');add('final_bg',im)
many('names',(label('%02d  %s'%(i+1,k['name']),74,20,13) for i,k in enumerate(L)))
add('unsaved',label('存档不可用',80,16,11,'#ffab72'))
many('honor_names',(label(word,104,18,12,gold) for word in ['初次通关','零失误通关','金晶三连击','四枚纪念章','九款球体','全 96 星','限时全通','镜像全通','一命全通','远征全通']))
add('new_badge',label('成就',40,18,12,mint))
add('chapter_clear',label('完成',40,18,12,mint))
add('low_power',label('电量低',48,16,11,'#ff9970'))
add('nosound',label('静音',36,16,11,'#ffab72'))
add('record',label('最快',30,18,12,pale))
add('back',option('返回首页',True,86))
add('back_dim',option('返回首页',False,86))
def digits(d):
    im=canvas(10,18,dark);txt(im,5,14 if d=='.' else 8.6,d,15,ivory,'Black');return im
many('number',(digits(s) for s in '0123456789:.-/'))
im=canvas(240,320,dark)
txt(im,178,19,'失误',10,pale)
txt(im,150,310,'上  校准      确定  暂停',11,pale)
add('hud_top',im.crop(scale((0,0,240,34))))
add('hud_bottom',im.crop(scale((0,303,240,320))))
many('surface',(table(g,i).crop(scale((0,34,240,303))) for i,g in enumerate(L)))
def decals(name,images,size=24):
    if english:return
    print('static const unsigned '+name+'_offset='+str(fh.tell()//2)+';',file=hdr)
    for im in images:
        im=im.resize((size,size),Image.Resampling.LANCZOS)
        for pixel,(r,g,b,a) in enumerate(im.get_flattened_data() if hasattr(im,'get_flattened_data') else im.getdata()):
            # Reserve a tight moving rectangle around the 16-pixel marble.
            if name=='marble' and ((pixel%24)<3 or (pixel//24)<3 or (pixel%24)>=23 or pixel//24>=23):
                a=0
            pair=struct.pack('>HH',((r&248)<<8)|((g&252)<<3)|(b>>3),round(a*32/255))
            source_digest.update(pair)
            fh.write(pair)
silver=token('gem')
from PIL import ImageOps
owned=ImageOps.colorize(silver.convert('L'),'#251a37','#bdefff')
owned.putalpha(silver.getchannel('A'))
decals('crystal',[token('gem'),owned])
decals('slot',[token('socket'),token('gem')],16)
for name in ('flash','vortex','jump'):
    decals(name,[token(name,i) for i in range(8)])

im=sky();footer(im,'上 / 下  选择      确定  操作');add('hub',im)
many('headings',(label(word,180,34,21,ivory) for word in ['挑战模式','球体工坊','选择挑战日期','时间耗尽','挑战结束']))
many('chapter',(label(word,80,18,12,pale) for word in ['原木工坊','冰封遗迹','机械工厂','星际迷宫']))
many('mode_tag',(label(word,72,18,12,gold) for word in ['经典','限时','一命','镜像','每日','自定义','极限远征']))
many('info',(label(word,198,20,12,pale) for word in ['经典模式全通后开放','连续闯关纪录','收集更多金晶解锁这款球','确定装备并返回','已装备','年  /  月  /  日','上下调整，确定下一项','每日最好','一旦失误，从第一关重来','本关倒计时结束','仅翻转棋盘，向低处滚动','同日棋盘与机关组合固定','最后完成的关卡数','失误即结束，不可续关','各章限时 20 / 25 / 30 / 35 秒','每集齐 12 颗解锁新球','搭配地形或随机连闯 32 关','远征结束，失误即止']))
many('skin_names',(label(word,120,22,15,ivory) for word in ['银色钢球','黄铜','黑曜石','翡翠','黄金','冰晶','熔岩','星空','传奇星核']))
def skin(i,scale):
    im=marble(8-scale*.94,12,6)
    if not i:return im
    vals=[None,('#431901','#da8c43'),('#040611','#353049'),('#00262d','#13ce8e'),('#7e3e03','#ffcd17'),('#074477','#77dcff'),('#390309','#fc4c1c'),('#10092e','#8248e2'),('#572093','#ff9e1f')]
    deep,mid=vals[i]
    tint=ImageOps.colorize(im.convert('L'),deep,'#fffff5',mid=mid,midpoint=166,whitepoint=253)
    tint.putalpha(im.getchannel('A'))
    if scale<6 and i in [6,7,8]:
        d=pen(tint)
        for j in range(18):
            u=math.sin(j*2.4)*math.sqrt(j/18);v=math.cos(j*2.4)*math.sqrt(j/18)
            x,y=72+u*(8-scale*.94)*5,72+v*(8-scale*.94)*5
            if i==6:d.line((x,y,x-u*9,y-4),'#ffbf46',3)
            else:d.ellipse((x-2,y-2,x+2,y+2),'#fff8d2')
        if i==8:star(tint,24,24,9,'#fff39f')
    return tint
decals('marble',[skin(i,n) for i in range(9) for n in range(9)])
decals('preview',[skin(i,0) for i in range(9)],72)
def mark(k):
    im=Image.new('RGBA',(72,72))
    if k<2:
        pts=[]
        for a in range(10):
            z=math.pi*a/5-math.pi/2;r=10.6 if a%2==0 else 5
            pts.append(scale((12+r*math.cos(z),12+r*math.sin(z))))
        pen(im).polygon(pts,'#ffcd51' if k else '#1e4056','#fff5a6' if k else '#6c91a3',width=3)
    if k==2:
        stroke(im,(8,16,18,6,20,8,18,10,16,8),'#743805',5)
        stroke(im,(8,16,18,6,20,8,18,10,16,8),'#fff19c',3)
        dot(im,7,16,5,'#e98419','#61330c');dot(im,7,15.4,4.2,'#79431c','#fff788',2)
    if k==3:
        rect(im,(2,2,22,22),'#542a17',4,'#ffc552',1.4)
        rect(im,(8,5,16,16),None,4,'#fff6be',2);rect(im,(6,10,18,19),'#efac33',2)
        dot(im,12,14,1.6,dark);stroke(im,(12,14,12,17),dark,1.4)
    if k in (4,5):
        rect(im,(0,0,23.7,23.7),'#9be9f9' if k==4 else '#dfa55d',4,'#ecfee8' if k==4 else '#ffe490',1)
        if k==4:
            for t in (1,5,10):stroke(im,(t+2,21,21,t+1),'#cdffff',1.5)
            stroke(im,(2,19,2,4,4,2,20,2),'#f4ffff',1)
            stroke(im,(4,22,20,22,22,20,22,4),'#4eabc6',1)
            star(im,7,6,4,'#ffffff')
        else:
            rng=random.Random(317)
            for j in range(6):
                for u in range(2,22):
                    y=3+3.5*j+math.sin(u*.38+j*.37)
                    dot(im,u,y,.58,'#ad5930')
                    dot(im,u,y-.6,.38,'#ffe192')
            for j in range(52):dot(im,rng.uniform(2,22),rng.uniform(2,22),.33,'#80452c')
    if k in (6,7):
        dot(im,12,12,11,'#18466a' if k==6 else '#882426','#b8ffff' if k==6 else '#ff7145',1.5)
        for j in range(3):stroke(im,(6,8+j*4,18,8+j*4),pale if k==6 else gold,1.6)
        if k==7:
            stroke(im,(12,6,12,13),'#fff5b1',2.5)
            dot(im,12,16.5,1.4,'#fff5b1')
    if k==8:
        for a in range(8):pen(im).arc(scale((1,1,23,23)),a*45,a*45+30,'#ff452a',6)
    return im
decals('emblem',[mark(i) for i in range(9)])
decals('rating',[mark(0),mark(1)],16)
tiny=mark(1)
tiny=ImageOps.colorize(tiny.convert('L'),'#39210b','#613216')
tiny.putalpha(mark(1).getchannel('A'))
decals('tiny_star',[mark(0),mark(1),tiny],8)
def booster(dir,t):
    im=Image.new('RGBA',(72,72))
    rect(im,(0,0,23.5,23.5),'#132d33',3,'#0d3035',.8)
    rect(im,(1,1,22.4,22.4),'#176257',2,'#92fff3',.7)
    for x in range(2,22):
        q=(x-t)%7
        stroke(im,(x,3,x,21),['#baffda','#38e6a5','#1da586','#188674','#127466','#0e564b','#0a403d'][q],1)
    for y in (2,21.5):
        for x in (3,9,15,20):dot(im,x,y,.57,'#fef6ba')
    return im.rotate(dir*90)
decals('runway',[booster(d,t) for d in range(4) for t in range(7)])
def well(t):
    im=mark(8)
    for i in range(4):
        a=math.pi*i/2+t*math.pi/16
        x,y=12+9*math.cos(a),12+9*math.sin(a)
        dot(im,x,y,1.2,'#fff6be','#fc722a',.55)
    return im
decals('pull',[well(t) for t in range(8)])

exec((R/'tools/expansion_art.py').read_text())
