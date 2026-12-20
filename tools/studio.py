"""Offline 2.5D render. Projected solid rails cast shadows on a stained wood bed."""
from PIL import Image, ImageDraw, ImageFilter, ImageChops, ImageColor, ImageOps
from functools import lru_cache
import random, math

S=3
def xy(*v):return tuple(round(d*S) for d in v)
def color(c):return ImageColor.getrgb(c) if isinstance(c,str) else c
def mix(a,b,t):return tuple(round(i+(j-i)*t) for i,j in zip(color(a),color(b)))
def box(x,y,r):return xy(x-r,y-r,x+r,y+r)
def offset(mask,dx,dy):
    layer=Image.new('L',mask.size)
    layer.paste(mask,xy(dx,dy))
    return layer
def blurred(mask,r):
    return mask.filter(ImageFilter.GaussianBlur(r*S))
def shade(im,mask,c,opacity=1):
    im.paste(c,(0,0,*im.size),mask if opacity==1 else mask.point(lambda n:n*opacity))
def edge(im,mask,u,v,c,weight=1):
    shade(im,ImageChops.subtract(mask,offset(mask,u,v)),c,weight)

@lru_cache(None)
def grain(seed):
    # Anisotropic noise, with fibres warped around two knots.
    rng=random.Random(seed)
    w,h=xy(240,320)
    tex=Image.new('L',(w,h),125)
    for dx,dy,strength in [(4,14,.46),(6,90,.31),(10,325,.26),(28,580,.17),(w,h,.07)]:
        a=Image.frombytes('L',(dx,dy),rng.randbytes(dx*dy)).resize((w,h),Image.Resampling.BICUBIC)
        tex=Image.blend(tex,a,strength)
    mesh=[]
    def uv(x,y):
        u=x/S;v=y/S
        a=math.sin(u*.052+v*.025)*1.7+math.cos(u*.027-v*.061)*1.1
        for l,t in [(58,96),(178,206)]:
            a+=(v-t)*math.exp(-(((u-l)/44)**2+((v-t)/14)**2))*.96
        return (x,y+a*S)
    for y in range(0,h,12):
        for x in range(0,w,12):
            mesh.append(((x,y,x+12,y+12),(*uv(x,y),*uv(x,y+12),*uv(x+12,y+12),*uv(x+12,y))))
    return tex.transform((w,h),Image.Transform.MESH,mesh,resample=Image.Resampling.BILINEAR)
@lru_cache(None)
def foundation(k):
    tex=grain(42+k)
    a,b=[('#aa5830','#ffedba'),('#154359','#76c3bf'),('#743529','#ec9662'),('#23283e','#7186ac')][k]
    im=ImageOps.colorize(tex,a,b,blackpoint=31,whitepoint=188)
    # A large overhead softbox and darkening toward the edge of the tray.
    lamp=Image.new('L',(120,160))
    lamp.putdata([int(255*min(1,((x-44)/89)**2+((y-39)/144)**2)) for y in range(160) for x in range(120)])
    lamp=lamp.resize(im.size,Image.Resampling.BICUBIC)
    shade(im,lamp,'#1f0c16',.33)
    shade(im,ImageOps.invert(lamp),'#fff6dc',.11)
    # Subtle chapter-specific bed materials below the play objects.
    d=ImageDraw.Draw(im,'RGBA')
    rng=random.Random(93)
    if k==1:
        for _ in range(46):
            x,y=rng.randrange(240),rng.randrange(320)
            d.polygon(xy(x,y,x+34,y+9,x-8,y+34),fill=(207,251,255,20))
    elif k==2:
        for x in range(12,228,36):
            for y in range(42,294,36):
                d.rectangle(xy(x,y,x+36,y+36),outline=(56,24,27,65),width=2)
                d.ellipse(box(x+3,y+3,1.1),fill=(63,35,30,85))
    elif k==3:
        for _ in range(310):
            x,y=rng.randrange(240),rng.randrange(320)
            d.ellipse(box(x,y,rng.choice([.3,.5,.8])),fill=(202,230,255,rng.randrange(32,165)))
    return im

def rails(im,rectangles,k):
    mask=Image.new('L',im.size)
    d=ImageDraw.Draw(mask)
    for w in rectangles:
        d.rounded_rectangle(xy(*w),radius=S,fill=255)
    border=Image.new('L',im.size,255)
    ImageDraw.Draw(border).rounded_rectangle(xy(12,42,228,294),radius=4*S,fill=0)
    mask=ImageChops.lighter(border,mask)
    # Ambient contact, then a long and soft cast shadow from the upper left.
    shade(im,blurred(mask,3.3),'#1c0a11',.74)
    shade(im,blurred(offset(mask,3.4,4.3),2.1),'#13080b',.48)
    shade(im,blurred(offset(mask,1,1.3),.65),'#210e10',.62)
    # Leave contact shadows here. Raised sides and bevels are projected at runtime.

