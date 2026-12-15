import numpy as np
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import sys
out=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent/'textures'
out.mkdir(parents=True,exist_ok=True)
rng=np.random.default_rng(3419)
N=1024
y,x=np.indices((N,N),dtype=np.float32)
def noise(w,h=None):
 return np.asarray(Image.fromarray(rng.normal(size=(h or w,w)).astype('f')).resize((N,N),Image.Resampling.BICUBIC))
def img(v,col):
 return Image.fromarray(np.clip(v[:,:,None]*np.array(col),0,255).astype('uint8'))
def save(im,name):im.save(out/('T_'+name+'.png'))
def bolt(d,i,j,r=6):
 d.ellipse((i-r-1,j-r-1,i+r+1,j+r+2),fill='#bebbb0')
 d.ellipse((i-r-1,j-r-1,i+r+1,j+r+1),fill='#262622')
 d.ellipse((i-r+1,j-r+1,i+r-1,j+r-1),fill='#797770')
 d.line((i-3,j-2,i+3,j+2),fill='#333331',width=2)
stone=145+noise(6)*6+noise(23)*5+noise(71)*3+noise(220)*4+noise(1024)*7+noise(210,6)*2
stone-=np.maximum(0,noise(512)-1.4)*48
save(img(stone,[.94,.96,.97]),'Cement')
u=x%512;v=y%512
e=np.minimum.reduce([u,v,511-u,511-v])
stone+=np.where(u<2,-62,np.where(u<4,19,0))+np.where(v<2,-62,np.where(v<4,19,0))-15*np.exp(-e/9)
stone+=np.where((x//512+y//512)%2==0,3,-3)
r=np.hypot(abs(u-256)-182,abs(v-256)-180)
stone+=np.where(r<6,-94,np.where(r<8,-42,np.where(r<10,14,0)))-19*np.exp(-r/15)
save(img(stone,[1,.99,.96]),'Cast')
def grain():
 return noise(8,128)*8+noise(20,512)*9+noise(6,1024)*6+noise(16,12)*5+noise(1024)*5
wood=grain()
t=y+7*noise(5,6)+2*noise(11,13)
wood+=5*np.sin(t*.8)+3*np.sin(t*2)
for i,j in [(152,330),(730,381),(390,772),(522,148)]:
 r=np.hypot((x-i)*.28,y-j)
 wood+=np.exp(-r/18)*(36*np.sin(r*1.2)-45)
a=152+wood+np.floor(y/128)%3*6-15
g=y%128
a+=np.where(g<4,-85,np.where(g<7,25,0))-18*np.exp(-np.minimum(g,128-g)/9)
b=np.minimum(abs(x-y),abs(x+y-1023))*.707
a=np.where(b<43,164+np.roll(wood,220,axis=0)[((y-x)*.7).astype(int)%1024,((y+x)*.7).astype(int)%1024]-np.where(b>40,43,0),a-70*np.exp(-(b-43)/16))
edge=np.minimum.reduce([x,y,1023-x,1023-y])
a=np.where(edge<73,160+np.where((x<73)|(x>950),wood.T,wood)+np.where(edge<4,20,np.where(edge>69,-50,0)),a-70*np.exp(-(edge-73)/17))
im=img(a,[1,.76,.51]);d=ImageDraw.Draw(im)
for i in [33,990]:
 for j in [36,104,512,920,988]:bolt(d,i,j)
for i in [105,512,919]:
 for j in [36,988]:bolt(d,i,j)
save(im,'Timber')
metal=140+noise(12)*5+noise(18,1024)*4+noise(1024)*5
save(img(metal,[.94,.98,1]),'Steel')
def rim(d,box,w):
 i,j,k,l=box
 d.rectangle(box,outline='#272c2e',width=w)
 d.line((i+w,l-w,i+w,j+w,k-w,j+w),fill='#aaa99e',width=max(2,w//3))
for name in ['Gate','Plate']:
 im=img(metal,[.85,.89,.92] if name=='Gate' else [1.45,1.45,1.45])
 d=ImageDraw.Draw(im)
 rim(d,(4,4,1019,1019),14)
 if name=='Gate':
  for i in [0,512]:
   for j in [0,512]:rim(d,(i+55,j+56,i+456,j+455),10)
  d.rectangle((506,0,518,1024),fill='#202427')
  for i in range(-40,1100,62):
   d.polygon([(i,866),(i+28,866),(i+60,911),(i+32,911)],fill='#33322e')
  d.rectangle((370,425,655,600),fill='#2b3030')
  d.text((512,512),'B-03',font=ImageFont.truetype('arialbd.ttf',92),anchor='mm',fill='#ded5bc')
 else:
  for j in range(100,940,42):
   for i in range(80,960,84):
    d.line((i,j,i+36,j+12),fill='#878787',width=8)
    d.line((i,j+4,i+36,j+16),fill='#eeeeee',width=4)
  for j in (338,675):d.rectangle((0,j,1024,j+6),fill='#303030')
 for i in (31,993):
  for j in (31,300,726,993):bolt(d,i,j,10)
 save(im,name)
im=Image.new('RGB',(1024,512),'#128979');d=ImageDraw.Draw(im)
for j in range(512):d.line((0,j,1024,j),fill=(15,158-j//9,136-j//11))
for i in range(12):d.arc((410+i*16,-160,1380+i*16,880),130,300,fill='#45b9a0',width=3)
d.rectangle((0,56,1024,151),fill='#122023')
d.rounded_rectangle((95,245,281,385),radius=22,fill='#f0c46a',outline='#77571a',width=6)
for i in [152,224]:d.line((i,246,i,384),fill='#806027',width=5)
for j in [290,340]:
 for i in [96,224]:d.line((i,j,i+56,j),fill='#806027',width=5)
d.text((345,248),'ACCESS',font=ImageFont.truetype('arialbd.ttf',78),fill='#edfff6')
d.text((350,345),'SECURITY    /    03',font=ImageFont.truetype('arialbd.ttf',32),fill='#b5f9d9')
save(im,'Access')
