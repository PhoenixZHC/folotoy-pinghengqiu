"""English copy for every localized sprite, indexed by its Chinese source."""
from PIL import Image, ImageChops
import struct

COPY = {
    '星 轨':'ORBIT', '更多':'More', 'English':'简体中文',
    '上 / 下  选择      确定  进入':'Up / Down   Select       OK   Open',
    '上 / 下  选择       确定  进入':'Up / Down   Select     OK   Open',
    '上 / 下  选择      确定  操作':'Up / Down   Select       OK   Confirm',
    '上 / 下  切换      确定  进入':'Up / Down   Browse       OK   Open',
    '上 / 下  翻页      确定  返回':'Up / Down   Pages       OK   Home',
    '正在检测体感':'Checking sensor', '请稍候':'Please wait',
    '未检测到体感芯片':'No motion sensor', '本固件仅能在体感版上运行':'Motion model required',
    '普通版请刷入对应机型的固件':'Install firmware for the Standard model',
    '体感通信异常':'Sensor error', '暂时无法读取体感芯片':'Cannot read sensor',
    '请重试，或关机后重新开机':'Retry or restart the device',
    '体感未就绪':'Sensor offline', '未收到连续的体感数据':'Motion data interrupted',
    '请稍候，或按确定重新检测':'Wait or press OK to retry',
    '确定  重新检测':'OK   Retry', '也会自动重试':'Retrying automatically',
    '继续挑战':'Continue', '选择关卡':'Levels', '游戏设置':'Settings', '玩法说明':'How to play',
    '继续游戏':'Resume', '重新校准':'Recalibrate', '重玩本关':'Restart level',
    '返回首页':'Home', '下一关':'Next level', '完成旅程':'Finish',
    '声音    关闭':'Sound    Off', '声音    仅音效':'Sound    Effects', '声音    音乐与音效':'Sound    All',
    '灵敏度    柔和':'Tilt    Gentle', '灵敏度    标准':'Tilt    Normal', '灵敏度    灵敏':'Tilt    High',
    '开始挑战':'Play', '挑战模式':'Challenges', '球体工坊':'Marbles', '限时竞速':'Time trial',
    '一命到底':'One life', '镜像世界':'Mirror', '每日挑战':'Daily challenge', '重新出发':'Try again',
    '确认出发':'Start', '修改日期':'Change date', '航行档案':'Logbook', '自定义与远征':'Custom & Rush',
    '开始自定义':'Play custom', '极限远征':'Rush', '返回挑战':'Challenges', '返回自定义':'Custom setup',
    '重启远征':'Restart Rush', '声音设置':'Sound settings', '全部声音':'Sound', '关闭':'Off', '开启':'On',
    '背景音乐':'Music', '游戏音效':'Effects', '灵敏度':'Sensitivity', '柔和':'Gentle', '标准':'Normal',
    '灵敏':'High', '返回暂停':'Back to pause', '关':'Off',
    '上 / 下  选择     确定  更改':'Up / Down   Select       OK   Change',
    '上加  下减     确定  保存':'Up +      Down –      OK   Save',
    '全部声音已关闭':'All sound muted', '调节音量将开启声音':'Adjust the volume to unmute',
    '上下调节，零档关闭':'Up / Down to adjust. Zero mutes.',
    '屏幕朝上，拿稳定零':'Hold still, screen up',
    '反倾刹车，上键校准，确定暂停':'Tilt back to brake. Up resets tilt.',
    '进入绿星过关':'Reach the green star', '掉洞回起点，计时不中断':'Fall in a pit? Time keeps ticking.',
    '金晶可选，通关入册':'Optional gems', '每关三颗，银色表示已收集':'Three per level. Silver means saved.',
    '紫色虫洞随机传送':'Random portals', '第九关起，落地后再倾斜':'Level 9 onward. Tilt after landing.',
    '机关手册':'Obstacles', '红色弹墙':'Red bumpers', '碰撞后强力反弹':'Bounce off red walls at speed.',
    '冰面与沙地':'Ice and sand', '浅蓝更滑，黄沙减速':'Blue ice slides. Sand slows you.',
    '活动挡板':'Sliding gates', '等待黑黄栏杆收回再过':'Wait for the striped bar to retract.',
    '钥匙与锁门':'Locked goal', '拿到金钥匙才能进入星门':'Pick up the gold key to unlock it.',
    '磁力黑洞':'Magnetic pits', '靠近红圈会被吸引，反倾挣脱':'Tilt away to escape the red ring.',
    '呼吸黑洞':'Timed pits', '蓝盖可过，红色倒数后打开':'Blue is safe. Red opens soon.',
    '加速带':'Boost strips', '沿绿色光带流动方向加速':'Follow the green lights for speed.',
    '三星与皮肤':'Three stars', '无失误、集齐金晶各多一星':'Clear, avoid falls, get all gems.',
    '已暂停':'Paused', '恢复后将自动校准':'Recalibrates on recovery',
    '确定重试   上 / 下返回':'OK   Retry     Up / Down   Home', '拿稳设备':'Hold steady',
    '屏幕朝上，保持静止':'Keep still, screen up', '上 / 下  返回首页':'Up / Down    Home',
    '屏幕朝上，稍微放平':'Level the screen', '继续时将重新校准，请拿稳':'Hold steady to resume',
    '回到起点':'Resetting', '本局':'Run', '最佳':'Best', '本次通过':'Cleared', '本局失误':'Falls',
    '还差':'Need', '确定  重新定零':'OK   Recalibrate', '金晶收藏大师':'Gem master',
    '新球解锁':'New ball', '挑战模式已开放':'Challenges unlocked', '星门已开':'Unlocked',
    '需要钥匙':'Need key', '剩余':'Left', '通过':'Won', '体感总线通信异常':'Sensor bus error',
    '未收到有效体感数据':'No motion data', '星门开启':'Goal reached', '耗时':'Time', '失误':'Falls',
    '星途圆满':'Journey complete', '所有星门都已点亮':'All levels complete',
    '确定  返回首页':'OK   Home', '存档不可用':'Save failed',
    '初次通关':'First win', '零失误通关':'No falls', '金晶三连击':'Triple gem', '四枚纪念章':'All seals',
    '九款球体':'All marbles', '全 96 星':'All 96 stars', '限时全通':'Time ace', '镜像全通':'Mirror ace',
    '一命全通':'One life ace', '远征全通':'Rush ace', '成就':'Badge', '完成':'Done', '电量低':'Low batt.',
    '静音':'Mute', '最快':'Best', '上  校准      确定  暂停':'Up   Calibrate     OK   Pause',
    '选择挑战日期':'Pick a date', '时间耗尽':"Time’s up", '挑战结束':'Game over',
    '原木工坊':'Woodshop', '冰封遗迹':'Ice ruins', '机械工厂':'Factory', '星际迷宫':'Star maze',
    '经典':'Classic', '限时':'Timed', '一命':'One life', '镜像':'Mirror', '每日':'Daily', '自定义':'Custom',
    '经典模式全通后开放':'Clear all classic levels to unlock',
    '连续闯关纪录':'Best streak', '收集更多金晶解锁这款球':'Collect more gems to unlock',
    '确定装备并返回':'OK to equip and return', '已装备':'Equipped', '年  /  月  /  日':'Year  /  Month  /  Day',
    '上下调整，确定下一项':'Up / Down   Edit     OK   Next', '每日最好':'Daily best',
    '一旦失误，从第一关重来':'One fall sends you to level 1',
    '本关倒计时结束':'You ran out of time', '仅翻转棋盘，向低处滚动':'Flipped board, normal tilt',
    '同日棋盘与机关组合固定':'One fixed layout per day', '最后完成的关卡数':'Levels cleared',
    '失误即结束，不可续关':'One fall ends your run', '各章限时 20 / 25 / 30 / 35 秒':'Chapters   20 / 25 / 30 / 35 sec',
    '每集齐 12 颗解锁新球':'New marble every 12 gems',
    '搭配地形或随机连闯 32 关':'Edit terrain or shuffle 32 levels', '远征结束，失误即止':'One fall ends Rush',
    '银色钢球':'Steel', '黄铜':'Brass', '黑曜石':'Obsidian', '翡翠':'Jade', '黄金':'Gold', '冰晶':'Frost',
    '熔岩':'Lava', '星空':'Galaxy', '传奇星核':'Star core',
    '旋转挡板':'Rotors', '橙色转臂会把球弹开':'Orange arms knock you away.',
    '压力开关':'Switches', '踩下开关，开闸取百积分':'Open the gate for a 100 pt bonus.',
    '伸缩桥':'Bridges', '青色能过，橙色预警后收回':'Cross on blue. Orange retracts.',
    '易碎玻璃':'Glass', '离开后破裂，掉洞复位时修好':'Breaks behind you. Falls reset it.',
    '双向虫洞':'Two-way portals', '蓝色成对，离开后可原路传回':'Step off blue to use it again.',
    '排斥磁场':'Repulsion', '蓝圈向外推球，冲太快仍会落洞':'Blue pushes back. Go slowly.',
    '章节纪念章':'Chapter seals', '每章末关一枚，带到星门入册':'Bring the seal to each chapter goal.',
    '金晶连击':'Gem combos', '八秒内接连拾取，最高六百分':'Chain gems within 8s for 600 pts.',
    '查看成就、评级和每日历史':'Badges, ranks and daily records.',
    '自由选择地面、洞口和时限':'Choose terrain, pits and a timer.',
    '随机连闯三十二关，失误即止':'32 shuffled levels. One life.',
    '独立挑战':'Unranked', '自定义与远征不改写竞速纪录':'Custom and Rush skip race records.',
    '航行手册':'Modes', '章节评级':'Chapter ranks', '成就徽记':'Badges', '每日历史':'Daily history',
    '星轨大满贯':'Orbit master', '累计通关':'Wins', '掉洞次数':'Falls', '游戏分钟':'Minutes played',
    '滚动距离  px':'Distance (px)', '金晶总分':'Gem score', '最高连击':'Best combo', '远征纪录':'Rush record',
    '集齐本章星级、金晶与纪念章得白金':'Platinum needs all stars, gems and the seal.',
    '集齐徽记并完成每日挑战解锁纪念页':'Get all badges and a daily win for a bonus page.',
    '所有星门为你点亮':'All gates shine for you', '四章纪念章   ·   十枚成就徽记':'Four seals   ·   Ten badges',
    '未评级':'Unrated', '铜':'Bronze', '银':'Silver', '金':'Gold', '白金':'Platinum',
    '金晶 +100':'Gem +100', '二连 +200':'Pair +200', '三连 +300':'Triple +300', '纪念章入手':'Seal found',
    '闸墙已开':'Gate open', '奖励 +100':'Bonus +100', '得分':'Pts', '还没有每日通关纪录':'No daily wins yet',
    '确定切换选项，远征随机单命':'OK to change. Rush gives one life.',
    '地面    原版':'Floor    Original', '地面    冰面':'Floor    Ice', '地面    沙地':'Floor    Sand',
    '地面    加速带':'Floor    Boost', '洞口    原版':'Pits    Original', '洞口    磁力':'Pits    Magnetic',
    '洞口    呼吸':'Pits    Timed', '洞口    双重':'Pits    Both', '时限    不限':'Timer    None',
    '时限    20 秒':'Timer    20 sec', '时限    35 秒':'Timer    35 sec', '时限    60 秒':'Timer    60 sec',
    '不计竞速纪录':'Unranked', '确定进入选关':'OK   Pick level',
}
COPY.update({f'{i} / 6    上下翻页    确定返回':f'{i} / 6      Up / Down   Pages      OK   Home' for i in range(1,7)})
LEVELS = """Venus Gust Moon Sails Arch Waves Echo Polaris
Mist Reef Azure Tide Skyline Glow Fog Haven
Dunes Ember Clouds Corona Wind Flare Core Sunset
Void Twins Rings Comet Spiral Nebula Night Dawn""".split()

