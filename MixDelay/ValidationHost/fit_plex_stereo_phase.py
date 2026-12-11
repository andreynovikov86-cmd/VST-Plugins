"""Fit R/L complex phase directly; group delay alone leaves phase-wrap ambiguity."""
from pathlib import Path
import json,numpy as np
r=Path(__file__).resolve().parents[1]/'validation/repeats-2026-11-15';sr=48000
x=np.fromfile(r/'plex/reference/repeat_impulse_a2_fb60.f32',dtype='<f4').reshape(-1,2).astype(float)[5280:9600]
H=np.fft.rfft(x,32768,axis=0);hz=np.fft.rfftfreq(32768,1/sr);f=np.r_[np.geomspace(150,1500,60),np.linspace(1550,10000,180)];z=np.exp(-2j*np.pi*f/sr)
h0=np.interp(f,hz,H[:,0].real)+1j*np.interp(f,hz,H[:,0].imag);h1=np.interp(f,hz,H[:,1].real)+1j*np.interp(f,hz,H[:,1].imag);target=h1/h0;target/=abs(target)
weights=np.sqrt(abs(h0*h1));weights/=weights.mean();left=json.loads((r/'phase-fit.json').read_text())
def section(fc,q):
 w=2*np.pi*fc/sr;a=np.sin(w)/(2*q);a1=-2*np.cos(w)/(1+a);a2=(1-a)/(1+a);return ((a2+a1*z+z*z)/(1+a1*z+a2*z*z))**2
base=np.prod([section(fc,q) for fc,q in zip(left['frequencies'],left['q'])],axis=0)
def score(product,d):return np.mean(weights*(1-np.real(product/base*np.exp(-2j*np.pi*f*d/1000)*np.conj(target))))
best=None;rng=np.random.default_rng(52)
seeds=[([102,2373,5362,7445,9482,3671,9619],[.43,1.92,5,5,5,4.25,5],.209),([100,2400,4500,8500,16000,19000,21200],[.5,1.5,2,.7,.7,.7,.7],0),([185,2300,3600,5000,6600,18000,21000],[.45,2.3,3,5,5,.7,.7],0),([120,2000,4000,7000,15000,19000,21000],[.5,2,3,3,.7,.7,.7],0)]
for fc,q,d in seeds:
 fc=np.array(fc,float);q=np.array(q,float);cols=np.array([section(a,b) for a,b in zip(fc,q)])
 for scale in [1,.5,.2,.1,.04]:
  for repeat in range(90):
   changed=False
   for k in range(7):
    for which in [0,1]:
     product=cols.prod(axis=0);others=product/cols[k];current=fc[k] if which==0 else q[k];step=(fc[k]*.14 if which==0 else .25)*scale;loss=score(product,d);choice=None
     for direction in [-1,1]:
      trial=np.clip(current+direction*step,80 if which==0 else .4,21500 if which==0 else 12);col=section(trial if which==0 else fc[k],q[k] if which==0 else trial);v=score(others*col,d)
      if v<loss-1e-10:loss=v;choice=(trial,col)
     if choice:
      if which==0:fc[k]=choice[0]
      else:q[k]=choice[0]
      cols[k]=choice[1];changed=True
   product=cols.prod(axis=0);loss=score(product,d)
   for direction in [-1,1]:
    trial=np.clip(d+direction*.04*scale,-.3,1);value=score(product,trial)
    if value<loss-1e-10:loss=value;nextd=trial
   if loss<score(product,d)-1e-10:d=nextd;changed=True
   if not changed:break
 loss=score(cols.prod(axis=0),d)
 candidate={'frequencies':fc.tolist(),'q':q.tolist(),'delay_delta_ms':float(d),'complex_phase_loss':float(loss)}
 if best is None or loss<best[0]:best=(loss,candidate)
print(json.dumps(best[1],indent=2));(r/'stereo-phase-fit.json').write_text(json.dumps(best[1],indent=2))
