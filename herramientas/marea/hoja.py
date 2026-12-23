import sys
from PIL import Image, ImageDraw
out,cols,w=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); ns=sys.argv[4:]
F='C:/dev/skzg-pruebas/marea/fotos/'
ims=[Image.open(F+n+'.png').convert('RGB') for n in ns]
ims=[i.resize((w,int(i.height*w/i.width)),Image.LANCZOS) for i in ims]
rows=[ims[i:i+cols] for i in range(0,len(ims),cols)]
H=sum(max(i.height for i in r)+6 for r in rows); s=Image.new('RGB',(cols*(w+6),H),(60,60,60)); y=0; k=0
for r in rows:
    x=0
    for i in r: s.paste(i,(x,y)); ImageDraw.Draw(s).text((x+4,y+i.height-14),ns[k],fill=(255,255,0)); k+=1; x+=w+6
    y+=max(i.height for i in r)+6
s.save(F+out+'.png')
