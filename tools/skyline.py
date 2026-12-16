"""Landmarks, sky and shoreline for the six panoramic lighting setups."""
import math
import random

def heavens(theme, night, poly, circle, rng, im, mix, sun, sx):
    width = im.width
    if night:
        for _ in range(600):
            x,y=rng.randrange(width),rng.randrange(14,157)
            c=rng.choice(['4b709f','879fcf','bddbec','fdf6df'])
            poly([(x,y),(x,y),(x,y)],c)
            if rng.randrange(24)==0:
                poly([(x-2,y),(x,y-1),(x+2,y),(x,y+1)],'97c4ff')
                poly([(x,y+2),(x,y-2),(x,y)],'ffffff')
        if theme==2:
            # Intersecting curtains with individually shaded folds.
            for base,sky,light,wave in [(103,'181951','8c57e8',-17),(125,'17347a','3bf7c8',21)]:
                for k in range(11):
                    def band(x):
                        t=x*2*math.pi/width
                        return base+wave*math.cos(t*5)+9*math.sin(t*9)-k*4
                    steps=range(0,width+1,21)
                    a=[(x,band(x)) for x in steps]
                    b=[(x+3,y-5) for x,y in a]
                    poly(a+b[::-1],mix(light,sky,1-(1-k/11)**2))
                for x in range(0,width,21):
                    t=x*2*math.pi/width
                    h=base+wave*math.cos(t*5)+9*math.sin(t*9)
                    poly([(x,h-2),(x+1,h-2),(x+19,h-27)],mix(light,sky,.52))
        for x,y in [(93,95),(702,56),(1110,104),(364,118)]:
            poly([(x-39,y+13),(x-2,y-1),(x+1,y),(x-2,y+1)],'819de8')
            circle(x,y,1,'fffff0')
    # Compact halo with the lightest band immediately behind the disc.
    target=('ffb3cb','eb7e79','8ac6ff')[theme] if night else ('fff8a2','fff6ac','ffc07c')[theme]
    bg=im.getpixel((round(sx)%width,sun))
    radius=(19,30,18)[theme] if night else (15,20,23)[theme]
    for r in range(radius+34,radius,-3):
        t=((radius+35-r)/35)**1.75
        circle(sx,sun,r,mix(bg,target,.69*t))
    if night and theme==1:
        for k in range(4):
            a,b=-58-3*k,58+3*k
            poly([(sx+a,sun-8-a*.33),(sx+a,sun-6-a*.33),(sx+b,sun-6-b*.33),(sx+b,sun-8-b*.33)],
                 ('935d9e','ffc584','f09d87','ffedd8')[k])
    circle(sx,sun,radius,'fff9d3' if not night else ('ffe7de','ffc37c','eafffa')[theme])
    if night:
        if theme==1:
            for k in range(9):
                y=sun-radius+7+6*k
                w=math.sqrt(max(1,radius**2-(y-sun)**2))
                poly([(sx-w,y),(sx+w,y-3),(sx+w-1,y+1),(sx-w+2,y+4)],mix('ffa778','d44d77',k/9))
            for k in (0,3,4,7):
                a,b=-65+k,65-k
                poly([(sx+a,sun+6-a*.33+k),(sx+a,sun+8-a*.33+k),(sx+b,sun+8-b*.33+k),(sx+b,sun+6-b*.33+k)],
                     'fff4db' if k in (0,3) else 'fca391')
        else:
            for x,y,r in [(-7,5,4),(-3,9,2),(4,-6,3),(-4,-12,1),(8,-3,2),(9,9,2)]:
                circle(sx+x,sun+y,r,'f4c9d0' if not theme else 'b3e5fa')
    elif theme:
        for dy in range(4,radius,4):
            w=math.sqrt(radius**2-dy**2)+1
            poly([(sx-w,sun+dy),(sx+w,sun+dy),(sx+w,sun+dy+1),(sx-w,sun+dy+1)],'ffad77')

