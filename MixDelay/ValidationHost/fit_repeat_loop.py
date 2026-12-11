from pathlib import Path
import numpy as np,json
root=Path(__file__).resolve().parents[1]/'validation/repeats-2026-11-15'
x=np.fromfile(root/'plex/reference/repeat_impulse_a2_fb60.f32',dtype='<f4').reshape(-1,2)[:,0].astype(float);hz=np.fft.rfftfreq(16384,1/48000)
def h(n):return abs(np.fft.rfft(x[6000*n-720:6000*n+3600],16384))
f=np.r_[np.geomspace(150,1500,50),np.linspace(1550,11000,150)];z=np.exp(-2j*np.pi*f/48000)
target=(20*np.log10(np.maximum(h(7),1e-20)/np.maximum(h(1),1e-20))-6*20*np.log10(.6))/6
target=np.array([np.median(target[abs(hz-q)<max(15,q*.02)]) for q in f]);weights=np.where(f>9000,.3,1.)
def model(p):
 fc,sf,sg,g=p;k=np.tan(np.pi*fc/48000);a1=(k-1)/(k+1);b=k/(k+1);H=b*(1+z)/(1+a1*z)
 w=2*np.pi*sf/48000;c=np.cos(w);sn=np.sin(w);A=10**(sg/40);t=np.sqrt(2*A)*sn
 b0=A*((A+1)+(A-1)*c+t);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-t)
 a0=(A+1)-(A-1)*c+t;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-t
 H*= (b0+b1*z+b2*z*z)/(a0+a1*z+a2*z*z)
 frac=(48000*.00017855419)%1
 coeff=np.array([-frac*(frac-1)*(frac-2)/6,(frac+1)*(frac-1)*(frac-2)/2,-(frac+1)*frac*(frac-2)/2,(frac+1)*frac*(frac-1)/6])
 interpolation=sum(coeff[k]*z**k for k in range(4))
 return 20*np.log10(abs(H*interpolation))+g
p=np.array([7100,2200,.55,-.35]);steps=[600,500,.3,.1];bounds=[(4000,12000),(500,5000),(-2,3),(-2,0)]
def loss(p):return np.mean(weights*(model(p)-target)**2)
for scale in [1,.5,.2,.1,.05,.02]:
 for repeat in range(100):
  changed=False
  for k in range(4):
   value=loss(p)
   for sign in [-1,1]:
    q=p.copy();q[k]=np.clip(q[k]+sign*steps[k]*scale,*bounds[k]);v=loss(q)
    if v<value-1e-12:value=v;choice=q
   if value<loss(p)-1e-12:p=choice;changed=True
  if not changed:break
result={'lp_hz':p[0],'shelf_hz':p[1],'shelf_db':p[2],'gain_db':p[3],'gain':10**(p[3]/20),'rms_db':float(np.sqrt(loss(p)))}
print(json.dumps(result,indent=2));(root/'loop-fit.json').write_text(json.dumps(result,indent=2))
for q in [1000,3000,6000,10000]:i=np.argmin(abs(f-q));print(q,model(p)[i],target[i])
