"""Read DeskJockey technical status and calibration events; no simulated touch."""
import argparse
import json
from datetime import datetime, timezone
from pathlib import Path
import time
import re
import serial
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--port',required=True)
p.add_argument('--duration',type=float,default=90)
p.add_argument('--output',type=Path)
p.add_argument('--stop-file',type=Path)
p.add_argument('--tls-errors',action='store_true',help='Keep only component and numeric TLS error codes, never raw log text')
p.add_argument('--begin-login',action='store_true',help='Once WiFi and clock are ready, initiate official device login over physical USB; no codes logged')
p.add_argument('--test-transport',action='store_true',help='Once ready, issue one unauthenticated HTTPS usage probe; no account values read')
a=p.parse_args()
port=serial.Serial(port=None,baudrate=115200,timeout=.2)
port.dtr=False
port.rts=False
port.port=a.port
port.open()
record={'started_at_utc':datetime.now(timezone.utc).isoformat(),'status':[],'render':[],'network':[],'events':[]}
start=time.monotonic()
next_poll=start+1
login_sent=False
transport_sent=False
try:
    while time.monotonic()-start<a.duration:
        if a.stop_file and a.stop_file.exists():break
        now=time.monotonic()
        if now>=next_poll:
            port.write(b's')
            next_poll=now+5
        line=port.readline().decode('utf-8',errors='replace').strip()
        if line.startswith(('DJ_DIAG ', 'DJ_NET ', 'DJ_RENDER ')):
            try:
                status = json.loads(line.partition(' ')[2])
            except json.JSONDecodeError:
                # USB startup and concurrent task output may truncate a line.
                # Omit the incomplete sample and never log arbitrary raw data.
                continue
        if line.startswith('DJ_DIAG '):
            item=status
            record['status'].append(item)
            print(line,flush=True)
        elif line.startswith('DJ_NET '):
            item=status
            record['network'].append(item)
            print(line,flush=True)
            if a.begin_login and not login_sent and item.get('wifi') and item.get('clock'):
                port.write(b'l')
                login_sent=True
            elif a.test_transport and not transport_sent and item.get('wifi') and item.get('clock'):
                port.write(b't')
                transport_sent=True
        elif line.startswith('DJ_RENDER '):
            record['render'].append(status)
            print(line,flush=True)
        elif line.startswith(('DeskJockey','Guru Meditation','Backtrace:','rst:',
                              '***ERROR***','assert failed:','abort() was called',
                              'Stack smashing protect failure!', 'Debug exception reason:')):
            record['events'].append(line)
            print(line,flush=True)
        elif a.tls_errors and line.startswith(('E (','W (')):
            match=re.search(r'\) (esp-tls-mbedtls|esp-tls|esp_https_server|httpd_txrx|httpd_sess|httpd|task_wdt):',line)
            if match:
                codes=re.findall(r'-?0x[0-9a-fA-F]+',line)
                item={'component':match.group(1),'codes':codes,
                      'allocation_error':'alloc' in line.lower() or any(c.lower()=='-0x7f00' for c in codes),
                      'handshake_error':'handshake' in line.lower()}
                if match.group(1)=='task_wdt':
                    item['message']=line.partition(':')[2].strip()
                record['events'].append(item)
                print('DeskJockey TLS diagnostic '+json.dumps(item),flush=True)
        if a.output:
            a.output.write_text(json.dumps(record,indent=2)+'\n')
finally:
    port.close()
