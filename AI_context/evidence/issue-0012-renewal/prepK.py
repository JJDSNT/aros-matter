# prepK.py DIR [cookies]: proto/tcp-keys' code on the base; the keys are drawn anew when the public port "REKEY" asks
# (its ln_Pri: 1 the ISN's, cookies' and buckets', 2 the timestamps', 3 both), in tcp_conn_hash(), at splnet()
import sys,subprocess,os
d=sys.argv[1]
subprocess.run([sys.executable,'prep4.py',d,'L'],check=True)
K=d+'/su/workbench/network/stacks/AROSTCP/bsdsocket/'
def s(f,*ab):
    t=open(K+f).read()
    for a,b in ab:
        assert t.count(a)==1,(f,a,t.count(a)); t=t.replace(a,b)
    open(K+f,'w').write(t)
s('netinet/tcp_subr.c',('    if(!tcp_keys) {\n        spl_t s = splnet();','''    if(tcp_keys) {
        struct Node *rk; int m = 0;
        Forbid(); rk = (struct Node *)FindPort("REKEY"); if(rk) { m = rk->ln_Pri; rk->ln_Pri = 0; } Permit();
        if(m & 1) kern_random(tcp_secret_key, sizeof(tcp_secret_key));
        if(m & 2) kern_random(tcp_ts_key, 16);
        if(m) bug("[KEY] drawn anew: %d\\n", m);
    }
    if(!tcp_keys) {
        spl_t s = splnet();'''))
t=open(K+'netinet/tcp_subr.c').read(); i=t.index('#include <net/netcore_map.h>'); t=t[:i]+'#include <proto/exec.h>\n'+t[i:]; open(K+'netinet/tcp_subr.c','w').write(t)
if 'cookies' in sys.argv:
    t=open(K+'netinet/tcp_syncache.c').read(); assert t.count('int tcp_syncookiesonly = 0;')==1; open(K+'netinet/tcp_syncache.c','w').write(t.replace('int tcp_syncookiesonly = 0;','int tcp_syncookiesonly = 1;'))
