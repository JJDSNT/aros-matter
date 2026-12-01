import sys,os,subprocess
d=sys.argv[1]; W='/home/jaime/AROS-entropy'; R='review/entropy-seeded'
for s in('su','sw','bu','bw'): os.makedirs(d+'/'+s)
def put(f,t):
    p=d+'/su/'+f; os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'w').write(t)
for f in subprocess.run(['git','-C',W,'diff','--name-only','upstream/master',R],capture_output=True,text=True).stdout.split():
    put(f,subprocess.run(['git','-C',W,'show',R+':'+f],capture_output=True,text=True).stdout)
def s(f,*ab):
    p=d+'/su/'+f; t=open(p).read() if os.path.exists(p) else open('/home/jaime/AROS-b61/'+f).read()
    for a,b in ab:
        assert t.count(a)==1,(f,a,t.count(a)); t=t.replace(a,b)
    put(f,t)
H='arch/all-unix/entropy/entropy_hw.c'
# the source is late: it brings nothing until somebody makes the port "ENTGO"
s(H,('    HostLib_Lock();\n    r = get','    { APTR go; Forbid(); go = FindPort("ENTGO"); Permit(); if (go == NULL && EntropyBase->eb_HWGather != NULL) return 0; }\n    HostLib_Lock();\n    r = get'))
s('rom/entropy/getentropy.c',('#include "entropy_intern.h"\n','#include <aros/debug.h>\n#include "entropy_intern.h"\n'),('    ReleaseSemaphore(&EntropyBase->eb_Lock);\n','    bug("[ENT] GetEntropy %d for %s, seeded %d\\n", (int)length, FindTask(NULL)->tc_Node.ln_Name, EntropyBase->eb_Seeded);\n    ReleaseSemaphore(&EntropyBase->eb_Lock);\n'))
K='workbench/network/stacks/AROSTCP/bsdsocket/'
s(K+'kern/kern_random.c',('#include <stdlib.h>\n','#include <stdlib.h>\n#include <aros/debug.h>\nstatic int fills;\n'),('            left = POOL;\n','            left = POOL; fills++;\n'),('        left -= n;\n','        left -= n;\n        bug("[KR] %d bytes of fill %d, %d left\\n", (int)n, fills, left);\n'))
T=K+'netinet/tcp_subr.c'
s(T,('    kern_random(tcp_secret_key, sizeof(tcp_secret_key));\n','    bug("[KEY] tcp_init: keys drawn\\n");\n    kern_random(tcp_secret_key, sizeof(tcp_secret_key));\n'),('tcp_new_isn(struct inpcb *inp)\n{\n','tcp_new_isn(struct inpcb *inp)\n{\n\tbug("[KEY] used: ISN\\n");\n'))
t=open(d+'/su/'+T).read(); i=t.index('#include'); put(T,t[:i]+'#include <aros/debug.h>\n'+t[i:])
S=K+'netinet/tcp_syncache.c'
t=open('/home/jaime/AROS-b61/'+S).read(); a="    sc->sc_tsoff = tcp_conn_hash("; assert t.count(a)==1
t=t.replace(a,'    bug("[KEY] used: a SYN received\\n");\n'+a); i=t.index('#include'); put(S,t[:i]+'#include <aros/debug.h>\n'+t[i:])
