#!/usr/bin/env python3
import configparser,json,os,pathlib,shutil,sys,socketserver,http.server
args=sys.argv[1:]
with open(os.environ['RR_ARGV_LOG'],'a') as f:f.write(json.dumps(args)+'\n')
if os.environ.get('RR_FAIL'):
 print('provider-url?password=DO_NOT_LEAK_THIS',file=sys.stderr);sys.exit(9)
config=configparser.ConfigParser();config.read(args[args.index('--config')+1])
def path(text):
 if text.startswith('vault:'):return pathlib.Path(config['vault']['remote'])/text[6:]
 return pathlib.Path(text)
if 'rcd' in args:
 socket=args[args.index('--rc-addr')+1].removeprefix('unix://') if hasattr(str,'removeprefix') else args[args.index('--rc-addr')+1][7:]
 class Handler(http.server.BaseHTTPRequestHandler):
  def log_message(self,*a):pass
  def do_POST(self):
   body=json.loads(self.rfile.read(int(self.headers.get('Content-Length','0'))));method=self.path.lstrip('/');reply={}
   if method=='config/listremotes':reply={'remotes':config.sections()}
   elif method=='config/get':reply=dict(config[body['name']])
   elif method=='operations/stat':reply={'jobid':1}
   elif method=='job/status':reply={'finished':True,'success':True,'output':{}}
   elif method=='config/delete':
    config.remove_section(body['name'])
    with open(args[args.index('--config')+1],'w') as f:config.write(f)
   elif method=='operations/deletefile':
    target=path(body['fs']+body['remote'])
    if target.exists():target.unlink()
    else:reply={'error':'object not found'}
   self.send_response(500 if 'error' in reply else 200);self.send_header('Content-Type','application/json');self.end_headers();self.wfile.write(json.dumps(reply).encode())
 with socketserver.UnixStreamServer(socket,Handler) as server:server.serve_forever()
 sys.exit(0)
if 'listremotes' in args:print('vault:');sys.exit(0)
if 'lsjson' in args:
 base=path(args[-1]);print(json.dumps([{'Path':str(p.relative_to(base)),'Size':p.stat().st_size,'ModTime':'2026-10-28T20:00:00Z'} for p in base.rglob('manifest.xml')]));sys.exit(0)
if 'cat' in args:
 data=path(args[-1]).read_bytes();sys.stdout.buffer.write(data[:int(args[args.index('--count')+1])]);sys.exit(0)
assert 'copyto' in args and '--' in args
source,dest=map(path,args[-2:]);dest.parent.mkdir(parents=True,exist_ok=True)
if '--immutable' in args and dest.exists():
 if dest.read_bytes()!=source.read_bytes():sys.exit(5)
else:shutil.copyfile(source,dest)
