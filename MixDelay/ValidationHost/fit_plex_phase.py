"""Fit a low-cost, unity-magnitude allpass phase model from measured Plex echoes."""
from pathlib import Path
import numpy as np,json,sys
root=Path(__file__).resolve().parents[1]/'validation/repeats-2026-11-15';sr=48000
channel=1 if len(sys.argv)>1 and sys.argv[1]=="right" else 0
f=np.r_[np.geomspace(150,1500,60),np.linspace(1550,10500,160)];w=2*np.pi*f/sr;z=np.exp(-1j*w)
def gd_file(ver):
 x=np.fromfile(root/'plex'/ver/'repeat_impulse_a2_fb60.f32',dtype='<f4').reshape(-1,2)[:,channel].astype(float)[5280:9600]
 h=np.fft.rfft(x,32768);hz=np.fft.rfftfreq(32768,1/sr);gd=-np.gradient(np.unwrap(np.angle(h)),2*np.pi*hz)*1000-15
 return np.array([np.median(gd[abs(hz-q)<max(12,q*.02)]) for q in f])
target=gd_file('reference')-gd_file('before')+1.1-.17
weights=np.where(f>8500,.4,1.)
def ap_gd(fc,q):
 a=np.sin(2*np.pi*fc/sr)/(2*q);c=np.cos(2*np.pi*fc/sr);b0=(1-a)/(1+a);b1=-2*c/(1+a);b2=1.;a1=b1;a2=b0
 B=b0+b1*z+b2*z*z;A=1+a1*z+a2*z*z
 return -np.imag((-1j*b1*z-2j*b2*z*z)/B-(-1j*a1*z-2j*a2*z*z)/A)*1000/sr
best=None;rng=np.random.default_rng(73)
for attempt in range(4):
 fc=np.array([180,2300,3600,5000,6600,8300,10300.])*np.exp(rng.normal(0,.1,7));q=np.full(7,.8);columns=np.array([2*ap_gd(a,b) for a,b in zip(fc,q)])
 def loss(total):
  d=np.clip(np.sum((target-total)*weights)/weights.sum(),0,1.4);return np.mean(weights*(total+d-target)**2),d
 for scale in [1,.5,.2,.1,.04]:
  for repeat in range(80):
   changed=False
   for k in range(7):
    others=columns.sum(axis=0)-columns[k]
    for field in [0,1]:
     current=fc[k] if field==0 else q[k];step=(fc[k]*.12 if field==0 else .15)*scale;value=loss(columns.sum(axis=0))[0]
     for direction in [-1,1]:
      trial=np.clip(current+direction*step,80 if field==0 else .4,14500 if field==0 else 5)
      col=2*ap_gd(trial if field==0 else fc[k],q[k] if field==0 else trial);score=loss(others+col)[0]
      if score+1.e-12<value:
       value=score;choice=(trial,col)
     if value+1.e-12<loss(columns.sum(axis=0))[0]:
      if field==0:fc[k]=choice[0]
      else:q[k]=choice[0]
      columns[k]=choice[1];others=columns.sum(axis=0)-columns[k];changed=True
   if not changed:break
 score,delay=loss(columns.sum(axis=0));candidate={'frequencies':fc.tolist(),'q':q.tolist(),'fixed_delay_ms':float(delay),'rms_group_delay_ms':float(np.sqrt(score))}
 if best is None or score<best[0]:best=(score,candidate)
print(json.dumps(best[1],indent=2));(root/('phase-fit-right.json' if channel else 'phase-fit.json')).write_text(json.dumps(best[1],indent=2))
