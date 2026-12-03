#!/usr/bin/env python3
"""Validate streamed/chunked downloads and reject partial HTTP 200 bodies."""
import http.server,json,subprocess,tempfile,threading
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
body=bytes(range(256))*513
class Handler(http.server.BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def do_GET(self):
  self.send_response(200)
  if self.path=='/chunked':self.send_header('Transfer-Encoding','chunked')
  elif self.path=='/truncated':self.send_header('Content-Length',str(len(body)+500))
  elif self.path=='/oversize':self.send_header('Content-Length',str(21*1024*1024))
  elif self.path!='/eof':self.send_header('Content-Length',str(len(body)))
  self.end_headers()
  try:
   if self.path=='/chunked':
    for off in range(0,len(body),701):
     part=body[off:off+701];self.wfile.write(f'{len(part):x}\r\n'.encode()+part+b'\r\n')
    self.wfile.write(b'0\r\n\r\n')
   elif self.path!='/oversize':self.wfile.write(body)
  except (BrokenPipeError,ConnectionResetError):pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
threading.Thread(target=server.serve_forever,daemon=True).start();results={}
try:
 with tempfile.TemporaryDirectory(prefix='desk-http-') as d:
  for case in ['length','chunked','eof','truncated','oversize']:
   target=Path(d)/case
   p=subprocess.run([str(ROOT/'brick/build/host/http-client'),f'http://127.0.0.1:{server.server_port}/{case}',str(target)],capture_output=True,text=True,timeout=10)
   if case in ['truncated','oversize']:assert p.returncode!=0 and not target.exists(),case
   else:assert p.returncode==0 and target.read_bytes()==body,(case,p.stdout,p.stderr)
   results[case]='passed'
finally:server.shutdown()
print(json.dumps(results,indent=2))
