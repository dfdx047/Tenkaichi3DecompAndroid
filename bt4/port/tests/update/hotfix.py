"""Offline release and client checks. Run from repository root with Python 3.10+."""
import ctypes as c
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch
from zipfile import ZipFile
sys.path.insert(0, str(Path('port/tools').resolve()))
import hotfix
import update_key

source = Path('port/src/gs/net_update.c').read_text()
def section(start, end):
    i = source.index(start)
    return source[i:source.index(end, i)]

# Exercise the production JSON parser and selector with local, signed fixtures.
code = r'''
#include "update_hotfix.h"
#include <stdlib.h>
#include <strings.h>
#define SDL_strlcpy(d,s,n) snprintf(d,n,"%s",s)
#define SDL_strtoll strtoll
#define SDL_strcasecmp strcasecmp
#define SDL_free free
#define SIG_MAX 4096
#define ASSET "BT4decomp-linux-x64.zip"
const char *PORT_VERSION;
struct {const char *root;} sU;
int UpdCrypto_Check(const uint8_t*,const uint8_t*,const uint8_t*,size_t);
static int http_get(const char *url,int json,const char *path,char **out,size_t *n,size_t max){
    size_t len=strlen(url);
    if(!len || len>max)return 0;
    *out=strdup(url);
    if(n)*n=len;
    return 1;
}
''' + section('typedef struct {\n    char url[1024]', 'static struct {') + section(
    'static const char *js_ws', '/* ---- the folder') + section(
    '#define HF_ZIP', '/* ---- the check') + r'''
int choose(const char *json,const char *current,const char *tag,const uint8_t *key,const char *root){
    Asset zip = {.size=900000000}, sig;
    PORT_VERSION=current;
    sU.root=root;
    char *plan=select_hotfix(json,tag,key,&zip,&sig);
    if(!plan)return 0;
    free(plan);
    return zip.size==123 && strlen(zip.sha)==64;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    d = Path(tmp)
    (d/'probe.c').write_text(code)
    subprocess.run(['gcc','-O2','-shared','-fPIC','-Iport/src/gs',str(d/'probe.c'),
                    *['port/src/gs/update_'+s+'.c' for s in ('sign','crypto','monocypher')],
                    *os.environ.get('HOTFIX_TEST_SDL','-lSDL3').split(),'-o',str(d/'test.so')],check=True)
    choose = c.CDLL(str(d/'test.so')).choose
    choose.argtypes = [c.c_char_p]*5
    base, target = 'v0.1.40.0-R5.1', 'v0.1.40.0-R5.3'
    seed=os.urandom(32)
    key=update_key.public_key(seed)
    for platform in hotfix.PLATFORMS:
        full=d/f'BT4decomp-{platform}.zip'
        exe='BT4decomp.exe' if platform=='windows-x64' else 'BT4decomp'
        with ZipFile(full,'w') as z:
            for rel in (exe,exe+'.mem','BT4decomp.dat','BT4_VERSION.txt','modern_renders/x','tbo/a'):
                z.writestr('BT4decomp/'+rel,rel.encode())
            z.extractall(d)
        hotfix.build(full,base,target)
        with ZipFile(str(full)+'.hotfix.zip') as z:
            assert len(z.namelist())==4 and 'BT4decomp/'+exe in z.namelist()
    name='BT4decomp-linux-x64.zip'
    plan=(d/(name+'.plan')).read_bytes()
    proof=update_key.sign(seed,plan).hex()
    def run(current, to=target, body=plan, signature=proof, digest=''):
        assets=[dict(name=name+ext,size=size,browser_download_url=value,digest=digest)
                for ext,size,value in [('.plan',len(body),body.decode()),('.plan.sig',128,signature),
                                       ('.hotfix.zip',123,'zip'),('.hotfix.zip.sig',128,'sig')]]
        return choose(json.dumps(dict(assets=assets)).encode(), current.encode(), to.encode(),
                      key, (str(d/'BT4decomp')+'/').encode())
    assert run(base) and run('0.1.40.0-R5.2')
    for v in ['dev','0.1.40.0-R4.7','0.1.40.0-R5','0.1.40.0-R5.3','0.1.40.0-R5.10']:
        assert not run(v)
    assert not run(base,to='v0.1.40.0-R5.4')
    assert not run(base,body=plan+b'x')
    assert not run(base,signature='bad')
    assert not run(base,digest='sha256:'+'0'*64)
    other=plan.replace(b'linux-x64',b'windows-x64')
    assert not run(base,body=other,signature=update_key.sign(seed,other).hex())
    newer=plan.replace(b'R5.1 ',b'R5.2 ')
    assert not run(base,body=newer,signature=update_key.sign(seed,newer).hex())
    assert run('0.1.40.0-R5.2',body=newer,signature=update_key.sign(seed,newer).hex())
    resource=d/'BT4decomp/tbo/a'
    resource.write_bytes(b'changed')
    assert not run(base)
    resource.unlink()
    assert not run(base)
    latest={'tag_name':target,'assets':[]}
    with patch.object(subprocess,'check_output',side_effect=lambda *a:json.dumps(latest)), \
         patch.object(update_key,'header_key',return_value=key):
        assert hotfix.latest_base('repo','v0.1.40.0-R6.1')==target
        win='BT4decomp-windows-x64.zip.plan'
        previous=(d/win).read_bytes()
        latest['assets']=[dict(id=1,name=win),dict(id=2,name=win+'.sig')]
        with patch.object(hotfix,'gh',side_effect=[previous,update_key.sign(seed,previous).hex().encode()]):
            assert hotfix.latest_base('repo','v0.1.40.0-R5.4')==base
    print('Hotfix checks passed')
