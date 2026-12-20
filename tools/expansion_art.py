# Extra wire-order sprites. Executed by art.py with the same font and art writer.
def gadget(k,t=0):
    im=Image.new('RGBA',(72,72))
    def ring(r,c,w=1):dot(im,12,12,r,None,c,w)
    def spoke(a,r):return (12+r*math.cos(a),12+r*math.sin(a))
    if k=='bonus':
        dot(im,12,13,9,'#46221a')
        dot(im,12,11.5,9,'#b47210','#ffefa6',1.3)
        dot(im,12,11.5,6.8,'#824015',gold,.8)
        stroke(im,(8,11.5,16,11.5),'#fff2ac',2)
        stroke(im,(12,7.5,12,15.5),'#fff2ac',2)
    if k=='seal':
        dot(im,12,13,10,'#362014')
        dot(im,12,11,9.5,'#d26e08','#fff0a1',1.3)
        dot(im,12,11,7.2,['#9b3728','#12779e','#765298','#266355'][t],gold,.8)
        star(im,12,11,6,'#fff9cc')
        dot(im,12,11,1.5,gold)
    if k=='pair':
        dot(im,12,12,11,'#092449','#56e4fb',1)
        ring(8,'#149bb7',1.8)
        for i in range(3):
            a=math.pi*(i*2/3+t/12)
            stroke(im,(*spoke(a,7),*spoke(a+.62,8),*spoke(a+.95,10)),'#e1ffff',1.5)
        for j in (0,1):
            y=10+4*j
            stroke(im,(8,y,16,y,14-j*4,y-2+4*j) if not j else (16,y,8,y,10,y+2),'#90fff4',1.4)
    if k=='arm':
        dot(im,12,12,8,'#352d28','#af7954')
        for i in (0,1):
            a=t*math.pi/16+i*math.pi
            stroke(im,(*spoke(a,1),*spoke(a,9)),'#291c1e',5)
            stroke(im,(*spoke(a,1),*spoke(a,9)),'#f77237',3.6)
            dot(im,*spoke(a,8.6),2,'#ffdb7b','#783a10',.6)
        dot(im,12,12,4,'#633b25','#ffeecf')
        dot(im,11,11,1.5,ivory)
    if k=='plate':
        rect(im,(1,2,23,23),'#332415',4,'#f0b55a')
        rect(im,(3,3+t,21,20),'#136448' if t else '#b76620',3,mint if t else gold,1.4)
        stroke(im,(7,10,12,15,17,10),mint if t else ivory,2)
    if k=='bridge':
        for x in (1.5,22):stroke(im,(x,2,x,22),'#ffc86a',1.7)
        for j in range(min(t,5)):
            y=2+4*j
            rect(im,(2,y,22,y+3.5),'#207f86' if t<6 else '#a6452b',.7,'#96fffd' if t<6 else '#ffbe5e',.7)
            stroke(im,(6,y+1,18,y+1),ivory,.5)
    if k=='glass':
        dot(im,12,12,10.8,'#4854ac','#ffc4fa',1.3)
        stroke(im,(4,11,10,5,17,4,21,10,13,19,5,16,4,11),'#aea8fe',1.5)
        stroke(im,(5,15,17,4,9,16,19,8),'#c7d6ff',.8)
        if t:
            for a in (0,1.4,2.7,4.5,5.5):
                path=(*spoke(a,10),*spoke(a-.3,6),*spoke(a+.3,4),12,12)
                stroke(im,path,'#1f1437',2)
                stroke(im,path,'#ff9fd6',.8)
    if k=='push':
        ring(10,'#4fdafc',1.3)
        for i in range(4):
            a=i*math.pi/2
            stroke(im,(*spoke(a-.33,6),*spoke(a,9),*spoke(a+.33,6)),'#bbfbff',1.6)
    return im
for k,n in [('bonus',1),('seal',4),('pair',8),('arm',16),('plate',2),('bridge',7),('glass',2),('push',1)]:
    decals(k,[gadget(k,t) for t in range(n)])
