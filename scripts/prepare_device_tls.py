"""Generate private DJ-28 TLS identity locally and a compact trusted-CA bundle.

No OS trust store changes. The device identity is never committed. Public roots
come from the pinned certifi package; the binary format matches Arduino 2.0.17.
"""
from pathlib import Path
import hashlib, re, ssl, struct, subprocess
import certifi
ROOT=Path(__file__).resolve().parents[1]
secret=ROOT/'secrets';secret.mkdir(mode=0o700,exist_ok=True);secret.chmod(0o700)
key=secret/'deskjockey-device-key.pem';cert=secret/'deskjockey-device-cert.pem'
if not key.exists():
 subprocess.run(['openssl','req','-x509','-newkey','ec','-pkeyopt','ec_paramgen_curve:prime256v1','-nodes','-days','730','-subj','/CN=deskjockey.local/O=DeskJockey DJ-28','-addext','subjectAltName=DNS:deskjockey.local,IP:192.168.4.1','-keyout',str(key),'-out',str(cert)],check=True,capture_output=True)
key.chmod(0o600);cert.chmod(0o600)
def tlv(data,pos):
 start=pos;tag=data[pos];pos+=1;n=data[pos];pos+=1
 if n&128:
  size=n&127;assert 0<size<=4;n=int.from_bytes(data[pos:pos+size],'big');pos+=size
 end=pos+n;assert end<=len(data)
 return tag,start,pos,end
roots=[]
provider_roots=[]
provider_names=(b'GTS Root R4',b'ISRG Root X1',b'ISRG Root X2')
for pem in re.findall(r'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',Path(certifi.where()).read_text(),re.S):
 der=ssl.PEM_cert_to_DER_cert(pem);_,_,body,_=tlv(der,0);_,_,start,end=tlv(der,body)
 children=[];pos=start
 while pos<end:
  tag,a,b,c=tlv(der,pos);children.append((tag,der[a:c]));pos=c
 subject=5 if children[0][0]==0xa0 else 4
 roots.append((children[subject][1],children[subject+1][1]))
 if any(name in children[subject][1] for name in provider_names):
  provider_roots.append(pem+'\n')
roots.sort(key=lambda pair:pair[0])
bundle=struct.pack('>H',len(roots))+b''.join(struct.pack('>HH',len(name),len(pub))+name+pub for name,pub in roots)
public=ROOT/'firmware/include/net/trusted_roots.h'
public.write_text('// Public trust anchors, generated from certifi '+certifi.__version__+'.\n#pragma once\n#include <stdint.h>\nstatic const uint8_t DJ_TRUSTED_ROOTS[] PROGMEM = {\n'+','.join(str(v) for v in bundle)+'\n};\n')
if len(provider_roots)!=3:raise SystemExit('Provider trust roots changed; explicit review required')
(ROOT/'firmware/include/net/provider_roots.h').write_text(
 '// Public GTS Root R4 / ISRG Root X1 / ISRG Root X2 from certifi '+certifi.__version__+'.\n'
 '// Full certificates use the standard mbedTLS chain builder, including cross-signed chains.\n'
 '#pragma once\nstatic const char DJ_PROVIDER_CA_PEM[] PROGMEM = R"PEM('+''.join(provider_roots)+')PEM";\n')
private=ROOT/'firmware/include/device_secrets.local.h'
fingerprint=hashlib.sha256(ssl.PEM_cert_to_DER_cert(cert.read_text())).hexdigest().upper()
private.write_text('#pragma once\nstatic const char DJ_WEB_CERT[] PROGMEM = R"CERT('+cert.read_text()+')CERT";\nstatic const char DJ_WEB_KEY[] PROGMEM = R"KEY('+key.read_text()+')KEY";\nstatic const char DJ_WEB_FINGERPRINT[] = "'+fingerprint+'";\n')
private.chmod(0o600)
print('DeskJockey: local TLS identity ready; '+str(len(roots))+' public roots, '+str(len(bundle))+' bytes. No OS trust changes.')
print('Device certificate SHA256: '+fingerprint)

# Independent from TLS certificate renewal. Keep this key across firmware updates.
import secrets
session_key = secret / "deskjockey-session.key"
if not session_key.exists():
    with session_key.open("xb") as f:
        session_key.chmod(0o600)
        f.write(secrets.token_bytes(32))
material = session_key.read_bytes()
if len(material) != 32:
    raise SystemExit("Invalid session key length")
with private.open("a") as f:
    f.write("static const uint8_t DJ_SESSION_KEY[32] = {" +
            ",".join(str(byte) for byte in material) + "};\n")
