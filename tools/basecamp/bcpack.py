from pathlib import Path
import json,tempfile,subprocess,tarfile,shutil
base=Path('.build/bc')
lgx=next(Path('/nix/store').glob('4b8gig*/bin/lgx'))
import sys
solo='--solo' in sys.argv
variant='darwin-arm64' if solo or '--release' in sys.argv else 'darwin-arm64-dev'
out=Path('Basecamp-Beta') if '--release' in sys.argv else Path('Basecamp-Solo' if solo else 'Basecamp-dev')
out.mkdir(exist_ok=True)
for src in ['core','ui']:
 with tempfile.TemporaryDirectory() as td:
  d=Path(td)
  src=Path(src)
  m=json.loads((src/'metadata.json').read_text())
  if solo:
   m['description']='Single-player pigeon battles against the computer.' if src.name=='ui' else 'Single-player GameKit rules and replay verification for Coo d’État.'
   if src.name=='core':
    m['dependencies'][0]['version']='>=0.3.3'
  metadata=json.dumps(m)
  m.pop('nix')
  m.update(manifestVersion='0.6.0',author='',main={},hashes={},icon='')
  files=d/'files'
  files.mkdir()
  dest=out/(m['name']+'.lgx')
  options=['--icon',str(src/'icon.png')]
  if src.name=='core':
   main='coo_d_etat_core_plugin.dylib'
   shutil.copy2((base/'solo' if solo else base/'beta' if '--release' in sys.argv else base)/main,files/main)
   options+=['--main',main]
   lidl=d/'assets/lidl'
   lidl.mkdir(parents=True)
   shutil.copy2(base/'coo_d_etat_core.lidl',lidl)
   for n in ['delivery_module','rln_module']:
    shutil.copy2(next(Path('/nix/store').glob('jhpl*/share/logos/'+n+'.lidl')),lidl)
  else:
   options+=['--view',m['view']]
   for folder in ['qml']:
    shutil.copytree(src/folder,files/folder,ignore=shutil.ignore_patterns('*.bak','.DS_Store','GameShell.qml'))
   (files/'qml/qmldir').write_text('module com.logos.module.coo_d_etat\n')
   for f in ['metadata.json','icon.png']:shutil.copy2(src/f,files/f)
   if solo:
    (files/'metadata.json').write_text(metadata)
    setup=files/'qml/MatchSetup.qml'
    text=setup.read_text().replace('bool soloBuild:false','bool soloBuild:true')
    assert 'bool soloBuild:true' in text
    setup.write_text(text)
  (d/'manifest.json').write_text(json.dumps(m))
  with tarfile.open(dest,'w:gz',format=tarfile.USTAR_FORMAT) as t:
   for name in ['manifest.json','assets']:
    if (d/name).exists():t.add(d/name,arcname=name)
  subprocess.run([lgx,'add',dest,'--variant',variant,'--files',files,*options,'-y'],check=True)
  subprocess.run([lgx,'verify',dest],check=True)
