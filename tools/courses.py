"""Authoring data for CasTrack. Distances are metres along the road."""
from rush import RUSH
import math
import random
from pathlib import Path

TRACKS = [
    dict(place='CORAL BAY', level='EASY', length=1640, width=9.7, yaw=-18,
         tunnels=[(936,1072)],
         gates=[396, 808, 1220], medals=(27.5, 31, 38),
         # Begin, end, total turn in degrees. Ease in and out of each turn.
         turns=[(56,226,70), (272,436,-103), (490,640,66),
                (724,850,55), (900,1112,-132), (1224,1374,86),
                (1402,1560,-61)],
         heights=[(0,11),(128,7),(292,9),(480,24),(634,8),(808,8),(1020,19),
                  (1140,23),(1164,23),(1232,19),(1444,7),(1580,10),(1640,10)],
         ramps=[(1164,0,0.16)], bridges=[(0,104),(290,404),(540,890),(1096,1312),(1512,1640)],
         pads=[(108,0),(428,-4),(648,3),(864,-4),(1112,0),(1372,4),(1560,0)],
         special=[(32,-17,'STAND',14),(100,26,'TOWER',24),(180,-38,'BOAT',13),(300,30,'BOAT',10),
                  (448,23,'TURBINE',21),(672,23,'TOWER',22),(746,-34,'BOAT',16),
                  (984,-21,'STAND',17),(1210,29,'TOWER',31),(1310,24,'BOAT',12),
                  (1564,16,'STAND',14),(1612,-17,'STAND',17)]),
    dict(place='EMBER MESA', level='MEDIUM', length=2220, width=8.9, yaw=15,
         tunnels=[(268,352),(1824,1948)],
         gates=[520,1084,1688], medals=(36, 42, 53),
         turns=[(50,215,-88),(242,380,109),(400,510,-43),(674,830,124),
                (902,1074,-112),(1100,1260,-111),(1304,1448,78),
                (1620,1790,-113),(1830,1960,89),(1994,2148,73)],
         heights=[(0,28),(120,16),(300,9),(496,20),(580,25),(612,25),(692,20),
                  (858,6),(998,22),(1168,12),(1380,32),(1496,28),(1528,28),
                  (1648,23),(1768,11),(1920,9),(2090,27),(2220,16)],
         ramps=[(612,24,.19),(1528,28,.20)], bridges=[(362,510),(548,760),(1200,1288),(1416,1736),(2064,2220)],
         pads=[(80,0),(212,-4),(504,0),(556,0),(844,4),(1088,0),(1292,4),(1472,0),(1804,-4),(2144,3)],
         special=[(52,16,'STAND',12),(148,25,'TURBINE',25),(320,-23,'TURBINE',29),
                  (468,0,'ARCH',22),(760,22,'TURBINE',24),(878,0,'ARCH',20),(1044,-22,'TURBINE',24),
                  (1240,17,'STAND',15),(1420,0,'ARCH',25),(1700,-23,'TURBINE',27),
                  (1960,0,'ARCH',21),(2152,-19,'STAND',16)]),
    dict(place='CLOUD PASS', level='HARD', length=2816, width=8.4, yaw=-34,
         tunnels=[(280,408),(2484,2592)],
         gates=[676,1396,2132], medals=(45, 53, 67),
         turns=[(56,210,110),(270,430,-147),(480,630,62),(782,925,-102),
                (950,1066,97),(1102,1260,126),(1290,1390,-53),(1560,1700,-114),
                (1760,1916,146),(1936,2050,-68),(2080,2210,80),(2370,2528,-135),
                (2530,2640,74),(2656,2772,-58)],
         heights=[(0,54),(166,28),(372,18),(520,31),(672,41),(704,41),(806,34),
                  (1012,14),(1222,21),(1428,45),(1460,45),(1584,39),(1750,18),
                  (1920,39),(2090,24),(2240,40),(2272,40),(2392,32),(2570,13),(2756,24),(2816,24)],
         ramps=[(704,32,.21),(1460,36,.22),(2272,40,.23)],
         bridges=[(0,270),(472,915),(1100,1192),(1290,1732),(1860,2040),(2120,2444),(2700,2816)],
         pads=[(104,3),(240,-3),(446,0),(648,0),(932,4),(1080,-4),(1276,2),(1408,0),
               (1720,4),(1912,-4),(2060,3),(2216,0),(2544,4),(2752,-4)],
         special=[(44,-17,'STAND',15),(90,26,'TURBINE',36),(144,-32,'TURBINE',31),
                  (360,22,'TURBINE',24),(570,-21,'TURBINE',31),(850,25,'TURBINE',33),
                  (1040,-17,'STAND',15),(1150,0,'ARCH',26),(1316,31,'TURBINE',36),
                  (1548,-35,'TURBINE',40),(1596,-29,'TURBINE',33),(1972,23,'TURBINE',25),
                  (2156,-18,'STAND',14),(2448,-30,'TURBINE',32),(2604,0,'ARCH',24),(2764,16,'STAND',14)])
] + RUSH

