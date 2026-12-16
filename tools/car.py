"""Build the CasTrack single-seater and GT coupe. X is right, Y is up and Z is forward."""
import math,sys,subprocess
from pathlib import Path

gt='--gt' in sys.argv
ghost='--ghost' in sys.argv
race='--race' in sys.argv or ghost
points=[]
wheels=[]
faces=[]
lookup={}
accents=["fff5dc","ffed55","42eaf5","17213a","ff4451","edff6c"]
paints=['ff451e','16dabb','3b8bff','fede3d','faf8df','ad64f4']
palette=['PAINT','151c2c','323c50','edf6fa','455973','343847','131624','ffb822',
         'a2abb3','63dce6','ffc838','191c2b','ff2a28','e33a2f','fff9da','f2eecc']
BODY,CARBON,SLATE,WHITE,STEEL,RUBBER,BLACK,AMBER,ALLOY,GLASS,YELLOW,VISOR,TAIL,RED,LIGHT,IVORY=range(len(palette))

def pt(p):
    q=tuple(round(v*256) for v in p)
    if q not in lookup:
        lookup[q]=len(points)
        points.append(q)
    return lookup[q]

def face(color,*vs,detail=False,shade=None,cull=0):
    if detail and race: return
    a,b,c=vs[:3]
    u=[b[i]-a[i] for i in range(3)]; v=[c[i]-a[i] for i in range(3)]
    n=[u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]
    length=math.sqrt(sum(k*k for k in n))
    if length<.000001: return
    # Directional lighting is baked into the faceted material ramps.
    if shade is None:
        l=(n[0]*-.48+n[1]*.88+n[2]*-.12)/length
        shade=max(0,min(7,round(3+3.9*l)))
    if cull<0: vs=vs[::-1]
    # Only closed solids can drop their back faces. Struts, wings and
    # one-sided painted details must show from either side of the car.
    faces.append((tuple(pt(p) for p in vs),color*8+shade,int(race and cull!=0)))

def block(x1,y1,z1,x2,y2,z2,c,top=None,detail=False):
    p=[(x,y,z) for y in (y1,y2) for z in (z1,z2) for x in (min(x1,x2),max(x1,x2))]
    for indices in [(0,2,3,1),(0,1,5,4),(1,3,7,5),(3,2,6,7),(2,0,4,6),(4,5,7,6)]:
        # Vertices above wind inwards.
        idx=list(reversed(indices))
        if idx[0]==1 and detail: continue
        face(top if top is not None and indices[0]==4 else c,*(p[j] for j in idx),detail=detail,cull=1)

def piece(rings,colors,ends=None):
    # Rings viewed from the rear, from the lower left up around the outside.
    for a,b in zip(rings,rings[1:]):
        for k in range(len(a)):
            j=(k+1)%len(a)
            face(colors[k%len(colors)],a[k],b[k],b[j],a[j],cull=1)
    if ends is not None:
        for i in range(1,len(rings[0])-1):
            face(ends,rings[0][0],rings[0][i],rings[0][i+1],cull=1)
            face(ends,rings[-1][0],rings[-1][i+1],rings[-1][i],cull=1)

def body(sections,colors,ends=CARBON):
    rings=[]
    for z,w,low,top,shoulder,taper in sections:
        rings.append([(-w,low,z),(-w,shoulder,z),(-w*taper,top,z),(w*taper,top,z),(w,shoulder,z),(w,low,z)])
    piece(rings,colors,ends)

