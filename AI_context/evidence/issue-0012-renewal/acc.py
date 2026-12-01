import socket,time,sys
ok=0;fail=0;t0=[]
for i in range(int(sys.argv[2])):
    s=socket.socket(); s.settimeout(4); t=time.time()
    try:
        s.connect(('192.168.166.2',int(sys.argv[1]))); s.sendall(b'GET / HTTP/1.0\r\n\r\n'); b=s.recv(10)
        if b: ok+=1; t0.append(time.time()-t)
        else: fail+=1
    except OSError: fail+=1
    s.close()
print('served',ok,'not',fail,'mean %.0f ms'%(1000*sum(t0)/max(1,len(t0))))
