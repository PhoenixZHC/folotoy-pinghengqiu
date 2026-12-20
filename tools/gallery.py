from PIL import Image,ImageDraw
from pathlib import Path
import array
P=Path('reports')
for f in P.glob('*.raw'):
    a=array.array('H',f.read_bytes());a.byteswap()
    (P/"frames").mkdir(exist_ok=True)
    (P/"frames"/(f.stem+".rgb565")).write_bytes(f.read_bytes())
    im=Image.new('RGB',(240,320))
    im.putdata([(((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31) for v in a])
    im.save(f.with_suffix('.png'));f.unlink()
def group(names,n,title,ratio):
    image=Image.new('RGB',(n*256+16,(len(names)+n-1)//n*336+16),'#d2dad7')
    for i,name in enumerate(names):image.paste(Image.open(P/(name+'.png')),(16+i%n*256,16+i//n*336))
    image.resize((int(image.width*ratio),int(image.height*ratio)),Image.Resampling.LANCZOS).save(P/(title+'.png'))
group(['home','guide','options','choose','calibrate','level01','level12','level21','level32','pause','clear','finale'],4,'screens',1)
group(['level%02d'%i for i in range(1,33)],8,'atlas',.66)
group(['level01','level12','level21','level32'],4,'boards',1)
if (P/"landed.png").exists():
    group(['pickup','stars' if (P/'stars.png').exists() else 'triplet','vortex','landed','silver','album','master','fullhouse'],4,'extras',1)
if (P/'skin8.png').exists():
    group(['trials','skin8','date','timeout','level04','level11','level22','sealed','timed','mirror','guide2','guide3'],4,'challenges',1)
    group(['skin%d'%i for i in range(9)],3,'workshop',1)

if (P/'warning.png').exists():
    group(['album','race_grid','countdown','warning','level22','mirror_win','stars','timed_end'],4,'upgrade',1)
if (P/'pause_lost.png').exists() and (P/'gameover.png').exists():
    group(['turnover','pause_lost','pause_gem','respawn','gameover','timeout','skin_goal','date'],4,'review',1)
if (P/'combo.png').exists():
    group(['guide4','bridge','open_rail','guide5','blue','relic','combo','relic_win','lab','custom','rush','rush_win'],4,'expansion',1)
    group(['statistics','platinum','honors','days','guide6','perfect'],3,'archive',1)

if (P/'steel.png').exists() and (P/'chapter.png').exists():
    group(['calibrate','steel','battery','battery_pause','flawless','chapter'],3,'polish',1)
group(['home','home_en','more','more_en','options_en','guide_en','play_en','pause_en'],4,'languages',1)
pair=Image.new('RGB',(496,328),'#172936')
for i,name in enumerate(['home','home_en']):
    pair.paste(Image.open(P/(name+'.png')),(4+i*248,4))
pair.save(P/'home_pair.png')
