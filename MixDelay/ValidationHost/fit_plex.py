"""Fit a small IIR magnitude model to the captured low-level impulse (NumPy only)."""
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'validation/plex-2026-11-15'
x=np.fromfile(root/'reference/impulse_a2_fb0.f32',dtype='<f4').reshape(-1,2)[:,0].astype(float)
f=np.geomspace(22,18000,420);z=np.exp(-2j*np.pi*f/48000)
H=np.fft.rfft(x)/.02;target=np.interp(f,np.fft.rfftfreq(len(x),1/48000),20*np.log10(np.maximum(abs(H),1e-20)))
def coeff(kind,fc,q,gain=0):
 w=2*np.pi*fc/48000;c=np.cos(w);sn=np.sin(w);a=sn/(2*q);A=10**(gain/40)
 if kind=='hp':b=[(1+c)/2,-1-c,(1+c)/2];den=[1+a,-2*c,1-a]
 if kind=='lp':b=[(1-c)/2,1-c,(1-c)/2];den=[1+a,-2*c,1-a]
 if kind=='peak':b=[1+a*A,-2*c,1-a*A];den=[1+a/A,-2*c,1-a/A]
 if kind=='shelf':
  a=sn/2*np.sqrt(2);t=2*np.sqrt(A)*a
  b=[A*((A+1)+(A-1)*c+t),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-t)]
  den=[(A+1)-(A-1)*c+t,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-t]
 return np.array(b)/den[0],np.array(den)/den[0]
def response(p):
 hp,hq,sf,sg,pf,pg,pq,l1,q1,l2,q2=p
 out=np.ones(len(f),complex)
 for kind,fc,q,g in [('hp',hp,hq,0),('shelf',sf,1,sg),('peak',pf,pq,pg),('lp',l1,q1,0),('lp',l2,q2,0)]:
  b,a=coeff(kind,fc,q,g);out*=(b[0]+b[1]*z+b[2]*z*z)/(1+a[1]*z+a[2]*z*z)
 return 20*np.log10(np.maximum(abs(out),1e-15))
p=np.array([30,.5,280,2.6,1000,-.8,1.5,5200,.55,6000,1.1])
bounds=[(15,80),(.4,1),(100,800),(-1,6),(600,1600),(-4,0),(.5,4),(3500,8000),(.4,2),(3500,8000),(.4,2)]
steps=np.array([5,.1,70,.5,150,.4,.3,400,.15,400,.15])
def loss(p):return np.mean((response(p)-target)**2)
for scale in [1,.5,.25,.1,.05,.02]:
 for repeat in range(80):
  changed=False
  for i in range(len(p)):
   best=loss(p);value=p[i]
   for direction in [-1,1]:
    test=p.copy();test[i]=np.clip(value+direction*steps[i]*scale,*bounds[i]);v=loss(test)
    if v<best:best=v;new=test[i];changed=True
   if best<loss(p):p[i]=new
  if not changed:break
print('parameters',p,'rms dB',np.sqrt(loss(p)))
for args in [('hp',p[0],p[1],0),('shelf',p[2],1,p[3]),('peak',p[4],p[6],p[5]),('lp',p[7],p[8],0),('lp',p[9],p[10],0)]:print(args,coeff(*args))
for frequency in [100,250,1000,3000,6000,10000,15000]:i=np.argmin(abs(f-frequency));print(frequency,response(p)[i],target[i])
np.savez(root/'linear-fit.npz',parameters=p,frequency=f,target=target,model=response(p))
