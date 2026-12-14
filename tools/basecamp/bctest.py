import ctypes as c,json,sys,os,tempfile
m=c.CDLL(os.path.abspath(sys.argv[1]))
m.logos_module_dispatch.restype=c.c_void_p
m.logos_module_dispatch.argtypes=[c.c_char_p,c.c_char_p]
m.logos_module_string_free.argtypes=[c.c_void_p]
def dispatch(method,*args):
 p=m.logos_module_dispatch(method.encode(),json.dumps(args).encode())
 assert p,method
 raw=c.string_at(p)
 m.logos_module_string_free(p)
 out=json.loads(raw)
 if isinstance(out,str):out=json.loads(out)
 return out
def call(method,*args):
 out=dispatch(method,*args)
 assert out.get('ok'),out
 return out
with tempfile.TemporaryDirectory() as tmp:
 m.logos_module_set_context(os.path.abspath(sys.argv[1]).encode(),b'test',tmp.encode())
 if '--solo' in sys.argv:
  for duel in ['host','join','local']:
   assert dispatch('newGame',json.dumps({'practice':True,'duel':duel}))['ok'] is False
 for mode in ([''] if '--solo' in sys.argv else ['','local']):
  opt={'practice':True,'setup':{'weather':1,'teamSize':4,'env':2}}
  if mode:opt['duel']=mode
  info=call('newGame',json.dumps(opt))
  gid=info['gameId']
  assert info['claimable'] is False
  request={'auth_type':'gk-play','domain':'logos-test','action_hex':'00'*32,'args':{'gameId':gid}}
  denied=dispatch('produce_auth',json.dumps(request))
  assert 'error' in denied and 'payload_hex' not in denied
  assert call('level',gid)['heightmap']
  f=call('frame',gid,'{}')
  assert len(f['pigeons'])==8 and f['stats']['weather']==1
  print(mode or 'AI',f['tick'],len(f['pigeons']),flush=True)
  call('abandon',gid)