def tyre(side,z,r,w,detail):
    first=len(points)
    mid=1.065 if z<0 else 1.045
    n=7 if ghost else 10 if race else 16
    def ring(x,radius,step=0):
        return [(side*(mid+x),r+radius*math.cos((k+step)*2*math.pi/n),z+radius*math.sin((k+step)*2*math.pi/n)) for k in range(n)]
    outline=[(-w,.88*r),(-w+.049,r),(w-.047,r),(w,.88*r)]
    if race: outline=[(-w,r),(w,r)]
    for a,b in zip(outline,outline[1:]):
        u=ring(*a); v=ring(*b)
        for k in range(n):
            j=(k+1)%n
            shade=round(1.1+max(0,math.cos((k+.7)*2*math.pi/n))*3)
            if a[0]==-w or b[0]==w: shade=min(7,shade+2)
            face(RUBBER,u[k],u[j],v[j],v[k],shade=shade,cull=side)
    for sign in [-1,1]:
        circ=ring(sign*w,(1 if race else .88)*r)
        centre=(side*(mid+sign*w),r,z)
        for k in range(n): face(BLACK,circ[k-1],circ[k],centre,shade=3,cull=side*sign)
    if race:
        if not ghost:
            if '--chase' not in sys.argv:
                # The orbit camera sees the face of the wheel. Two narrow
                # rings and five moving spokes keep it legible at 20 px.
                for rad,dx,col in [(.76,.009,BODY),(.61,.018,SLATE)]:
                    circ=ring(w+dx,r*rad)
                    centre=(side*(mid+w+dx),r,z)
                    for k in range(n):
                        face(col,circ[k-1],circ[k],centre,shade=5,cull=side)
            hub=len(points)
            if '--chase' not in sys.argv:
                def spoke_point(a,t):
                    return (side*(mid+w+.032),r+r*t*math.cos(a),z+r*t*math.sin(a))
                for k in range(5):
                    a=k*2*math.pi/5
                    face(ALLOY,spoke_point(a-.23,.59),spoke_point(a+.17,.59),
                         spoke_point(a+.89,.10),spoke_point(a-.73,.10),shade=5,cull=side)
            wheels.append((first,hub,len(points),round(side*mid*256),round(r*256),round(z*256)))
        return
    for j,(rad,c) in enumerate([(.715,BODY),(.645,SLATE),(.515,BLACK),(.205,ALLOY),(.115,CARBON)]):
        circ=ring(w+.004*(j+1),r*rad)
        centre=(side*(mid+w+.004*(j+1)),r,z)
        for k in range(n): face(c,circ[k-1],circ[k],centre,shade=4,detail=j>=2)
    hub=len(points)
    for k in range(6):
        a=k*math.pi/3
        def spoke(v,t): return (side*(mid+w+.016),r+r*v*math.cos(a+t),z+r*v*math.sin(a+t))
        face(STEEL,spoke(.16,-.2),spoke(.52,-.13),spoke(.55,.17),spoke(.16,.32),detail=True,shade=6)
    wheels.append((first,hub,len(points),round(side*mid*256),round(r*256),round(z*256)))

