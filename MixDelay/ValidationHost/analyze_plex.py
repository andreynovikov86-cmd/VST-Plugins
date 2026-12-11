"""Analyze captured stereo float32; requires NumPy only. No normalization of measurements."""
from pathlib import Path
import sys, json, wave
import numpy as np
RATE=48000
FREQUENCIES=[40,60,100,150,250,500,1000,2000,3000,4000,6000,8000,10000,15000]
def read(folder,name):return np.fromfile(folder/(name+'.f32'),dtype='<f4').reshape(-1,2).astype(float)
def db(x):return 20*np.log10(np.maximum(np.abs(x),1e-15))
def psd(x,n=8192):
 a=x[:len(x)//n*n].reshape(-1,n);return np.mean(np.abs(np.fft.rfft(a*np.hanning(n)))**2,axis=0)
def measure(folder):
 result={}
 assert np.max(np.abs(read(folder,"impulse_a20_fb0")))>.001, "Silent/invalid wet reference"
 freq=np.fft.rfftfreq(8192,1/RATE)
 for level in [1,20,200,600]:
  src=read(folder,'noise_input_a'+str(level))[RATE:RATE*5,0]
  out=read(folder,'noise_a'+str(level))[RATE:RATE*5,0]
  a,b=psd(src),psd(out)
  result['noise_'+str(level)]={str(f):round(float(10*np.log10(b[(freq>f*.92)&(freq<f*1.08)].sum()/a[(freq>f*.92)&(freq<f*1.08)].sum())),3) for f in FREQUENCIES}
 for f in [100,250,1000,3000,6000]:
  for level in [20,200,800]:
   x=read(folder,f'sine_f{f}_a{level}')[RATE*2:RATE*5,0]
   # Integrate modulated carrier/harmonics inside +/- 4% bands.
   spectrum=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2;hz=np.fft.rfftfreq(len(x),1/RATE)
   powers=[spectrum[(hz>f*h*.96)&(hz<f*h*1.04)].sum() for h in range(1,min(10,23000//f)+1)]
   result[f'sine_{f}_{level}']={'gain_db':round(float(db(np.sqrt(2*np.mean(x*x))/(level*.001))),3),'thd_db':round(float(10*np.log10(max(sum(powers[1:]),1e-30)/powers[0])),3),'h2_db':round(float(10*np.log10(max(powers[1],1e-30)/powers[0])),3)}
 for time in [100,375,1000]:
  x=read(folder,f'wow_t{time}')[RATE*2:RATE*13,0]
  n=len(x);X=np.fft.fft(x);X[1:n//2]*=2;X[n//2+1:]=0
  phase=np.unwrap(np.angle(np.fft.ifft(X)));t=np.arange(n)/RATE
  residual=phase-2*np.pi*1000*t
  # Discard analytic transform edges; remove DC offset but keep wow/drift.
  residual=residual[RATE:-RATE];delay=-(residual-residual.mean())/(2*np.pi*1000)*1000
  result['wow_'+str(time)]={'delay_std_ms':round(float(delay.std()),5),'delay_p2p_ms':round(float(np.ptp(delay)),5),'stereo_difference_rms':float(np.sqrt(np.mean((read(folder,f'wow_t{time}')[:,0]-read(folder,f'wow_t{time}')[:,1])**2)))}
 for amplitude in [2,20,80]:
  for feedback in [0,50,80]:
   x=read(folder,f'impulse_a{amplitude}_fb{feedback}')[:,0]
   peaks=[];energies=[]
   for repeat in range(1,9):
    start=int((repeat*.1-.035)*RATE);stop=int((repeat*.1+.035)*RATE);seg=x[start:stop]
    peaks.append(round(float((np.argmax(np.abs(seg))+start)/RATE*1000),3));energies.append(round(float(db(np.sqrt(np.sum(seg**2))/(amplitude*.01))),3))
   result[f'impulse_{amplitude}_{feedback}']={'peak_ms':peaks,'energy_db':energies,'tail_rms':float(np.sqrt(np.mean(x[-RATE:]**2)))}
 return result
def wav(path,x):
 # 24-bit PCM with the same gain in all comparison files.
 a=np.clip(np.rint(x*8388607),-8388608,8388607).astype('<i4').ravel().view(np.uint8).reshape(-1,4)[:,:3].copy()
 with wave.open(str(path),'wb') as w:w.setnchannels(2);w.setsampwidth(3);w.setframerate(RATE);w.writeframes(a.tobytes())
def main():
 ROOT=Path(sys.argv[1])
 all_results={}
 for name in ['reference','before','after']:
  folder=ROOT/name
  if not folder.exists():continue
  result=measure(folder);all_results[name]=result
  (folder/'metrics.json').write_text(json.dumps(result,indent=2))
  wav(ROOT/(name+'_wet.wav'),read(folder,'phrase_wet'))
  if name=='reference':wav(ROOT/'00_dry.wav',read(folder,'phrase_dry'))
  print(name,'noise a20',result['noise_20'])
  print(name,'1000Hz',*[result[f'sine_1000_{level}'] for level in [20,200,800]])
  print(name,'wow',*[result[f'wow_{time}'] for time in [100,375,1000]])
  print(name,'impulse',result['impulse_20_50'])
 (ROOT/'metrics.json').write_text(json.dumps(all_results,indent=2))

if __name__=="__main__":main()