for i,lines in enumerate([
 [('arm',3,'旋转挡板','橙色转臂会把球弹开'),('plate',0,'压力开关','踩下开关，开闸取百积分'),('bridge',5,'伸缩桥','青色能过，橙色预警后收回'),('glass',1,'易碎玻璃','离开后破裂，掉洞复位时修好')],
 [('pair',3,'双向虫洞','蓝色成对，离开后可原路传回'),('push',0,'排斥磁场','蓝圈向外推球，冲太快仍会落洞'),('seal',2,'章节纪念章','每章末关一枚，带到星门入册'),('seal',1,'金晶连击','八秒内接连拾取，最高六百分')],
 [('seal',0,'航行档案','查看成就、评级和每日历史'),('arm',1,'自定义','自由选择地面、洞口和时限'),('seal',3,'极限远征','随机连闯三十二关，失误即止'),('pair',0,'独立挑战','自定义与远征不改写竞速纪录')]]):
    im=sky();header(im,'机关手册' if i<2 else '航行手册','F I E L D   G U I D E')
    for j,(k,t,a,b) in enumerate(lines):
        y=101+j*49
        icon=gadget(k,t);im.paste(icon,scale((19,y-3)),icon)
        txt(im,49,y,a,14,gold,'cn','l');txt(im,49,y+19,b,11,ivory,'light','l')
    footer(im,f'{i+4} / 6    上下翻页    确定返回')
    add('lesson'+str(i),im)
def book(i):
    im=sky()
    header(im,['航行档案','章节评级','成就徽记','每日历史','星轨大满贯'][i],['L O G B O O K','C H A P T E R S','H O N O R S','D A I L Y','P E R F E C T'][i])
    if i==0:
        for j,a in enumerate(['累计通关','掉洞次数','游戏分钟','滚动距离  px','金晶总分','最高连击','远征纪录']):
            y=102+j*26
            txt(im,23,y,a,12,pale,'cn','l')
            stroke(im,(22,y+12,218,y+12),line,.5)
    if i==1:
        for j,a in enumerate(['原木工坊','冰封遗迹','机械工厂','星际迷宫']):
            y=104+j*44
            txt(im,54,y,a,13,ivory,'cn','l')
            stroke(im,(20,y+29,220,y+29),line,.6)
        txt(im,120,272,'集齐本章星级、金晶与纪念章得白金',10,gold)
    if i==2:
        for j,a in enumerate(['初次通关','零失误通关','金晶三连击','四枚纪念章','九款球体','全 96 星','限时全通','镜像全通','一命全通','远征全通']):
            x,y=23+(j%2)*102,104+(j//2)*36
            txt(im,x+19,y,a,11,ivory,'cn','l')
        txt(im,120,273,'集齐徽记并完成每日挑战解锁纪念页',10,gold)
    if i==4:
        orb(im,120,156,45)
        txt(im,120,242,'所有星门为你点亮',18,gold,'serif')
        txt(im,120,267,'四章纪念章   ·   十枚成就徽记',11,pale)
    footer(im,'上 / 下  翻页      确定  返回')
    return im
many('books',(book(i) for i in range(5)))
many('grades',(label(t,51,18,12,c) for t,c in zip(['未评级','铜','银','金','白金'],[dim,'#ffad7c',pale,gold,mint])))
many('chains',(label(t,76,16,11,gold) for t in ['金晶 +100','二连 +200','三连 +300','纪念章入手','闸墙已开','奖励 +100']))
add('points',label('得分',36,16,11,mint))
add('emptylog',label('还没有每日通关纪录',170,22,13,pale))
add('lab_title',label('自定义与远征',186,32,20,ivory))
add('lab_help',label('确定切换选项，远征随机单命',198,20,11,pale))
many('grounds',(option(t,k) for t in ['地面    原版','地面    冰面','地面    沙地','地面    加速带'] for k in [0,1]))
many('fields',(option(t,k) for t in ['洞口    原版','洞口    磁力','洞口    呼吸','洞口    双重'] for k in [0,1]))
many('deadlines',(option(t,k) for t in ['时限    不限','时限    20 秒','时限    35 秒','时限    60 秒'] for k in [0,1]))
add('unranked',label('不计竞速纪录',112,18,12,pale))
add('choose_lab',label('确定进入选关',136,18,12,gold))