# The second chassis shares the same wheelbase and contact patch. Folded
# fenders and a single glazed cabin give it a low, wide silhouette.
def grand_tourer():
    points.clear()
    faces.clear()
    lookup.clear()
    wheels.clear()
    body([(-2.09,1.036,.212,.835,.61,.81),(-1.69,1.16,.145,.926,.68,.84),
          (-1.12,1.16,.139,.955,.74,.79),(-.61,1.071,.158,.904,.66,.78),
          (.46,1.062,.138,.826,.55,.83),(1.15,1.16,.14,.812,.632,.8),
          (1.68,1.164,.162,.711,.49,.78),(2.16,1.056,.15,.486,.378,.86)],
         [BODY,BODY,BODY,BODY,BODY,BLACK],BODY)
    # Wraparound smoked glass. A dark lower edge separates the body and
    # the cabin. The roof and screen are separate, slightly raised skins.
    body([(-1.49,.875,.76,.939,.901,.94),(-.836,.876,.84,1.318,1.039,.798),
          (-.421,.841,.826,1.421,1.063,.779),(.345,.852,.773,1.399,1.02,.741),
          (.982,.854,.718,.942,.844,.892),(1.118,.88,.721,.82,.781,.87)],
         [BLACK,STEEL,VISOR,STEEL,BLACK,BLACK],BLACK)
    def surface(top, color, shade):
        for (z,a,y),(z2,b,y2) in zip(top,top[1:]):
            face(color,(-a,y,z),(-b,y2,z2),(b,y2,z2),(a,y,z),shade=shade)
    roof=[(-.83,.708,1.331),(-.42,.669,1.437),(.347,.647,1.415)]
    surface(roof,BODY,6)
    screen=[(.347,.63,1.409),(.98,.756,.956),(1.102,.804,.837)]
    surface(screen,STEEL,3)
    face(GLASS,(-.624,1.419,.35),(.628,1.419,.35),(.721,.969,.967),(.427,1.128,.746),shade=4)
    face(SLATE,(-.604,1.42,.35),(.33,1.418,.35),(.024,.952,.982),(-.733,.966,.965),shade=4)
    surface([(-1.52,.76,.967),(-.838,.653,1.339)],SLATE,3)
    for j in range(4):
        z=-1.548+j*.154
        y=.983+j*.082
        w=.769-.018*j
        face(CARBON,(-w,y,z),(w,y,z),(w-.019,y+.047,z+.091),(-w+.019,y+.047,z+.091),shade=4)
        if not race:
            face(STEEL,(-w,y,z),(w,y,z),(w,y-.016,z),(-w,y-.016,z),shade=5)
    # Central intake, tail fascia, splitter and diffuser.
    block(-1.062,.097,-2.161,1.062,.211,-1.824,CARBON,STEEL)
    block(-.96,.283,-2.141,.96,.62,-2.021,CARBON,BLACK)
    block(-.962,.554,-2.162,.962,.825,-2.04,BLACK,STEEL)
    block(-.425,.678,-2.188,.425,.716,-2.159,TAIL)
    block(-.285,.295,-2.177,.285,.45,-2.114,SLATE,CARBON)
    block(-.186,.337,-2.189,.186,.413,-2.174,WHITE)
    for j in range(-4,5):
        x=.198*j
        block(x-.022,.045,-2.219,x+.022,.239,-1.92,SLATE,detail=True)
    block(-1.063,.084,1.927,1.063,.176,2.262,CARBON,STEEL)
    block(-.514,.204,1.996,.514,.383,2.187,BLACK)
    # Two racing stripes sweep over the exact sections of the hood and roof.
    hood=[(1.118,.15,.84),(1.68,.154,.731),(2.166,.164,.502)]
    for side in (-1,1):
        def strip(col,verts,shade=5,detail=False):
            face(col,*[(x*side,y,z) for x,y,z in verts],shade=shade,detail=detail)
        for section in (hood,roof):
            for (z,w,y),(z1,w1,y1) in zip(section,section[1:]):
                strip(IVORY,[(.031,y+.009,z),(.031,y1+.009,z1),(.179,y1+.009,z1),(.179,y+.009,z)],6)
                strip(CARBON,[(.2,y+.009,z),(.2,y1+.009,z1),(.238,y1+.009,z1),(.238,y+.009,z)],4,True)
        # Window pillars, side air intakes, sculpted door and side skirts.
        strip(BODY,[(.85,1.04,-.84),(.692,1.345,-.862),(.635,1.432,-.42),(.838,1.074,-.346)],5)
        strip(BODY,[(.638,1.42,.33),(.682,1.379,.415),(.896,.846,1.086),(.849,1.033,.308)],5)
        strip(BLACK,[(.863,1.022,-.41),(.672,1.379,-.338),(.698,1.35,.312),(.882,1,.269)],6)
        strip(GLASS,[(.859,1.064,-.31),(.696,1.345,-.275),(.707,1.334,-.154),(.848,1.116,-.09)],3)
        strip(CARBON,[(1.093,.242,-.686),(1.12,.646,-.767),(1.076,.572,.33),(1.073,.48,.08)],5)
        strip(IVORY,[(1.103,.281,-.69),(1.082,.403,.12),(1.089,.468,.565),(1.091,.324,.519)],5)
        block(side*.961,.073,-.851,side*1.167,.17,.862,CARBON,IVORY)
        block(side*.886,.808,.49,side*1.192,.895,.611,CARBON,BODY)
        strip(GLASS,[(1.037,.827,.481),(1.18,.833,.481),(1.164,.887,.481),(1.049,.879,.481)],6,True)
        # Three blade taillight, twin exhaust and brake cooling vents.
        for i in range(3):
            x=.402+i*.178
            strip(TAIL,[(x,.611,-2.193),(x+.124,.611,-2.193),(x+.168,.77,-2.193),(x+.044,.77,-2.193)],6)
        strip(STEEL,[(.465,.278,-2.167),(.813,.278,-2.167),(.873,.422,-2.167),(.532,.422,-2.167)],6)
        strip(BLACK,[(.518,.304,-2.176),(.78,.304,-2.176),(.824,.4,-2.176),(.562,.4,-2.176)],6)
        strip(BLACK,[(.556,.269,2.192),(.924,.235,2.192),(.914,.363,2.192),(.68,.392,2.192)],5)
        strip(LIGHT,[(.486,.431,2.202),(.941,.433,2.169),(1.07,.57,1.918),(.483,.548,2.084)],7)
        strip(GLASS,[(.493,.434,2.205),(.918,.435,2.178),(.884,.478,2.138),(.56,.477,2.158)],4,True)
        strip(BLACK,[(.548,.774,1.49),(.843,.752,1.612),(.743,.647,1.857),(.632,.666,1.816)],4)
        # Two slim end plates, cantilevered rear wing.
        strip(CARBON,[(.702,.831,-1.73),(.72,.867,-1.932),(.72,1.186,-2.16),(.702,1.212,-1.969)],4)
        block(.684*side,1.026,-2.086,.735*side,1.196,-1.906,SLATE)
        strip(BODY,[(1.172,1.133,-2.272),(1.172,1.078,-1.845),(1.172,1.251,-1.804),(1.172,1.282,-2.267)],5)
        tyre(side,-1.342,.446,.194,True)
        tyre(side,1.336,.423,.194,True)
    block(-1.166,1.118,-2.216,1.166,1.213,-1.857,CARBON,BODY)
    for side in (-1,1):
        for j in range(2):
            x=side*(.778+.141*j)
            face(IVORY,(x,1.228,-2.221),(x-.094*side,1.228,-1.852),
                 (x+.008*side,1.228,-1.852),(x+.107*side,1.228,-2.221),shade=7)
    block(-.314,1.129,-2.235,.314,1.173,-2.212,TAIL)


