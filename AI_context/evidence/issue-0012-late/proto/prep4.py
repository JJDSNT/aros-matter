# prep4.py DIR VARIANT: prep3's instrumented tree, and VARIANT of the prototype:
# L keys at the first use, asked past the pool of arc4random_buf(); G of GetSeededEntropy(), else arc4random_buf();
# V as L, and the pool dropped when the resource has become seeded
import sys,subprocess
d,v=sys.argv[1:]
subprocess.run([sys.executable,'prep3.py',d],check=True)
K=d+'/su/workbench/network/stacks/AROSTCP/bsdsocket/'
def s(f,*ab):
    t=open(K+f).read()
    for a,b in ab:
        assert t.count(a)==1,(f,a,t.count(a)); t=t.replace(a,b)
    open(K+f,'w').write(t)
s('netinet/tcp_subr.c',
 ('    bug("[KEY] tcp_init: keys drawn\\n");\n    kern_random(tcp_secret_key, sizeof(tcp_secret_key));\n',''),
 ('    kern_random(tcp_ts_key, sizeof(tcp_ts_key));        /* RFC 7323 5.4 */\n',''),
 ('    size_t alen = addrlen, n = 0;\n\n    buf[n++] = (u_char)use;','    size_t alen = addrlen, n = 0;\n\n    if(!tcp_keys) {\n        spl_t s = splnet();\n        if(!tcp_keys) {\n            kern_random(tcp_secret_key, sizeof(tcp_secret_key));\n            kern_random(tcp_ts_key, 16);\n            tcp_keys = 1;\n            bug("[KEY] drawn at the first use\\n");\n        }\n        splx(s);\n    }\n    buf[n++] = (u_char)use;'),
 ('u_int32_t tcp_secret_key[4];\n','u_int32_t tcp_secret_key[4];\nextern u_int32_t tcp_ts_key[];\nstatic int tcp_keys;\n'),
 ('    bzero((caddr_t)tcp_ts_key, sizeof(tcp_ts_key));\n','    bzero((caddr_t)tcp_ts_key, sizeof(tcp_ts_key));\n    tcp_keys = 0;\n'))
big='    if(len >= 16) {\n        arc4random_buf(buf, len);\n        bug("[KR] %d bytes past the pool\\n", (int)len);\n        return;\n    }\n'
if v=='G':
    big='''    if(len >= 16) {
        struct Library *EntropyBase = OpenResource("entropy.resource");
        LONG r = -99;
        if(EntropyBase && EntropyBase->lib_Version >= 2)
            r = AROS_LC2(LONG, GetSeededEntropy, AROS_LCA(APTR, buf, A0), AROS_LCA(ULONG, len, D0), struct Library *, EntropyBase, 4, Entropy);
        if(r != 0)
            arc4random_buf(buf, len);
        bug("[KR] %d bytes past the pool, strict answer %d\\n", (int)len, (int)r);
        return;
    }
'''
t=open(K+'kern/kern_random.c').read(); a='    spl_t s = splnet();\n\n    while(len > 0) {'; assert t.count(a)==1
drop=''
if v=='V':
    drop='''    if(!poolseeded) {
        struct Library *EntropyBase = OpenResource("entropy.resource");
        if(EntropyBase && (AROS_LC0(ULONG, GetEntropyInfo, struct Library *, EntropyBase, 3, Entropy) & 4)) {
            poolseeded = 1;
            if(left) bug("[KR] %d bytes of before the seed dropped\\n", left);
            bzero(pool, POOL);
            left = 0;
        }
    }
'''
t=t.replace(a,big.replace('arc4random_buf(buf','arc4random_buf(buf')+'    spl_t s = splnet();\n\n'+drop+'    while(len > 0) {')
t=t.replace('static int fills;\n','static int fills;\nstatic int poolseeded;\n#include <aros/libcall.h>\n#include <proto/exec.h>\n')
open(K+'kern/kern_random.c','w').write(t)