def coastal_city(poly, circle, night, mix):
    rng=random.Random(37)
    horizon=189
    def rect(x,y,w,h,c):
        poly([(x,y),(x+w,y),(x+w,y+h),(x,y+h)],c)
    shadow,lit,glass,trim,light,water = (
        ('12193f','483670','241e5c','e859ae','ffe4ac','394c8b') if night else
        ('39769e','abe5eb','6dbbcf','ffdfab','fffde3','3aacc7'))
    # Low waterfront, stepped high-rises and their broken reflections.
    for centre,span in [(-173,73),(92,84),(472,124),(966,110)]:
        for tier in range(2):
            for offset in range(-span,span,11+4*tier):
                x=centre+offset
                w=rng.randrange(9,19)
                h=int((1-(abs(offset)/span)*.65)*rng.uniform(17,63)/(tier+1))
                if offset==0 or abs(offset)<6: h+=12
                y=horizon-h+tier
                rect(x,y,w,h,shadow if tier else glass)
                rect(x,y,w*2//3,h,lit if not tier else glass)
                rect(x,y,w,1,trim if (x%4==0) else light)
                if h>31:
                    rect(x+w//3,y-4,w//3,3,glass)
                    rect(x+w//2,y-11,0,9,shadow)
                    rect(x+w//2,y-11,1,1,'ff6c7a')
                if not night:
                    poly([(x+1,y+1),(x+w*2//3,y+1),(x+1,y+h//2)],light)
                for z in range(y+4,horizon-1,4 if tier else 5):
                    c=rng.choice([light,light,'ffac78','9cf9ff']) if night else shadow
                    if night and rng.randrange(3)==0: continue
                    rect(x+1,z,rng.randrange(1,max(2,w//2)),0,c)
                    if night and rng.randrange(2): rect(x+w-4,z,2,0,c)
                if not tier:
                    for delta in range(5,h//2+6,3):
                        rect(x+rng.randrange(-3,3),horizon+delta,w-4,1,
                             mix(water,rng.choice([glass,trim,light]),.46))
        rect(centre-span-3,horizon,span*2+19,2,shadow)
        rect(centre-span,horizon+2,span*2+9,0,trim)
        # A curved observation wheel on the seafront.
        x=centre-span+14
        t=horizon-15
        col='ff93ca' if night else 'fdf9dc'
        circle(x,t,14,col)
        circle(x,t,13,glass)
        for i in range(12):
            a=math.pi*i/6
            q=(x+14*math.cos(a),t+14*math.sin(a))
            poly([(x,t),q,(x+.5,t+.5)],lit)
            circle(*q,1,light if night else 'ea725e')
        poly([(x-7,horizon),(x,t-1),(x+7,horizon),(x,t+4)],col)
    for x,y,r in [(-71,199,13),(210,197,7),(271,206,20),(872,199,13),(1230,211,20)]:
        poly([(x,y-r),(x,y-2),(x-r*.73,y-2)],light)
        poly([(x+2,y-r*.8),(x+2,y-2),(x+r*.5,y-2)],trim if night else 'fc865e')
        poly([(x-r,y),(x+r,y),(x+r*.3,y+2),(x-r*.6,y+2)],shadow)

def valley(theme, night, poly, circle):
    rng=random.Random(344)
    if theme==1:
        # High spires break up the flat mesa silhouettes.
        for centre in (-251,-40,179,457,826):
            for i in range(5):
                x=centre+i*10+rng.randint(-5,4)
                h=rng.randint(14,48)
                base=196
                a,b,c=('322352','70316a','fb5789') if night else ('9f4149','d06244','ffab56')
                poly([(x-13,base),(x-6,base-h*.38),(x-3,base-h),(x+3,base-h),(x+6,base-h*.46),(x+11,base)],b)
                poly([(x-2,base-h),(x+3,base-h),(x+6,base-h*.46),(x+11,base),(x,base)],a)
                poly([(x-6,base-h*.38),(x-3,base-h),(x-1,base-h),(x-4,base-h*.36)],c)
        for x,y in [(101,117),(122,125),(-96,105),(-106,121),(499,130),(835,93)]:
            r=rng.randrange(4,8)
            circle(x,y,r,'ff7254')
            poly([(x-r,y),(x-1,y+r*1.5),(x+1,y+r*1.5),(x+r,y)],'ad3b59')
            poly([(x-2,y-r),(x-1,y+r*1.5),(x+1,y+r*1.5),(x+2,y-r)],'ffeab4')
            poly([(x-1,y+r*2),(x+1,y+r*2),(x,y+r*2+1)],'381e45')
    if theme==2:
        for x in range(0,1344,4):
            y=204+round(7*math.sin(x/34))
            top=y-rng.randint(7,18)
            poly([(x-6,y),(x,top),(x+5,y)],'141c49' if night else '4a386d')
        for x in range(0,1344,51):
            y=202+round(6*math.sin(x/34))
            poly([(x-8,y),(x,y-10),(x+11,y),(x+10,y+4),(x-8,y+4)],'302954' if night else '514774')
            poly([(x-10,y),(x,y-11),(x+11,y),(x,y-7)],'6ca4be' if night else 'f2acb6')
            for a in (-4,1,5):
                poly([(x+a,y),(x+a+1,y),(x+a+1,y+1),(x+a,y+1)],'ffd994')