def single_seater():
    # Carbon tub, undertray and stepped rear diffuser.
    block(-.85,.105,-1.79,.85,.176,1.05,CARBON,SLATE)
    body([(-1.93,.74,.115,.29,.24,.84),(-1.32,.80,.13,.32,.28,.9),(.91,.68,.15,.24,.2,.9)], [SLATE,CARBON,SLATE,CARBON,SLATE,BLACK],BLACK)
    for x in [-.68,-.45,-.23,0,.23,.45,.68]:
        block(x-.018,.036,-1.976,x+.018,.25,-1.67,SLATE,detail=True)
    # Pointed spine and cockpit fairing.
    body([(-1.69,.27,.25,.58,.5,.5),(-.92,.33,.24,.88,.64,.56),(-.45,.39,.24,.91,.68,.6),
          (.47,.37,.22,.69,.58,.69),(1.45,.22,.2,.46,.35,.67),(2.19,.14,.19,.31,.27,.68)],
         [BODY,BODY,BODY,BODY,BODY,CARBON],BODY)
    for z1,z2,y1,y2,w1,w2 in [(-1.68,-.92,.592,.895,.067,.098),(-.92,-.46,.895,.927,.098,.105),
                                  (.48,1.45,.70,.47,.12,.086),(1.45,2.2,.47,.32,.086,.065)]:
        face(IVORY,(-w1,y1,z1),(-w2,y2,z2),(w2,y2,z2),(w1,y1,z1),shade=7)
    # Roll hoop, intake and canopy.
    body([(-1.12,.087,.72,.85,.81,.68),(-.56,.19,.75,1.26,1.16,.65),(-.45,.18,.75,1.26,1.14,.65)],
         [BODY,BODY,WHITE,BODY,BODY,BLACK],BODY)
    block(-.116,1.01,-.482,.116,1.168,-.437,BLACK)
    body([(-.49,.28,.52,.893,.81,.79),(-.26,.31,.55,.976,.82,.76),(.35,.31,.55,.872,.73,.78),(.75,.23,.49,.64,.6,.82)],
         [CARBON,STEEL,VISOR,STEEL,CARBON,BLACK],BLACK)
    # Helmet with dark wrap-around visor.
    body([(-.31,.155,.86,1.13,1.04,.7),(-.11,.21,.86,1.227,1.155,.68),(.153,.18,.88,1.174,1.058,.75),(.24,.13,.89,1.063,.99,.82)],
         [AMBER,YELLOW,LIGHT,YELLOW,AMBER,BLACK],AMBER)
    block(-.203,.982,.003,.203,1.081,.214,VISOR,GLASS)
    for side in (-1,1):
        def sidepoint(x,y,z): return (x*side,y,z)
        # Hollow side pods, cooling fins and racing stripes.
        rings=[]
        for z,x,w,h in [(-1.35,.27,.32,.424),(-.665,.285,.595,.585),(-.32,.33,.595,.69),(.56,.3,.57,.667),(.82,.3,.4,.52)]:
            p=[(x,.16),(x,h-.03),(x+.18*w,h+.028),(x+w*.77,h),(x+w,h-.128),(x+w,.175)]
            row=[sidepoint(a,b,z) for a,b in p]
            rings.append(row if side>0 else row[::-1])
        piece(rings,[CARBON,BODY,BODY,BODY,BODY,CARBON],BLACK)
        def panel(col,verts,shade=6,detail=False):
            face(col,*(sidepoint(x,y,z) for x,y,z in verts),shade=shade,detail=detail)
        panel(IVORY,[(.51,.717,-.318),(.852,.692,.29),(.846,.68,.51),(.433,.702,-.15)])
        panel(CARBON,[(.395,.59,-.663),(.598,.58,-.663),(.59,.697,-.36),(.46,.716,-.36)])
        for z in [-.6,-.51,-.42]:
            y=.599+(z+.66)*.33
            panel(STEEL,[(.405,y,z),(.609,y,z),(.609,y+.013,z+.036),(.414,y+.013,z+.036)],detail=True)
        panel(IVORY,[(.934,.215,-.23),(.905,.534,.345),(.897,.534,.547),(.93,.215,-.045)])
        block(.44*side,.207,-.81,.91*side,.33,.51,CARBON)
        # Suspension struts, mirrors.
        for z in [-1.41,1.35]:
            for dz in [-.31,.31]:
                panel(STEEL,[(.24,.454,z+dz),(.99,.447,z+.02),(.97,.387,z-.042),(.23,.365,z+dz)])
                panel(BLACK,[(.24,.189,z+dz),(.99,.355,z+.02),(.97,.32,z-.045),(.23,.139,z+dz)])
        panel(CARBON,[(.298,.685,.36),(.557,.85,.365),(.655,.824,.31),(.317,.65,.315)])
        block(.535*side,.805,.274,.754*side,.917,.44,BODY)
        block(.565*side,.821,.26,.738*side,.891,.276,GLASS,detail=True)
        # Nose wings and end plates.
        block(side*.12,.137,1.75,side*1.19,.226,2.17,BODY,WHITE)
        block(side*.31,.229,1.838,side*1.16,.315,1.96,BODY)
        block(side*1.136,.106,1.65,side*1.214,.364,2.21,CARBON,BODY)
        tyre(side,-1.393,.454,.277,True)
        tyre(side,1.312,.407,.217,True)
        # Rear wing stays and end plates.
        block(side*.389,.3,-1.78,side*.445,.999,-1.566,CARBON)
        panel(IVORY,[(1.095,.695,-1.46),(1.095,1.161,-1.755),(1.095,1.17,-2.073),(1.095,.693,-1.984)])
        panel(BODY,[(1.11,.77,-1.51),(1.11,1.157,-1.76),(1.11,1.163,-2.061),(1.11,.77,-1.98)])
        block(side*1.035,.72,-2.03,side*1.117,1.175,-1.94,BODY)
    # Two-element rear wing, tail lamp, chequered end stripes.
    block(-1.055,.78,-1.876,1.055,.873,-1.47,CARBON,BODY)
    block(-1.091,.957,-2.032,1.091,1.082,-1.56,CARBON,BODY)
    for s in (-1,1):
        for j in range(3):
            x=(.637+j*.139)*s
            face(IVORY,(x,1.092,-2.039),(x-.141*s,1.092,-1.557),(x-.049*s,1.092,-1.557),(x+.094*s,1.092,-2.039),shade=7)
        block(.629*s,.996,-2.043,1.045*s,1.076,-2.035,RED)
    block(-.113,1.09,-2.042,.113,1.096,-1.55,WHITE)
    block(-.62,.33,-1.825,.62,.603,-1.523,CARBON,STEEL)
    block(-.566,.408,-1.86,.566,.519,-1.825,TAIL)
    for s in (-1,1):
        block(.327*s,.255,-1.959,.546*s,.393,-1.854,STEEL)
        block(.361*s,.282,-1.972,.514*s,.365,-1.951,BLACK)
        for j in range(2):
            x=(.195+j*.167)*s
            block(x,.406,-1.865,x+.026*s,.521,-1.83,SLATE,detail=True)
    block(-.213,.297,-1.899,.213,.401,-1.723,STEEL)
    block(-.156,.306,-1.915,.156,.378,-1.892,BLACK)
    block(-.07,.531,-1.861,.07,.629,-1.829,TAIL)