def encode_patch(before, after):
    """Pack one changed span per row, with a local palette for antialiasing."""
    diff = ImageChops.difference(before, after)
    if not diff.getbbox():
        return
    # Derive colors from changed rows alone so the art behind the text
    # (especially full-screen illustrations) cannot dominate the palette.
    spans = []
    pixels = bytearray()
    for y in range(after.height):
        box = diff.crop((0,y,after.width,y+1)).getbbox()
        if box is None:
            spans.append(None)
            continue
        left, _, right, _ = box
        spans.append((left, right-left))
        pixels.extend(after.crop((left,y,right,y+1)).tobytes())
    indices = Image.frombytes('RGB',(len(pixels)//3,1),bytes(pixels)).quantize(16)
    pal = indices.getpalette()
    result = bytearray()
    for i in range(16):
        r,g,b = (pal[3*i:3*i+3] or [0,0,0])
        result.extend(struct.pack('>H', ((r&248)<<8)|((g&252)<<3)|(b>>3)))
    result.extend(bytes(2*len(spans)))
    data = iter(indices.tobytes())
    for y,span in enumerate(spans):
        if span is None:
            continue
        struct.pack_into('<H',result,32+2*y,len(result))
        left,width = span
        result.extend([left,width])
        for i in range(0,width,2):
            result.append(next(data)*16 + (next(data) if i+1<width else 0))
    assert next(data,None) is None
    if len(result)%2:
        result.append(0)
    return result