def pocket(im,x,y,goal):
    # A recessed bore: chamfer reflects the light on the opposite lip.
    d=ImageDraw.Draw(im)
    if goal:
        mask=Image.new('L',im.size)
        ImageDraw.Draw(mask).ellipse(box(x,y,14),fill=255)
        shade(im,blurred(mask,4),'#00ffbb',.62)
    for rad,dy,c in [(11,0,'#fce0a5'),(10.9,0,'#512e1b'),(10.1,.45,'#130e11'),
                     (9.4,1,'#170f11'),(9,1.3,'#070714')]:
        d.ellipse(box(x,y+dy,rad),c)
        if rad==10.9:
            d.arc(box(x,y,rad),12,122,'#eeb87c',width=3)
    # Deep inner wall visible on the far side with a crescent of bounced light.
    for j in range(14):
        t=j/13
        d.ellipse(box(x+.28*t,y-1.95+3.5*t,8.2+.2*t),mix('#b17140','#090a13',t**.68))
    d.ellipse(box(x+.4,y+1.7,8.2),'#030409')
    if goal:
        for r,c in [(12,'#0b352c'),(11.3,'#f3ffd4'),(10,'#19f1b0'),(9,'#0b876c'),(8,'#044644')]:
            d.ellipse(box(x,y,r),c)
        d.arc(box(x,y,8),25,147,'#10b891',width=4)
        star=[]
        for i in range(10):
            a=i*math.pi/5
            r=6.7 if not i%2 else 3.2
            star.append(xy(x+r*math.sin(a),y-r*math.cos(a)))
        d.polygon(star,'#fffbc4')

def table(g,i):
    k=i//8
    im=foundation(k).copy()
    d=ImageDraw.Draw(im)
    x,y=g['start']
    for r,c in [(9.8,'#764931'),(9.1,'#ffebaa'),(8.2,'#905c39')]:
        d.ellipse(box(x,y,r),outline=c,width=2)
    for x,y in g['holes']:pocket(im,x,y,False)
    pocket(im,*g['goal'],True)
    rails(im,g['walls'],k)
    return im

def sphere(x,y):
    # Mirror reflection of studio lights, a blue skylight and the warm floor.
    s=x*x+y*y
    z=math.sqrt(max(0,1-s))
    rx,ry,rz=2*z*x,2*z*y,2*z*z-1
    h=ry+.32*rx+.17*rz
    if h < -.12:
        c=mix('#425f88','#dbf7ff',min(1,(-h-.12)*1.4))
    elif h<.14:
        c=mix('#0e162e','#364767',(.14-h)/.26)
    else:
        c=mix('#243249','#e1f2ff',min(1,(h-.14)*1.34))
    if h>.24 and abs(rx-.5)<.23: c=mix(c,"#6e92ae",.5)
    if -.94<rx<-.36 and -.87<ry<-.24 and rz>-.05:
        c=(251,255,255)
    if .1<rx<.82 and -.9<ry<-.36 and rz>0:
        c=(182,226,254)
    c=mix(c,'#10142b',s**6*.9)
    c=mix(c,'#effaff',max(0,1-abs(z-.32)*7)*.86)
    c=mix(c,'#ffffff',math.exp(-24*((x+.33)**2+(y+.42)**2)))
    if (x+.31)**2+(y+.42)**2<.021:c=(255,255,255)
    if s>.96:c=(11,19,29)
    return c

@lru_cache(None)
def marble(r,pad,scale=1):
    res=pad*scale
    im=Image.new('RGBA',(2*res,2*res))
    data=[]
    for y in range(-res,res):
        for x in range(-res,res):
            u,v=(x+.5)/scale,(y+.5)/scale
            if u*u+v*v<=r*r:
                data.append((*sphere(u/r,v/r),255))
            else:
                d=math.hypot(u-r*.28,v-r*.33)/r
                a=max(0,min(1,(1.23-d)*2.7))
                data.append((21,12,20,int(204*a)))
    im.putdata(data)
    return im