if gt: grand_tourer()
else: single_seater()

# Exposed during a barrel roll. The channels flare out into a rear diffuser
# with a brighter metal skid plate below the centre of the chassis.
if not ghost:
    def floor_panel(col, x0, x1, z0, z1, h, tone, flare=0):
        face(col,(x0-flare,h,z0),(x1+flare,h,z0),(x1,h,z1),
             (x0,h,z1),shade=tone,cull=1)
    floor_panel(SLATE,-.69,.69,-1.87,.94,.090,4)
    floor_panel(ALLOY,-.117,.117,-1.75,1.21,.063,4,.043)
    floor_panel(BLACK,-.054,.054,-1.46,.73,.046,4)
    for side in (-1,1):
        def channel(col, a, b, z0, z1, h, tone):
            l,r=sorted((a*side,b*side))
            floor_panel(col,l,r,z0,z1,h,tone)
        channel(BODY,.602,.733,-1.8,.83,.073,5)
        channel(BLACK,.212,.546,-1.78,.704,.074,4)
        channel(STEEL,.352,.394,-2.03,-.66,.032,6)
        for i in range(3):
            z=.19-i*.28
            channel(STEEL,.241,.52,z,z+.118,.052,5)

# The translucent rival uses the same proportions. Preserve the outer
# silhouette while skipping internal panels and sub-pixel markings.
if ghost:
    points.clear()
    faces.clear()
    lookup.clear()
    body([(-1.86,.68,.14,.5,.38,.65),(-.55,.89,.13,.78,.61,.55),
          (.68,.75,.11,.58,.47,.5),(2.07,.14,.17,.29,.26,.68)],
          [CARBON,BODY,WHITE,BODY,CARBON,BLACK],STEEL)
    body([(-1.05,.2,.45,.91,.73,.65),(-.33,.32,.42,1.23,1,.52),(.48,.28,.4,.78,.72,.8)],
         [BODY,BODY,WHITE,BODY,BODY,CARBON],SLATE)
    if gt:
        body([(-2.11,1.12,.16,.87,.75,.74),(-.6,1.11,.14,1.424,.76,.64),
              (.4,1.11,.15,1.39,.85,.6),(2.18,1.05,.14,.52,.39,.8)],
             [BODY,BODY,SLATE,BODY,BODY,CARBON],STEEL)
        block(-1.16,1.12,-2.22,1.16,1.214,-1.86,CARBON,WHITE)
    else:
        block(-1.09,.78,-2.04,1.09,1.09,-1.52,CARBON,WHITE)
    block(-1.19,.14,1.75,1.19,.29,2.17,STEEL,WHITE)
    for side in (-1,1):
        tyre(side,-1.393,.454,.277,False)
        tyre(side,1.312,.407,.217,False)

