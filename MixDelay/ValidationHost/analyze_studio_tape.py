"""Compare the installed Studio Tape capture with baseline/current MixDelay (NumPy)."""
from pathlib import Path
import sys,json
import numpy as np
from analyze_plex import measure,read,wav,db
root=Path(sys.argv[1]);results={}
for name in ['reference','before','after']:
    folder=root/name;results[name]=measure(folder)
    (folder/'metrics.json').write_text(json.dumps(results[name],indent=2))
(root/'metrics.json').write_text(json.dumps(results,indent=2))
summary={'settings':{'style':'Studio Tape','rate':48000,'block':256,'mix':100,'saturation':0,'low_cut':0,'high_cut':0,'mode':'Normal'},'gain_error':{},'transients':{},'listening_gain_db':{}}
reference=results['reference']
for name in ['before','after']:
    errors=np.array([results[name][f'sine_{f}_{a}']['gain_db']-reference[f'sine_{f}_{a}']['gain_db'] for f in [100,250,1000,3000,6000] for a in [20,200,800]])
    offset=results[name]['sine_1000_20']['gain_db']-reference['sine_1000_20']['gain_db']
    summary['gain_error'][name]={'rms_db':float(np.sqrt(np.mean(errors**2))),'max_db':float(np.max(np.abs(errors))),'level_matched_rms_db':float(np.sqrt(np.mean((errors-offset)**2)))}
listen=root/'Listening';listen.mkdir(exist_ok=True)
ref=read(root/'reference','phrase_wet');ref_rms=np.sqrt(np.mean(ref**2))
wav(listen/'00_Dry.wav',read(root/'reference','phrase_dry'))
for index,name in enumerate(['reference','before','after'],1):
    phrase=read(root/name,'phrase_wet');gain=ref_rms/np.sqrt(np.mean(phrase**2));summary['listening_gain_db'][name]=float(db(gain))
    wav(listen/f'0{index}_Tape_{name}.wav',phrase*gain)
    attacks=read(root/name,'attack_a800');wav(listen/f'0{index+3}_Attacks_{name}.wav',attacks*gain)
    summary['transients'][name]={}
    for a in [20,200,800]:
        x=read(root/name,f'attack_a{a}');peak=np.max(abs(x));rms=np.sqrt(np.mean(x*x));summary['transients'][name][str(a)]={'peak':float(peak),'rms':float(rms),'crest_db':float(db(peak/rms))}
(listen/'LISTEN.txt').write_text('''Studio Tape — реальный EchoBoy Jr и MixDelay\n\n01 — установленный EchoBoy Jr, Studio Tape.\n02 — прежний Tape MixDelay (r5).\n03 — новая модель Tape.\n04/05/06 — те же варианты на коротких атаках.\n00 — исходная музыкальная фраза.\n\n48 кГц / 24 бит, только wet. Time 375 мс, Feedback 45% для фразы; атаки — Time 100 мс, Feedback 0.\nГромкость WAV для прослушивания выровнена по RMS музыкальной фразы. Коэффициенты указаны в summary.json. Измерения float32 и метрики получены без нормализации.\n''')
(root/'summary.json').write_text(json.dumps(summary,indent=2))
print(json.dumps(summary,indent=2))
