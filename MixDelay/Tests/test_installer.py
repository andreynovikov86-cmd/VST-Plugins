"""Exercise the installer only in a temporary sandbox using synthetic signed bundles."""
from pathlib import Path
import hashlib,os,plistlib,shutil,subprocess,tempfile
scripts=Path(__file__).resolve().parents[1]/'scripts'
def run(*args,**kw):return subprocess.run(args,check=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,**kw)
def manifest(package):
 entries=[]
 for f in sorted((package/'Plugins').rglob('*')):
  if f.is_file():entries.append(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+str(f.relative_to(package)))
 (package/'PluginChecksums.sha256').write_text('\n'.join(entries)+'\n')
def tree(folder):return {str(f.relative_to(folder)):hashlib.sha256(f.read_bytes()).hexdigest() for f in folder.rglob('*') if f.is_file()}
with tempfile.TemporaryDirectory(prefix='mixdelay-installer-') as name:
 root=Path(name);package=root/'trusted release';package.mkdir();destination=root/'user plugins';destination.mkdir()
 c=root/'fixture.c';c.write_text('int main(void) { return 0; }\n');exe=root/'MixDelay';run('clang',str(c),'-o',str(exe))
 for bundle in ['MixDelay.vst3','MixDelay.component']:
  p=package/'Plugins'/bundle;(p/'Contents/MacOS').mkdir(parents=True);(p/'Contents/Resources').mkdir()
  shutil.copy2(exe,p/'Contents/MacOS/MixDelay');(p/'Contents/Resources/content.txt').write_text('new trusted version')
  (p/'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleIdentifier':'test.mixdelay.'+bundle.split('.')[-1],'CFBundleExecutable':'MixDelay','CFBundlePackageType':'BNDL','CFBundleVersion':'1'}))
  run('/usr/bin/codesign','--force','--sign','-',str(p))
  run('/usr/bin/xattr','-w','com.apple.quarantine','0083;00000000;MixDelayTest;',str(p))
  run('/usr/bin/xattr','-w','com.apple.quarantine','0083;00000000;MixDelayTest;',str(p/'Contents/MacOS/MixDelay'))
 for script in ['Install.command','Install-MixDelay.command']:shutil.copy2(scripts/script,package/script)
 manifest(package)
 env=dict(os.environ,MIXDELAY_INSTALL_ROOT=str(destination))
 def install(script='Install.command',success=True):
  p=subprocess.run(['/bin/bash',str(package/script)],env=env,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  assert (p.returncode==0)==success,p.stdout
  return p.stdout
 def old_bundles():
  for fmt,bundle in [('VST3','MixDelay.vst3'),('Components','MixDelay.component')]:
   p=destination/fmt/bundle
   if p.exists():shutil.rmtree(p)
   shutil.copytree(package/'Plugins'/bundle,p);(p/'stale.txt').write_text('old version')
 old_bundles();preset=root/'Presets/user.mixdelaypreset';preset.parent.mkdir();preset.write_text('user data')
 install()
 for fmt,bundle in [('VST3','MixDelay.vst3'),('Components','MixDelay.component')]:
  target=destination/fmt/bundle;assert not (target/'stale.txt').exists()
  run('/usr/bin/codesign','--verify','--deep','--strict',str(target))
  for path in [target,target/'Contents/MacOS/MixDelay']:
   assert 'com.apple.quarantine' not in run('/usr/bin/xattr',str(path)).stdout.decode()
  assert 'com.apple.quarantine' in run('/usr/bin/xattr',str(package/'Plugins'/bundle)).stdout.decode()
 assert preset.read_text()=='user data'
 print('PASS replacement removes stale files; staged copies lose quarantine; sources and presets stay intact')
 install('Install-MixDelay.command')
 for bundle in ['MixDelay.vst3','MixDelay.component']:run('/usr/bin/xattr','-r','-d','com.apple.quarantine',str(package/'Plugins'/bundle))
 install();print('PASS reinstall, compatibility launcher and already unquarantined sources')
 baseline=tree(destination);checks=package/'PluginChecksums.sha256';good=checks.read_text();checks.write_text('0'*64+good[64:]);install(success=False);assert tree(destination)==baseline;checks.write_text(good)
 checks.rename(package/'missing-checksums');install(success=False);assert tree(destination)==baseline;(package/'missing-checksums').rename(checks)
 print('PASS corrupt and missing checksums reject installation before replacement')
 old_bundles();baseline=tree(destination);locked=destination/'Components';locked.chmod(0o555)
 try:
  install(success=False);assert tree(destination)==baseline,'failed second replacement must restore the first format'
 finally:locked.chmod(0o755)
 assert not list(destination.glob('.mixdelay-install.*'))
 print('PASS rollback restores previous VST3/AU after a second-format failure')
print('PASS installer sandbox checks; real plugin folders untouched')
