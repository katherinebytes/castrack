"""Compile the original panorama layers, UI lettering and menu icons."""
import math, random, itertools
from horizons import horizon
from skyline import heavens, coastal_city, valley
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT=Path('generated')
FONTS=Path('assets/fonts')
W,H,HZ=1344,350,184
def rgb(c):
    if isinstance(c,tuple): return c
    return tuple(bytes.fromhex(c))
def mix(a,b,f): return tuple(round(x*(1-f)+y*f) for x,y in zip(rgb(a),rgb(b)))
def rgb565(c):
    r,g,b=rgb(c)
    return ((r>>3)<<11)|((g>>2)<<5)|(b>>3)
def array(name,values,step=18):
    return 'static const '+name+'[]={\n'+'\n'.join('    '+','.join(map(str,values[i:i+step]))+',' for i in range(0,len(values),step))+'\n};\n'

# Cap-height based fonts. Store coverage at four bits per pixel.
def lettering():
    src=['#include "graphics.h"']
    fonts=[('small','Barlow-Bold',8),('label','Barlow-Bold',10),('body','Barlow-Bold',12),
           ('numerals','BarlowCondensed-ExtraBoldItalic',17),
           ('subhead','BarlowCondensed-ExtraBoldItalic',21),
           ('headline','BarlowCondensed-ExtraBoldItalic',32),
           ('logo','Barlow-BlackItalic',19),('jumbo','BarlowCondensed-ExtraBoldItalic',42)]
    for name,face,cap in fonts:
        factor=4
        font=ImageFont.truetype(str(FONTS/(face+'.ttf')),round(cap*factor/.70))
        symbols=' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:+-.?!%/<>#()=|,'
        data=[]
        metrics=[]
        stamps=[]
        for code in range(32,96):
            ch=chr(code)
            if ch not in symbols or (name=='jumbo' and ch not in '0123456789GO:.-') or (name=='logo' and ch not in 'CASTRK'): ch=' '
            adv=round(font.getlength(ch)/factor)
            if name=='small': adv+=1
            bb=font.getbbox(ch,anchor='ls')
            x,y=math.floor(bb[0]/factor),math.floor(bb[1]/factor)
            w,h=math.ceil(bb[2]/factor)-x,math.ceil(bb[3]/factor)-y
            if ch==' ':
                metrics.append((0,0,0,0,0,max(3,adv),0,0))
                continue
            im=Image.new('L',(w*factor,h*factor))
            ImageDraw.Draw(im).text((-x*factor,-y*factor),ch,255,font=font,anchor='ls')
            im=im.resize((w,h),Image.Resampling.LANCZOS)
            alpha=[min(15,max(0,(p-6+8)//16)) for p in im.getdata()]
            first=len(stamps)
            if (name in ('headline','subhead','numerals','label') and ch in '0123456789:./+-'
                or name in ('label','small') and ch in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.+-/:'):
                stamps.extend('{%d,%d}'%(396*(k//w)+k%w,a) for k,a in enumerate(alpha) if a)
            metrics.append((len(data),x,cap+y,w,h,adv,first,len(stamps)-first))
            if len(alpha)%2: alpha.append(0)
            data.extend((a<<4)|b for a,b in zip(alpha[::2],alpha[1::2]))
        src.append(array('uint8_t bitmap_'+name,data,30))
        src.append(array('Glyph glyph_'+name,['{'+','.join(map(str,row))+'}' for row in metrics],4))
        if stamps: src.append(array('Stamp stamps_'+name,stamps,10))
        src.append('const Font %s={glyph_%s,bitmap_%s,%d,%s};'%(name,name,name,cap,'stamps_'+name if stamps else '0'))
    OUT.joinpath('fonts.c').write_text('\n'.join(src))

def sun_position(i,night):
    if i>=3: return [(12,119),(140,123),(-77,104)][i-3]
    y=(124,125,130)[i] if night else (122,129,128)[i]
    x=round((-18,15,-34)[i]/360*W)+(68,-54,54)[i]
    return x,y

def make_sky(i,night=False):
    rng=random.Random(7403+i)
    im=Image.new('RGB',(W,H))
    g=ImageDraw.Draw(im)
    def poly(vertices,c):
        for off in (-W,0,W):
            g.polygon([(round(x+off),round(y)) for x,y in vertices],fill=rgb(c))
    def circle(x,y,r,c):
        poly([(x+r*math.cos(a*math.pi/24),y+r*math.sin(a*math.pi/24)) for a in range(48)],c)
    if i>=3:
        horizon(i,night,im,g,poly,circle,mix,*sun_position(i,night))
        return im
    stops=[
        [(0,'0758ba'),(90,'0e9af2'),(151,'80e1ff'),(184,'fff4ca'),(185,'4bbad0'),(226,'12c5cb'),(310,'026cac')],
        [(0,'2e569e'),(80,'41a4d4'),(140,'ffc282'),(184,'ffe4a8'),(185,'f4ba79'),(243,'e99c5e'),(318,'c5644b')],
        [(0,'342874'),(79,'7144b4'),(127,'ff70aa'),(164,'ffb190'),(184,'ffe2aa'),(185,'c292b2'),(256,'6765b4'),(318,'303978')]
    ][i]
    if night:
        stops=[
            [(0,'060b2b'),(90,'0d1d58'),(126,'4d4199'),(171,'ff728f'),(184,'ffaa85'),(185,'3883a6'),(218,'274886'),(297,'082154')],
            [(0,'050b27'),(90,'191346'),(122,'573580'),(175,'c85287'),(184,'ff946f'),(185,'703466'),(236,'532353'),(316,'1b1740')],
            [(0,'050b2d'),(62,'12164f'),(109,'233077'),(166,'3984aa'),(184,'77cbd4'),(185,'286080'),(243,'173771'),(314,'0b163c')]
        ][i]
    for y in range(H):
        val=stops[-1][1]
        for (l,a),(h,b) in zip(stops,stops[1:]):
            if l<=y<=h: val=mix(a,b,(y-l)/(h-l));break
        g.line((0,y,W,y),fill=rgb(val))
    sx,sun=sun_position(i,night)
    heavens(i,night,poly,circle,random.Random(i+728),im,mix,sun,sx)
    for _ in range(52):
        x=rng.randrange(W)
        y=rng.randint(37,151)
        scale=rng.uniform(.4,1.25)
        if y>128: scale*=.5
        if abs((x-sx+W//2)%W-W//2)<60 and abs(y-sun)<22: continue
        if night:
            if y<113: continue
            scale*=.78
        def cloud(v,c): poly([(x+dx*scale,y+dy*scale) for dx,dy in v],c)
        c1,c2,c3=[('fffcef','e1f4ff','bbdff7'),('fff4dc','ffddbb','edb69d'),('ffe6cf','ffbbba','d087ae')][i]
        if night:
            c1,c2,c3=[('db83b8','8e5da6','674c99'),('d46492','954591','7a3d80'),('76c4d0','4a80b0','42689d')][i]
        cloud([(-54,2),(-42,-2),(-21,-4),(-12,-14),(5,-17),(19,-7),(37,-6),(54,0),(26,4),(-15,4)],c1)
        cloud([(-53,2),(-14,0),(6,-10),(19,-7),(26,-1),(54,0),(22,6)],c2)
        cloud([(-16,3),(4,2),(24,-1),(49,1),(29,6)],c3)
        cloud([(-70,7),(-48,5),(-23,7),(-62,8)],c2)
    # Distant land is built in interlocking tiers, with lit and shaded facets.
    colors=[
        [('98d8e4','b8e8ee','8cc5d8'),('68b0c5','9bd2d0','5aacc3'),('399eb3','55c4be','267e9f')],
        [('e89771','ffb982','d08573'),('cd715a','f59160','b85b55'),('a3494a','e97650','893e4b')],
        [('b481b3','ffb8bf','9b75ac'),('8568ac','c092c5','695b9c'),('4c538e','8978b8','404577')]
    ][i]
    if night:
        colors=[
            [('613d82','b55491','51327a'),('403577','8455a6','362a65'),('1d295c','4b4790','171e52')],
            [('81346d','de5984','722c69'),('4a205b','993761','411e54'),('271b4b','642554','23163d')],
            [('385192','88bfd7','394b8a'),('2a377a','4b7ea9','1e316d'),('192058','3c5490','181d51')]
        ][i]
    for depth,(base,light,dark) in enumerate(colors):
        for x0 in range(-60,W+80,73):
            x=x0+rng.randint(-30,30)
            if depth and rng.random()<(.46 if i==0 else .20): continue
            y=HZ-2+depth*4
            h=rng.randint(15,53)+i*9-depth*7
            w=h*rng.uniform(1.05,2.4)
            if i==1:
                y+=5
                poly([(x-w,y),(x-.5*w,y-.47*h),(x-.4*w,y-.52*h),(x-.35*w,y-h),
                    (x+.22*w,y-h),(x+.25*w,y-.73*h),(x+.37*w,y-.70*h),(x+.44*w,y-.31*h),(x+w,y)],base)
                poly([(x-.35*w,y-h),(x-.23*w,y-h),(x-.2*w,y-h*.44),(x-.7*w,y)],light)
                poly([(x-.04*w,y-h),(x+.22*w,y-h),(x+.26*w,y-.52*h),(x+.42*w,y-.39*h),(x+w,y),(x+.25*w,y)],dark)
                poly([(x-.4*w,y-h*.59),(x+.26*w,y-h*.60),(x+.26*w,y-h*.55),(x-.4*w,y-h*.49)],mix(light,base,.66))
            else:
                a=(x-w,y); p=(x-.24*w,y-h*.69); q=(x,y-h); b=(x+w,y)
                poly([a,p,q,(x+.3*w,y-h*.52),b],base)
                poly([a,p,q,(x-.18*w,y-.35*h),(x-.66*w,y)],light)
                poly([q,(x+.3*w,y-h*.52),b,(x+.25*w,y),(x+.10*w,y-.51*h)],dark)
                poly([(x-.05*w,y-.7*h),(x+.07*w,y-.45*h),(x+.12*w,y),(x-.16*w,y)],mix(light,base,.65))
                if i==2 and h>=42:
                    poly([q,(x+.22*w,y-h*.64),(x+.09*w,y-.70*h),(x+.09*w,y-.54*h),(x-.08*w,y-.79*h),(x-.24*w,y-h*.69)],('9ebeda' if night else 'ffe0de') if depth==0 else ('6785ba' if night else 'dbb9cf'))
                if i==0 and depth:
                    poly([(x-w,y),(x-.26*w,y-h*.25),(x+.1*w,y-h*.12),(x+.7*w,y-h*.08),b],(('32356f','262458') if night else ('5ac397','419f97'))[depth-1])
                    poly([(x-w,y),(x+w,y),(x+.35*w,y+1),(x-.42*w,y+2)],'9586b5' if night else 'f9e3af')
    # The reflection narrows at the horizon. Keep it fixed to the sun as
    # the camera pans. Scattered facets also break up the open water.
    if i!=1:
        for y in range(194,330,2):
            a=(y-164)*.4
            x=sx+rng.uniform(-a,a)
            w=rng.uniform(3,a)
            c=mix(im.getpixel((round(x)%W,y)),('ffc9dd' if night else 'fff8da'),rng.uniform(.2,.96))
            poly([(x-w,y),(x+1,y-1),(x+w,y),(x,y+1)],c)
    if i==0: coastal_city(poly,circle,night,mix)
    else: valley(i,night,poly,circle)
    for _ in range(400):
        y=rng.randint(HZ+8,H-4)
        x=rng.randrange(W)
        w=rng.randint(3,17)+int((y-HZ)*.25)
        color=mix(im.getpixel((x,y)),rng.choice(['ffffff','e8feff','fff4a6','0f3877']),rng.uniform(.07,.35))
        poly([(x-w,y),(x+2,y-.8),(x+w,y),(x+3,y+1)],color)
    return im

def write_sky():
    out=['#include "graphics.h"']
    for i in range(12):
        sky=make_sky(i%6,i>=6)
        sky.save(OUT/f"sky{i}.png")
        runs=[]
        lines=[]
        for y in range(H):
            end=0
            cursor=0
            for c,g in itertools.groupby(rgb565(sky.getpixel((x,y))) for x in range(W)):
                end+=len(list(g))
                # Seek straight to the first visible 128-pixel sector.
                while cursor<end:
                    lines.append(len(runs))
                    cursor+=128
                runs.append('{%d,%d}'%(end,c))
        assert len(lines)==11*H
        assert len(runs)<65536
        out.append(array(f'Run sky{i}',runs,10))
        out.append(array(f'uint16_t rows{i}',lines))
    out.append('const Sky skies[2*COURSES]={'+','.join('{sky%d,rows%d,{%d,%d}}'%(i,i,*sun_position(i%6,i>=6)) for i in range(12))+'};')
    out.append('const int16_t waves[1024]={'+','.join(str(round(math.sin(a*math.pi/512)*4096)) for a in range(1024))+'};')
    out.append('const uint32_t reciprocals[4097]={0,'+','.join(str((1<<30)//z) for z in range(1,4097))+'};')
    OUT.joinpath('sky.c').write_text('\n'.join(out))

if __name__=='__main__':
    lettering()
    write_sky()