@lru_cache(None)
def diorama():
    # Rotate the tray 34 degrees in plan. Extrude the separate rail and deck
    # silhouettes after projection, so height remains vertical on screen.
    w,h=xy(204,112)
    rgba=Image.new('RGBA',(w,h))
    cos,sin=math.cos(.59),math.sin(.59)
    def project(x,y,z=0):
        return 102+cos*(x-64)-sin*(y-48),54+.5*(sin*(x-64)+cos*(y-48))-z
    def plane(im):
        return im.transform((w,h),Image.Transform.AFFINE,
            (cos,2*sin,S*(64-102*cos-108*sin),-sin,2*cos,S*(48+102*sin-108*cos)),
            resample=Image.Resampling.BICUBIC)
    def lift(im,z):
        m=Image.new('L',(w,h))
        m.paste(im,xy(0,-z))
        return m
    sz=xy(128,96)
    mask=Image.new('L',sz)
    d=ImageDraw.Draw(mask)
    d.rounded_rectangle((0,0,sz[0]-1,sz[1]-1),4*S,fill=255)
    border=plane(mask)
    rail=mask.copy()
    d=ImageDraw.Draw(rail)
    d.rounded_rectangle(xy(5,5,123,91),S,fill=0)
    for line in [(31,0,31,29,58,29),(0,60,43,60),(39,60,39,75),
                 (77,95,77,66,108,66),(76,3,76,23),(96,29,126,29),(96,29,96,43)]:
        d.line(xy(*line),fill=255,width=5*S,joint='curve')
    floor=foundation(0).crop(xy(28,101,156,197))
    shade(floor,blurred(offset(rail,5,6),2.6),'#3a1511',.71)
    shade(floor,blurred(rail,2.2),'#210f15',.72)
    pocket(floor,59,74,False)
    pocket(floor,102,50,False)
    pocket(floor,103,15,True)
    mask=plane(rail)
    for j in range(25,-1,-1):
        rgba.paste(mix('#2c1010','#934124',1-j/25) if j!=19 else '#ffd580',(0,0,w,h),lift(border,-j/S))
    rgba.paste(plane(floor),(0,0),border)
    side=ImageChops.subtract(mask,offset(mask,-1.6,-1.3))
    for j in range(24):
        m=lift(mask,j/S)
        rgba.paste(mix('#7b321b','#d48436',j/24),(0,0,w,h),m)
        rgba.paste(mix('#3f170f','#8c381b',j/24),(0,0,w,h),lift(side,j/S))
    rgba.paste('#ffcb77',(0,0,w,h),m)
    edge(rgba,m,1,.6,'#fffbcb')
    edge(rgba,m,-.5,-.4,'#ffa52b')
    x,y=project(60,46)
    mask=Image.new('L',(w,h))
    ImageDraw.Draw(mask).ellipse(xy(x-10,y-6,x+22,y+8),fill=255)
    shade(rgba,blurred(mask,3),'#17090a',.76)
    b=marble(16,22,S)
    rgba.alpha_composite(b,xy(x-22,y-35))
    return rgba

def token(kind,k=0):
    # Transparent 24 px decals shared by the field, counter and field guide.
    im=Image.new('RGBA',xy(24,24))
    d=ImageDraw.Draw(im)
    def poly(p,c):
        d.polygon([xy(*v) for v in p],fill=c)
    if kind=='gem':
        d.ellipse(xy(7,16,20,21),fill=(37,12,5,135))
        poly([(12,2),(20,10),(12,21),(4,10)],'#632506')
        poly([(12,3),(19,10),(12,19),(5,10)],'#ff9b09')
        poly([(5,10),(12,3),(9,10)],'#ffdb51')
        poly([(12,3),(9,10),(15,10)],'#fff9c0')
        poly([(5,10),(9,10),(12,19)],'#d75504')
        poly([(9,10),(15,10),(12,19)],'#ffdb26')
        poly([(15,10),(19,10),(12,19)],'#f06a00')
        d.line(xy(6,10,12,4,18,10,8,10),'#fff8bc',width=2)
        poly([(8,3),(8.7,6),(12,7),(8.7,7.6),(8,11),(7.4,7.6),(4,7),(7.4,6)],'#ffffff')
    if kind=='socket':
        poly([(12,2),(20,10),(12,21),(4,10)],'#85a5b4')
        poly([(12,5),(18,10),(12,18),(6,10)],'#0f2f41')
    if kind=='vortex':
        for r,c in [(11.4,'#27153c'),(10.5,'#fabaff'),(9.7,'#934bfe'),(8.4,'#4a1ab3'),(7,'#1a0a56')]:
            d.ellipse(box(12,12,r),fill=c)
        for i in range(3):
            p=[]
            for j in range(47):
                a=i*math.tau/3+j*.061+k*math.tau/24
                r=1+j*.176
                p.append(xy(12+math.cos(a)*r,12+math.sin(a)*r))
            d.line(p,'#af6dff',width=6)
            d.line(p[20:],'#f2d9ff',width=3)
            d.ellipse(box(p[-1][0]/S,p[-1][1]/S,1.15),fill='#ffffff')
        d.ellipse(box(12,12,1.8),fill='#fff2ff')
    if kind in ('flash','jump'):
        t=k/7
        if kind=='jump':
            d.ellipse(box(12,12,10-5*t),outline='#c676ff',width=5)
        for j in range(6):
            a=j*math.pi/3+.5*t
            r=4+6*t
            x,y=12+r*math.cos(a),12+r*math.sin(a)
            col=('#ffffbf' if j%2 else '#ffb020') if kind=='flash' else '#ffe0ff'
            length=2.4-1.8*t
            d.line(xy(x-length,y,x+length,y),col,width=3)
            d.line(xy(x,y-length,x,y+length),col,width=3)
    return im
