"""Vector race insignia rasterized for the calculator's two menu states."""
from pathlib import Path
from PIL import Image, ImageDraw

# Seven-sided C and a swept T share the same rake as the in-game panels.
C=[(22,14),(54,14),(50,25),(29,25),(25,29),(20,42),(40,42),(36,53),(16,53),(7,44),(16,20)]
T=[(57,14),(87,14),(83,25),(73,25),(63,53),(49,53),(59,25),(53,25)]
stroke=[(45,28),(51,28),(42,53),(39,53)]
def icon(selected):
    scale=5
    bg='#0a1730'
    paper='#ff562c' if selected else '#ffffff'
    im=Image.new('RGB',(92*scale,64*scale),paper)
    draw=ImageDraw.Draw(im)
    draw.rounded_rectangle((2*scale,2*scale,90*scale-1,62*scale-1),radius=8*scale,fill=bg)
    def poly(pts,c):
        draw.polygon([(int(x*scale),int(y*scale)) for x,y in pts],fill=c)
    for x in range(5,80,12):
        for y in [5,56]:
            for off in [0,1]:
                a=x+off*5
                b=y+off*2
                poly([(a+2,b),(a+7,b),(a+6,b+2),(a+1,b+2)],'#325371')
    for p,c in [(C,'#fffef8'),(T,'#ff572f' if not selected else '#ffd23f'),(stroke,'#58f5d3')]:
        poly(p,c)
    im.resize((92,64),Image.Resampling.LANCZOS).save('generated/'+('selected' if selected else 'unselected')+'.png')

if __name__=='__main__':
    Path('generated').mkdir(exist_ok=True)
    icon(False)
    icon(True)