def smooth(t):
    t=max(0,min(1,t))
    return t*t*(3-2*t)

def heading(track,d):
    value=track['yaw']
    for a,b,angle in track['turns']:
        t=max(0,min(1,(d-a)/(b-a)))
        e=.20
        if t<e: w=t*t/(2*e)
        elif t>1-e: w=1-e-(1-t)**2/(2*e)
        else: w=t-e/2
        value+=angle*w/(1-e)
    return math.radians(value)

def height(track,d):
    knots=track['heights']
    h=knots[0][1]
    for (a,h1),(b,h2) in zip(knots,knots[1:]):
        h+=(h2-h1)*smooth((d-a)/(b-a))
    for takeoff,gap,slope in track['ramps']:
        # Each jump starts with 8 m of transition, then a constant-grade lip.
        t=d-takeoff
        if -32<=t<=0:
            h+=slope*((t+32)**2/16 if t < -24 else t+28)
        elif 0<t<gap:
            h+=28*slope*(1-t/gap)
        elif 0<t<32 and not gap:
            h+=28*slope*(1-t/32)
    return h

def road(track):
    x=z=0
    segments=[]
    for d in range(0,track['length']+25*4,4):
        a=heading(track,d)
        curvature=(heading(track,d+10)-heading(track,d-10))/20
        bank=max(-.32,min(.32,-curvature*18))
        grade=(height(track,d+2)-height(track,d-2))/4
        pitch=0
        y=height(track,d)
        stride,shift=4,0
        for start,length,side in track.get('loops',[]):
            if start<=d<start+length:
                assert not curvature and not grade
                u=(d-start)/length
                pitch=round(65536*u)
                radius=length/(2*math.pi)
                y+=radius*(1-math.cos(math.tau*u))
                stride=radius*(math.sin(math.tau*(u+4/length))-math.sin(math.tau*u))
                shift=side*(smooth(u+4/length)-smooth(u))
        flags=[]
        lane=0
        if d in track['gates']+[track['length']]: flags.append('GATE')
        for lip,gap,slope in track['ramps']:
            if lip-32<=d<lip: flags.append('RAMP')
            if lip<=d<lip+gap: flags.append('GAP')
            if lip-24<=d<=lip+gap+24: flags.append('OPEN')
        if any(low<=d<high for low,high in track['tunnels']): flags.append('TUNNEL')
        if any(low<=d<=high for low,high in track['bridges']): flags.append('BRIDGE')
        for start,l in track['pads']:
            if start<=d<start+20:
                lane=l
                flags.append('BOOST')
        if abs(curvature)>.004 and d%16==0: flags.append('CHEVRON')
        width=track['width']+.58*math.sin(d/95)+min(.8,abs(curvature)*42)
        # Flare the takeoff and landing decks to catch a wide racing line.
        if track.get('loops'):
            for lip,_,_ in track['ramps']:
                flare=smooth((d-lip+76)/48)*smooth((lip+208-d)/80)
                width+=(track['width']+1.4-width)*flare
        segments.append((round(x*256),round(z*256),round(y*256),
                         round(4096*math.cos(a)),round(-4096*math.sin(a)),
                         round(bank*4096),round(grade*4096),
                         (round(a*32768/math.pi)+32768)%65536-32768,round(width*256),lane,'|'.join(flags) or '0',pitch))
        mid=heading(track,d+2)
        x+=stride*math.sin(mid)+shift*math.cos(mid)
        z+=stride*math.cos(mid)-shift*math.sin(mid)
    return segments

