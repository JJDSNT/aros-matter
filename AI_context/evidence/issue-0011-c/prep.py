import sys,os,subprocess
d,v=sys.argv[1:]; W='/home/jaime/AROS-entropy'
fs=subprocess.run(['git','-C',W,'diff','--name-only','upstream/master','review/entropy-seeded'],capture_output=True,text=True).stdout.split()
for s in('su','sw','bu','bw'): os.makedirs(d+'/'+s)
for f in fs:
    p=d+'/su/'+f; os.makedirs(os.path.dirname(p),exist_ok=True)
    open(p,'wb').write(subprocess.run(['git','-C',W,'show','review/entropy-seeded:'+f],capture_output=True).stdout)
def s(f,a,b):
    p=d+'/su/'+f; t=open(p).read(); assert t.count(a)==1,(f,a); open(p,'w').write(t.replace(a,b))
def f(c): s('arch/all-unix/entropy/entropy_hw.c','    r = get(buffer, length);\n','    { static ULONG calls; calls++; if (%s) r = -1; else r = get(buffer, length); }\n'%c)
if v=='C1': f('1')
if v=='C2': f('calls > 1')
if v=='C3': f('calls > 2')
if v=='C4': f('calls == 2')
if v=='X1': f('1'); s('rom/entropy/getseededentropy.c','    if (EntropyBase->eb_Seeded)\n    {','    if (1)\n    {')
if v=='X2': f('1'); s('rom/entropy/addentropy.c','    Entropy_CRNG_Reseed(EntropyBase, (const UBYTE *)data, length);','    Entropy_Credit(EntropyBase, (const UBYTE *)data, length, bits);')