def ink(code,s,night=0):
    rgb=bytes.fromhex(code)
    l=[.34,.50,.61,.77,.89,1,1.05,1.1][s]
    top=[0,0,0,0,0,0,.10,.22][s]
    r,g,b=[min(255,round((1-top)*c*l+top*255)) for c in rgb]
    if night:
        # Cool ambient, warm middle tones and a blue-white rim.
        amount=.45+.07*s
        r,g,b=[min(255,round(v*amount+extra)) for v,extra in
               zip((r,g,b),(4,5+s,15+2*s))]
    return (r>>3)<<11|(g>>2)<<5|(b>>3)

def chase_mesh(helper):
    # Keep the wheel ranges continuous so steering can still be done in 3D.
    mobile={i for begin,_,end,*_ in wheels for i in range(begin,end)}
    lines=[f"{len(points)} {len(faces)}"]
    lines.extend('%d %d %d'%p for p in points)
    for ids,_,cull in faces:
        indices=ids if len(ids)==4 else (*ids,ids[-1])
        moving=int(any(i in mobile for i in indices))
        lines.append('%d %d %d %d %d %d'%(*indices,cull,moving))
    command=[helper]+(['--chase'] if '--chase' in sys.argv else [])
    visible=subprocess.check_output(command,input='\n'.join(lines),text=True)
    faces[:]=[faces[int(i)] for i in visible.split()]
    used=sorted({i for ids,_,_ in faces for i in ids}|mobile)
    relabel={old:new for new,old in enumerate(used)}
    points[:]=[points[i] for i in used]
    faces[:]=[(tuple(relabel[i] for i in ids),mat,cull) for ids,mat,cull in faces]
    for k,(begin,hub,end,*pivot) in enumerate(wheels):
        first=relabel[begin]
        wheels[k]=(first,first+hub-begin,first+end-begin,*pivot)

