"""Seamless backgrounds for the three Rush worlds, authored at LCD scale."""
import math
import random


def horizon(i, night, im, draw, poly, circle, mix, sx, sy):
    rng=random.Random(309+i)
    w,h=im.size
    def rect(x,y,dx,dy,c):
        poly([(x,y),(x+dx,y),(x+dx,y+dy),(x,y+dy)],c)
    def line(x,y,u,v,c):
        poly([(x,y),(u,v),(u,v)],c)
    def gradient(stops):
        for (a,c),(b,d) in zip(stops,stops[1:]):
            for y in range(a,b):
                draw.line((0,y,w,y),fill=mix(c,d,(y-a)/(b-a)))
    def stars(n):
        for _ in range(n):
            x,y=rng.randrange(w),rng.randrange(172)
            c=rng.choice(['fff6da','acd7ff','cdaeff','ffbdeb'])
            if rng.randrange(16)==0:
                line(x-2,y,x+2,y,c)
                line(x,y-2,x,y+2,c)
            else: rect(x,y,0,0,c)
    def sun(radius,c,inner):
        for r in range(radius+24,radius,-4):
            circle(sx,sy,r,mix(im.getpixel((sx%w,sy)),c,.14))
        circle(sx,sy,radius,c)
        circle(sx,sy,radius-3,inner)

    if i==3:
        gradient([(0,'090f37'),(104,'306097'),(188,'62f3d4'),(189,'205572'),(h,'071935')] if night else
                 [(0,'34509a'),(84,'42c8d6'),(134,'ffe4ae'),(188,'ffac8a'),(189,'4bcec4'),(h,'0c576d')])
        if night: stars(500)
        sun(23,'bffdfa' if night else 'ffd080','fffeeb')
        for x in range(0,w,29):
            y=rng.randrange(62,160)
            length=rng.randrange(16,93)
            poly([(x-length,y),(x-14,y-3),(x,y-8),(x+10,y-4),(x+length*.42,y)],
                 ('5887a2' if y<123 else '70bcbc') if night else ('ffe9bc' if y<123 else 'ffcfac'))
        # Mist settles between three receding planes of limestone karst.
        tiers=(('44869d','5cadaf','387393'),('275576','32858f','164263'),('102b52','216777','0c1d40')) if night else (
               ('85b8ad','c1d6b0','74a7aa'),('458e88','81bc92','347889'),('175761','40a078','123951'))
        for layer,(mid,light,dark) in enumerate(tiers):
            for x in range(-10,w,31+layer*17):
                if rng.randrange(6)<layer: continue
                a=x+rng.randint(-8,8)
                y=182+layer*6
                t=y-rng.randrange(46,89)+layer*10
                b=rng.randrange(8,25)
                poly([(a-2*b,y),(a-b,t+23),(a-b*.6,t+4),(a,t),(a+b*.7,t+3),
                      (a+b,t+34),(a+2*b,y)],mid)
                poly([(a,t),(a+b*.7,t+3),(a+b,t+34),(a+2*b,y),(a+2,y),(a+b/3,t+20)],dark)
                poly([(a-b,t+23),(a-b*.6,t+4),(a,t),(a-b*.35,t+29),(a-b*1.2,y)],light)
                for _ in range(4):
                    circle(a+rng.randint(-b//2,b//2),t+2,rng.randint(2,5),light)
                if layer==2 and t<156:
                    rect(a-2,t+7,3,y-t-7,'8bedde' if night else 'd3fff2')
                    line(a,t+10,a-1,y,'ffffff')
                    rect(a-7,y-1,14,2,'a5f4e3')
            if layer<2:
                for x in range(0,w,74):
                    y=rng.randint(152,183)
                    poly([(x-70,y),(x+40,y-4),(x+70,y),(x-15,y+1)],'6eb6bb' if night else 'bddbbe')
        for x in (-88,156,554,923):
            poly([(x-36,197),(x-9,175),(x+14,175),(x+37,197)],'18404d')
            for j in range(4):
                b=15-2*j
                y=174-9*j
                rect(x-b/2,y,b,11,'542445' if night else 'a43437')
                rect(x-b/2+1,y+2,b-2,3,'ffcb64')
                poly([(x-b,y-2),(x-b*.6,y-1),(x,y-8),(x+b*.6,y-1),(x+b,y-2),
                      (x+b-3,y+2),(x-b+3,y+2)],'161e43')
                line(x-b,y-2,x,y-8,'fc865b')
            line(x,128,x,143,'332344')
        for _ in range(340):
            x,y=rng.randrange(w),rng.randint(194,325)
            rect(x,y,rng.randint(4,43),0,'418294' if night else '9cead2')
    elif i==4:
        gradient([(0,'090c27'),(95,'3c214c'),(180,'ef3552'),(196,'812244'),(h,'250e30')] if night else
                 [(0,'35235a'),(93,'ab3c58'),(158,'ff9752'),(191,'ffe89a'),(192,'ec4534'),(h,'541532')])
        if night: stars(480)
        sun(26,'ff6642','ffcc60' if night else 'fffacd')
        for _ in range(80):
            x,y=rng.randrange(w),rng.randint(60,158)
            poly([(x-70,y),(x-9,y-7),(x+28,y-4),(x+85,y)],'602549' if night else 'e96142')
        for j in range(2):
            for x in range(0,w,41):
                y=rng.randrange(123+j*29,180)
                poly([(x-65,187),(x-18,y+5),(x,y),(x+20,y+14),(x+60,190)],
                     ('792950','36183b')[j] if night else ('c54b3b','813044')[j])
        for x in (-44,208,492,794,1070):
            y=rng.randint(108,131)
            for j in range(18):
                dx=x+j*3+rng.randrange(-8,9)
                dy=y-7-j*4
                r=4+j
                circle(dx,dy,r,'361c39' if night else '702940')
                circle(dx-r//3,dy+4,r*.7,'57203f' if night else '963044')
            poly([(x-117,190),(x-41,y+26),(x-15,y),(x+15,y),(x+60,y+48),(x+119,191)],'281737')
            poly([(x-15,y),(x+10,y),(x-28,y+43),(x-112,190),(x-41,y+26)],'702441')
            for j in range(7):
                a=x+rng.randint(-14,14)
                b=a+rng.randint(-65,65)
                poly([(a,y),(a+3,y),(b,y+41),(b+4,y+43),(2*b-a,187),(b-3,y+42)],'ff4b23')
                line(a,y,b,y+41,'ffcc39')
            rect(x-16,y-1,32,3,'ffda64')
            for _ in range(64):
                a=x+rng.randint(-38,38)
                b=y-rng.randint(1,39)
                line(a,b,a+(a-x)*.09,b+2,rng.choice(['ff572c','ffdd43','ffa028']))
        for x in range(0,w,11):
            y=188+rng.randint(-5,6)
            rect(x,y,12,16,'26152d')
            if rng.randrange(3)==0:
                rect(x,y-13,4,18,'1b1830')
                rect(x,y-12,4,1,'ff6d34')
        for _ in range(540):
            x,y=rng.randrange(w),rng.randint(201,340)
            poly([(x-13,y),(x+35,y-3),(x+19,y+2)],rng.choice(['ff6927','ffb628','d13524','3b1d34']))
    else:
        gradient([(0,'02051d'),(122,'21134b'),(187,'692b84'),(188,'0a1839'),(h,'04071d')] if night else
                 [(0,'100b3f'),(95,'46368f'),(154,'ec71c2'),(191,'ffab9f'),(192,'243d79'),(h,'080c33')])
        for j in range(3):
            for x in range(0,w,8):
                y=99+44*math.sin(x*math.tau*3/w)+j*6
                y2=99+44*math.sin((x+8)*math.tau*3/w)+j*6
                poly([(x,y),(x+8,y2),(x+8,y2+3+j),(x,y+5)],
                     ('261859','34206e','402175')[j] if night else ('664db1','7956ba','9562c7')[j])
        stars(1390)
        for x,y,r in [(sx,132,54),(sx+728,126,47)]:
            # A tilted ring passes behind the upper hemisphere and in front below.
            for half in (0,1):
                for b,c in [(2.25,'9675de'),(2.18,'dfcaff'),(2.07,'765dc5'),(1.98,'ffccce'),(1.82,'a18ae3')]:
                    def ring(a,u):
                        dx=r*u*math.cos(a)
                        return x+dx,y+r*u*.14*math.sin(a)-.27*dx
                    for n in range(24):
                        a=(n/24+1-half)*math.pi
                        t=a+math.pi/24
                        poly([ring(a,b),ring(t,b),ring(t,b-.06),ring(a,b-.06)],c)
                if not half:
                    circle(x,y,r+1,'cffbff')
                    for dy in range(-r,r+1):
                        dx=math.sqrt(r*r-dy*dy)
                        c=mix('69f9ff' if night else 'ffefd0','412d91' if night else 'cf3388',
                              min(1,max(0,.48+.45*dy/r+.09*math.sin(dy*.43))))
                        line(x-dx,y+dy,x+dx,y+dy,c)
                        line(x+dx*.53-dy*.14,y+dy,x+dx,y+dy,mix(c,'261458',.56))
            circle(x-82,y+15,7,'ffd9c7')
            circle(x-80,y+16,6,'7747af')
        for x in range(0,w,7):
            y=rng.randrange(169,188)
            rect(x,y,8,28,'191c49')
            rect(x,y,3,24,'464085')
            rect(x,y+1,4,0,'62edff')
            if x%21==0: line(x+2,y-12,x+2,y,'ea84ff')
        for y in range(194,350):
            rect(0,y,w,0,mix('2878a3' if night else '72d7fc','131138',min(1,(y-194)/32)))
        for x in range(0,w,28):
            line(x,194,x*3-w,349,'384577')
        for k in range(1,12):
            rect(0,194+k*k,w,0,'5968ab')
        for x,y,r in [(206,104,26),(925,111,32),(1010,128,9)]:
            circle(x,y,r+1,'d0fffb')
            circle(x,y,r,'589bbb')
            circle(x+r//4,y-r//6,r*7//8,'372969')
            circle(x-r-9,y-6,4,'ffca8b')
    # Leave a quiet strip at the lower pole for steep dives.
    for y in range(323,h):
        rect(0,y,w,0,mix(im.getpixel((0,322)),['0a404e','4a112a','121436'][i-3],(y-322)/28))
