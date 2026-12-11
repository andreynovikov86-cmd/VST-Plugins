"""Per-repeat spectra/transients for 1/16 at 120 BPM; NumPy, no normalization."""
from pathlib import Path
import sys,json
import numpy as np
RATE=48000;T=.125;FREQUENCIES=[100,250,500,1000,2000,3000,4000,6000,8000,10000,12000,15000]
def read(folder,name):return np.fromfile(folder/(name+'.f32'),dtype='<f4').reshape(-1,2).astype(float)
def db(x):return 20*np.log10(np.maximum(abs(x),1e-30))
def analyze(folder):
 result={};hz=np.fft.rfftfreq(16384,1/RATE)
 for a in [2,20,80]:
  for feedback in [0,20,40,60,85]:
   file=folder/f'repeat_impulse_a{a}_fb{feedback}.f32'
   if not file.exists():continue
   x=read(folder,file.stem);records=[]
   for n in range(1,13):
    start=round((n*T-.015)*RATE);segment=x[start:start+round(.09*RATE),0];power=np.sum(segment**2)
    spectrum=abs(np.fft.rfft(segment,16384))/(a*.01)
    gains=[float(db(np.mean(spectrum[abs(hz-f)<max(15,f*.025)]))) for f in FREQUENCIES]
    peak=int(np.argmax(abs(segment)));records.append({'repeat':n,'gain_db':dict(zip(map(str,FREQUENCIES),gains)),'energy_db':float(db(np.sqrt(power)/(a*.01))),'peak_ms':(start+peak)/RATE*1000,'sharpness_db':float(db(max(abs(segment))/max(np.sqrt(power),1e-30)))})
   result[f'impulse_{a}_{feedback}']=records
 for feedback in [0,60,85]:
  file=folder/f'attack_fb{feedback}.f32'
  if not file.exists():continue
  x=read(folder,file.stem);records=[]
  for n in range(1,13):
   start=round((n*T-.015)*RATE);segment=x[start:start+round(.09*RATE),0];spectrum=abs(np.fft.rfft(segment,16384))**2;power=np.sum(segment**2);p=max(abs(segment))
   records.append({'repeat':n,'peak':float(p),'energy':float(power),'crest_db':float(db(p/max(np.sqrt(np.mean(segment**2)),1e-30))),'hf_to_mid_db':float(10*np.log10(max(spectrum[(hz>3000)&(hz<12000)].sum(),1e-30)/max(spectrum[(hz>250)&(hz<3000)].sum(),1e-30)))})
  result[f'attack_{feedback}']=records
 file=folder/'repeat_wow.f32'
 if file.exists():
  x=read(folder,file.stem)[RATE*2:RATE*13,0];n=len(x);X=np.fft.fft(x);X[1:n//2]*=2;X[n//2+1:]=0
  phase=np.unwrap(np.angle(np.fft.ifft(X)));residual=(phase-2*np.pi*1000*np.arange(n)/RATE)[RATE:-RATE];delay=-(residual-residual.mean())/(2*np.pi*1000)*1000
  result['wow']={'std_ms':float(delay.std()),'p2p_ms':float(np.ptp(delay))}
 return result
if __name__=='__main__':
 root=Path(sys.argv[1]);all_results={}
 for style in ['plex','tape']:
  all_results[style]={}
  for version in ['reference','before','after']:
   folder=root/style/version
   if not folder.exists():continue
   m=analyze(folder);all_results[style][version]=m;(folder/'repeat-metrics.json').write_text(json.dumps(m,indent=2))
   print(style,version)
   if 'impulse_20_60' in m:
    for r in m['impulse_20_60'][:8]:print(r['repeat'],*[round(r['gain_db'][str(f)]-r['gain_db']['1000'],2) for f in [3000,6000,10000]],'sharp',round(r['sharpness_db'],2),'peak',round(r['peak_ms'],3))
   if 'attack_60' in m:print('attacks',[(round(r['crest_db'],2),round(r['hf_to_mid_db'],2)) for r in m['attack_60'][:6]])
   if 'wow' in m:print('wow',m['wow'])
 (root/'repeat-metrics.json').write_text(json.dumps(all_results,indent=2))