def write_mesh():
    if '--visibility' in sys.argv: chase_mesh(sys.argv[sys.argv.index('--visibility')+1])
    name=('_gt' if gt else '')+('_ghost' if ghost else '_chase' if '--chase' in sys.argv else '_race' if race else '')
    out=['/* Generated by tools/car.py. */','static const ModelVertex shell'+name+'[]={']
    out.extend('{%d,%d,%d},'%p for p in points)
    out+=['};','static const Panel panels'+name+'[]={']
    for indices,material,cull in faces:
        if len(indices)==3: indices=(*indices,indices[2])
        out.append('{%d,%d,%d,%d,%d,%d},'%(*indices,material,cull))
    out+=['};']
    if not name:
        for label,colors in [('materials',[paints[0]]+palette[1:]),('paints',paints),('livery',accents)]:
            out.append('static const Ink %s[2][%d][8]={'%(label,len(colors)))
            for night in range(2):
                out.append('{')
                for c in colors:
                    out.append('{'+','.join(str(ink(c,s,night)) for s in range(8))+'},')
                out.append('},')
            out.append('};')
    if not ghost:
        assert len(wheels)==4
        out.append('static const Wheel tyres'+name+'[]={')
        out.extend('{%d,%d,%d,%d,%d,%d},'%p for p in wheels)
        out.append('};')
    Path('generated/car'+name+'.inc').write_text('\n'.join(out)+'\n')
    print(f'Car mesh {name}  {len(points)} vertices, {len(faces)} panels')

if __name__=='__main__': write_mesh()
