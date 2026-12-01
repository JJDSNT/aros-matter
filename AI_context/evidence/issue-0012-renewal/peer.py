import socket,sys,threading
mode,port=sys.argv[1],int(sys.argv[2])
s=socket.socket(); s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); s.bind(('0.0.0.0',port)); s.listen(64)
def echo(c):
    try:
        while True:
            b=c.recv(100)
            if not b: break
            c.sendall(b)
    except OSError: pass
    c.close()
while True:
    c,_=s.accept()
    if mode=='close': c.close()
    else: threading.Thread(target=echo,args=(c,),daemon=True).start()
