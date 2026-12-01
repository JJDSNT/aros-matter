# prep8.py DIR age: prep3's tree with proto/random-age; DIR W|N: prep4's L, the draw widened; N without its own lock
import sys,subprocess
d,v=sys.argv[1:]; K=d+'/su/workbench/network/stacks/AROSTCP/bsdsocket/'
def s(f,*ab):
    t=open(K+f).read()
    for a,b in ab:
        assert t.count(a)==1,(f,a,t.count(a)); t=t.replace(a,b)
    open(K+f,'w').write(t)
import os
if v=='age':
    subprocess.run([sys.executable,'prep3.py',d],check=True)
    t=open('/home/jaime/AROS-rndage/workbench/network/stacks/AROSTCP/bsdsocket/kern/kern_random.c').read()
    for a,b in (('#include <stdlib.h>\n','#include <stdlib.h>\n#include <aros/debug.h>\nstatic int fills;\n'),('            left = POOL;\n','            left = POOL; fills++;\n'),('        left -= n;\n','        left -= n;\n        bug("[KR] %d bytes of fill %d, %d left\\n", (int)n, fills, left);\n'),('        bzero(pool, POOL);\n        left = 0;','        bug("[KR] %d bytes too old, dropped\\n", left);\n        bzero(pool, POOL);\n        left = 0;')):
        assert t.count(a)==1,a; t=t.replace(a,b)
    open(K+'kern/kern_random.c','w').write(t)
    for f in ('kern/uipc_domain.c','protos/kern/kern_random_protos.h'):
        os.makedirs(os.path.dirname(K+f),exist_ok=True); open(K+f,'w').write(open('/home/jaime/AROS-rndage/workbench/network/stacks/AROSTCP/bsdsocket/'+f).read())
else:
    subprocess.run([sys.executable,'prep4.py',d,'L'],check=True)
    s('netinet/tcp_subr.c',('            kern_random(tcp_ts_key, 16);\n','            { volatile unsigned long spin; for(spin = 0; spin < 60000000; spin++) ; }\n            kern_random(tcp_ts_key, 16);\n'))
    if v=='N': s('netinet/tcp_subr.c',('        spl_t s = splnet();\n        if(!tcp_keys) {','        spl_t s = splnet();\n        splx(s);\n        {'),('            bug("[KEY] drawn at the first use\\n");\n        }\n        splx(s);','            bug("[KEY] drawn at the first use\\n");\n        }'))
