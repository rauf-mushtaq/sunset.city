# The paintings on the walls of the rooms you walk into: photographs of twelve real ones, given to everyone (CC0) by the Art Institute of Chicago, in one sheet
# of four by three. Prints how wide each is for its height (ASPECT in src/fittings.js).
#   python3 tools/rooms/paintings.py assets/rooms/paintings.webp
import json,urllib.request,io,sys
from PIL import Image
UA={'User-Agent':'asset-fetch/1.0'}
IDS=[14620,64957,16487,16568,25865,80607,20684,28560,64818,16571,100829,111436]
def get(u): return urllib.request.urlopen(urllib.request.Request(u,headers=UA),timeout=60).read()
A=Image.new('RGB',(2048,1536)); asp=[]
for k,i in enumerate(IDS):
    d=json.loads(get(f'https://api.artic.edu/api/v1/artworks/{i}?fields=id,title,image_id,artist_title,date_display,is_public_domain'))['data']; assert d['is_public_domain']
    im=None
    for sz in ('843,','600,','400,'):
        try: im=Image.open(io.BytesIO(get(f"https://www.artic.edu/iiif/2/{d['image_id']}/full/{sz}/0/default.jpg"))).convert('RGB'); break
        except Exception as e: print(sz,e)
    if im is None: continue
    w,h=im.size; m=int(min(w,h)*.012); im=im.crop((m,m,w-m,h-m)); asp.append(round(im.size[0]/im.size[1],3)); A.paste(im.resize((512,512),Image.LANCZOS),(k%4*512,k//4*512)); print(k,d['title'],'|',d['artist_title'],'|',d['date_display'],w,h,flush=True)
A.save(sys.argv[1],quality=84,method=6); print(asp)
