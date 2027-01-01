import sys,numpy as np
from PIL import Image
from scipy import ndimage as nd
def cut(path,out,box=(.10,.17,.975,.66),show=False):
    im=Image.open(path).convert('RGB'); W,H=im.size; im=im.crop((int(box[0]*W),int(box[1]*H),int(box[2]*W),int(box[3]*H)))
    x=np.asarray(im).astype(float); g=x.max(2); s=nd.gaussian_filter(g,1.2)
    bg=nd.gaussian_filter(nd.minimum_filter(s,41),40)
    hard=(s-bg)>26; tex=nd.gaussian_filter(np.abs(g-nd.gaussian_filter(g,3)),2.2)>2.1
    c=nd.gaussian_filter(x[...,2]-x[...,0],1.2)
    lum=nd.gaussian_filter(g,6); m=hard|(tex&((s-bg)>7))|((c>6)&(nd.maximum_filter(s,61)>70)&(s>11.5)); m=nd.binary_closing(m,iterations=7); m=nd.binary_opening(m,iterations=2)
    m[int(.80*m.shape[0]):,int(.74*m.shape[1]):]=0  # the card with the numbers
    l,n=nd.label(m); sz=nd.sum(m,l,range(1,n+1)); m=np.isin(l,[i+1 for i,v in enumerate(sz) if v>.03*max(sz)])
    f=nd.binary_fill_holes(m); h=f&~m; l,n=nd.label(h)          # keep true holes: large and plain black
    for i in range(1,n+1):
        q=l==i
        if q.sum()<900 or s[q].mean()-bg[q].mean()>9: m|=q
    a=nd.gaussian_filter(nd.binary_erosion(m,iterations=2).astype(float),1.1)
    y=np.clip((x/255)**.82*255*1.06,0,255)
    o=Image.fromarray(np.dstack([y,a*255]).clip(0,255).astype('uint8'),'RGBA'); o=o.crop(o.getchannel('A').point(lambda v:255*(v>60)).getbbox())
    small=o.getchannel('A').resize((o.width//4,o.height//4)); best=min(range(-16,17),key=lambda q:(lambda b:(b[3]-b[1]))(small.rotate(q/2,expand=True).point(lambda v:255*(v>90)).getbbox())+abs(q)*.05)
    o=o.rotate(best/2,expand=True,resample=Image.BICUBIC); o=o.crop(o.getchannel('A').point(lambda v:255*(v>60)).getbbox()); o.thumbnail((620,400),Image.LANCZOS); o.save(out,optimize=True); return o
if __name__=='__main__':
    o=cut(sys.argv[1],sys.argv[2]); S=Image.new('RGB',(1000,900))
    for i,c in enumerate([(56,62,38),(150,160,150)]): S.paste(c,(0,i*450,1000,i*450+450)); S.paste(o,(40,i*450+20),o)
    S.save('_w.png')
