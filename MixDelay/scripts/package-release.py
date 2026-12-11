from pathlib import Path
import hashlib,shutil,subprocess,os,zipfile,json
root=Path(os.environ['GITHUB_WORKSPACE']);project=root/'MixDelay';tmp=Path(os.environ['RUNNER_TEMP']);revision=(project/'REVISION').read_text().strip();version='0.1.2'
full=tmp/f'MixDelay-{version}-Soft-Studio-{revision}-macOS-arm64';lite=tmp/f'MixDelay-{version}-{revision}-Plugins-macOS-arm64'
for dest in [full,lite]:dest.mkdir();(dest/'Plugins').mkdir()
for kind,name in [('VST3','MixDelay.vst3'),('AU','MixDelay.component')]:
 src=project/'build/MixDelay_artefacts/Release'/kind/name
 for dest in [full,lite]:
  subprocess.run(['ditto',str(src),str(dest/'Plugins'/name)],check=True);subprocess.run(['codesign','--verify','--deep','--strict',str(dest/'Plugins'/name)],check=True)
subprocess.run(['ditto',str(project/'build/MixDelay_artefacts/Release/Standalone/MixDelay.app'),str(full/'MixDelay.app')],check=True)
for dest in [full,lite]:
 for name in ['README.md','README_RU.md','LICENSE.txt']:shutil.copy2(project/name,dest/name)
 for installer in ['Install.command','Install-MixDelay.command']:shutil.copy2(project/'scripts'/installer,dest/installer)
 shutil.copy2(project/'third_party/JUCE-LICENSE.md',dest/'JUCE-LICENSE.md')
source=full/'Source/MixDelay';source.mkdir(parents=True)
for name in ['Source','Tests','ValidationHost','cmake','scripts','docs','third_party']:
 shutil.copytree(project/name,source/name,ignore=shutil.ignore_patterns('JUCE','__pycache__'))
for name in ['CMakeLists.txt','REVISION','README.md','README_RU.md','LICENSE.txt','.gitignore']:shutil.copy2(project/name,source/name)
# The pinned, hash-verified JUCE tarball above is included for a complete offline build.
assert (source/'third_party/JUCE.tar.gz').is_file()
for folder in [full,lite]:
 plugin_files=sorted(f for f in (folder/'Plugins').rglob('*') if f.is_file())
 (folder/'PluginChecksums.sha256').write_text(''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+str(f.relative_to(folder))+'\n' for f in plugin_files))
 manifest={str(f.relative_to(folder)):hashlib.sha256(f.read_bytes()).hexdigest() for f in folder.rglob('*') if f.is_file()}
 (folder/'SHA256.json').write_text(json.dumps(manifest,indent=2))
 archive=tmp/(folder.name+'.zip')
 with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for f in sorted(folder.rglob('*')):z.write(f,f.relative_to(tmp))
 with zipfile.ZipFile(archive) as z:
  assert z.testzip() is None
  for name,want in manifest.items():assert hashlib.sha256(z.read(folder.name+'/'+name)).hexdigest()==want
  assert z.getinfo(folder.name+'/Install.command').external_attr>>16&0o111
  assert z.getinfo(folder.name+'/Install-MixDelay.command').external_attr>>16&0o111
  assert z.read(folder.name+'/PluginChecksums.sha256')
 Path(str(archive)+'.sha256').write_text(hashlib.sha256(archive.read_bytes()).hexdigest()+'  '+archive.name+'\n')
 print(archive)