def scenery(i,track,segments):
    rng=random.Random(2780+i)
    props=[]
    def add(d,x,kind,size,y=0):
        props.append((d//4,int(x),y,kind,size,rng.randrange(256),rng.randrange(2)))
    for prop in track['special']: add(*prop)
    for d in range(0,track['length']+60,4):
        seg=segments[d//4]
        bridge='BRIDGE' in seg[10]
        if any(start-16<=d<=start+n+16 for start,n,_ in track.get('loops',[])): continue
        for side in (-1,1):
            if i>=3:
                if d%48==12 and 'OPEN' not in seg[10]:
                    add(d,side*round(seg[8]/256+.7),'LAMP',5)
                if d%24==0 and rng.random()<.74:
                    kind=rng.choice([('BLOSSOM','BLOSSOM','PAGODA','FALLS'),
                                     ('STACK','SMELTER','STACK','LAVA'),
                                     ('CRYSTAL','ARRAY','CRYSTAL','ORBITER')][i-3])
                    scale={'BLOSSOM':10,'PAGODA':23,'FALLS':35,'STACK':28,
                           'SMELTER':36,'LAVA':17,'ARRAY':19,'CRYSTAL':22,'ORBITER':16}[kind]
                    add(d,side*rng.randint(18,42),kind,rng.randint(scale*2//3,scale*4//3),
                        rng.randint(10,30) if kind=='ORBITER' else -rng.randint(1,8))
                continue
            if d%80==0 and d>0 and 'GAP' not in seg[10]:
                add(d,side*round(seg[8]/256+1),'FLAG',6)
            if d%40==20 and bridge and 'OPEN' not in seg[10]:
                add(d,side*round(seg[8]/256+.7),'LAMP',4)
            if d%12==0 and rng.random()<(.33 if bridge else .80):
                dx=rng.randint(15,24) if not bridge else rng.randint(24,48)
                add(d,side*dx,('TREE','CACTUS','PINE')[i],rng.randint(5,12)+i*2, -rng.randint(2,7) if bridge else -1)
            if d%32==8 and rng.random()<(.44 if bridge else .78):
                dx=rng.randint(30,72)
                add(d,side*dx,'CLIFF',rng.randint(7,24)+6*i,-rng.randint(8,20))
            if d%16==4 and not bridge and rng.random()<.36:
                add(d,side*rng.randint(15,35),'ROCK',rng.randint(2,5),-1)
        if i>=3 and d%176==100 and 'TUNNEL' not in seg[10]:
            side=rng.choice((-1,1))
            add(d,0 if i!=4 else 19*side,('CRANES','VENT','SHUTTLE')[i-3],13,
                -4 if i==4 else rng.randint(13,20))
        if i<3 and d%168==84: add(d,rng.choice((-1,1))*rng.randint(26,80),'BALLOON',rng.randint(6,12),rng.randint(20,52))
    # The fan of stays is attached to the road at both ends of each
    # span. Store the distance to the tower in samples for depth ordering.
    for tower in ((624,740),(),(860,1660,2352),(),(),())[i]:
        add(tower,0,"PYLON",28)
        for direction in (-1,1):
            for length in (2,4,6,8,10):
                delta=direction*length
                add(tower+4*delta,delta,"STAY",28)
    return sorted(props,key=lambda p:(p[0],-abs(p[1])))

def route(track,segments):
    data=[(s[0],-s[1]) for s in segments[:track['length']//4+1:3]]
    data.append((segments[track['length']//4][0],-segments[track['length']//4][1]))
    cx=(max(p[0] for p in data)+min(p[0] for p in data))/2
    cy=(max(p[1] for p in data)+min(p[1] for p in data))/2
    scale=1024/max(max(abs(x-cx) for x,_ in data),max(abs(y-cy) for _,y in data))
    return [(round((x-cx)*scale),round((y-cy)*scale)) for x,y in data]

def export():
    out=['/* Generated by tools/courses.py */','#include "course.h"']
    desc=[]
    for i,track in enumerate(TRACKS):
        seg=road(track)
        props=scenery(i,track,seg)
        points=route(track,seg)
        assert len(seg)<=1536 and all(s[2]<32768 and 0<s[8]<4096 for s in seg)
        for key,kind,dataset in [('path','Slice',seg),('props','Prop',props),('map','MapPoint',points)]:
            out.append(f'static const {kind} {key}{i}[] = {{')
            out.extend('    {'+','.join(map(str,row))+'},' for row in dataset)
            out.append('};')
        gates=','.join(str(d//4) for d in track['gates']+[track['length']])
        medals=','.join(str(round(s*128)) for s in track['medals'])
        name=f'SUMMER {i+1}' if i<3 else f'RUSH {i-2}'
        desc.append('    {"%s","%s","%s",path%d,props%d,map%d,%d,{%s},{%s},%d,%d},'%
                    (name,track['place'],track['level'],i,i,i,track['length']//4,gates,medals,len(props),len(points)))
    out.append('const Course courses[COURSES] = {')
    Path('generated/courses.c').write_text('\n'.join(out+desc+['};','']))

if __name__=='__main__': export()
