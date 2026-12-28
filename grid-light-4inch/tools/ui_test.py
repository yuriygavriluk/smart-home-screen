"""Taps through the screen like a finger and saves what it shows as PNG files.
The board must run the "screentest" build, on COM11 or the port in BOARD_PORT. Uses the pyserial that comes with PlatformIO:

  C:\\pio\\penv\\Scripts\\python.exe tools\\ui_test.py OUTDIR step step ...

Steps: reset, log:SECONDS (print the board's messages), tap:X,Y, swipe:X1,Y1,X2,Y2,
stack (memory the drawing task never needed), updates:URL (look for updates
there), install (the update found), games (check the 2048 rules and save its screens), animals, brown and drive (the same for the other games), alerts (the same for the alert pages), dump:NAME (save the
screen), samples (save the main screen with made-up values), pick:SSID (choose a network
in the open list), type:TEXT (letters and digits; type:env:VAR reads a password from an
environment variable, so it is not on the command line).

Example: reset log:12 dump:home tap:442,36 dump:settings
"""
import serial,time,zlib,struct,sys,os
if len(sys.argv)<3: sys.exit(__doc__)
out=sys.argv[1]; os.makedirs(out,exist_ok=True); s=serial.Serial(); s.port=os.environ.get('BOARD_PORT','COM11'); s.baudrate=230400; s.timeout=.3; s.dtr=False; s.rts=False; s.open()
L=["1234567890","qwertyuiop","asdfghjkl","zxcvbnm"]
def png(fn,rows):
    raw=b''.join(b'\0'+r for r in rows); c=lambda k,d: struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
    open(fn,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',480,len(rows),8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))
def line(): return s.readline().decode('latin1').strip()
def log(sec):
    t=time.time()
    while time.time()-t<sec:
        l=line()
        if l: print('   ',l[:170],flush=True)
def getdump():
    t=time.time(); name=None; rows=[]
    while time.time()-t<60:  # a full picture takes long
        l=line()
        if l.startswith('SCREEN '): name=l[7:]; rows=[]
        elif l=='END' and name: png(f'{out}/{name}.png',rows); print('dump',name,len(rows)); return True
        elif name and l:
            try:
                r=b''
                for p in l.split():
                    k,v=p.split(':'); v=int(v,16); r+=bytes([(v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31])*int(k)
                if len(r)==1440: rows.append(r)
            except ValueError: print('   ',l[:150])
        elif l: print('   ',l[:170])
    print('DUMP TIMEOUT')
def tap(x,y,wait=30): send(f'tap {x} {y}',wait)
def send(cmd,wait=30):
    s.write((cmd+'\n').encode()); t=time.time()
    while time.time()-t<wait:
        l=line()
        if l=='OK': return
        if l: print('   ',l[:170],flush=True)
    print('TAP TIMEOUT')
def typ(txt):
    if txt.startswith('env:'): txt=os.environ[txt[4:]]
    for c in txt:
        if c.isupper(): tap(35,138+3*68+30)
        for r,row in enumerate(L):
            if c.lower() in row:
                left=72 if r==3 else (480-48*len(row))//2
                tap(left+row.index(c.lower())*48+24,138+r*68+30)
for a in sys.argv[2:]:
    k,_,v=a.partition(':'); print('>',k,'***' if k=='type' else v)
    if k=='reset': s.rts=True; time.sleep(.1); s.rts=False; s.reset_input_buffer()
    elif k in('wait','log'): log(float(v))
    elif k=='tap': tap(*map(int,v.split(',')))
    elif k in('stack','install'): send(k,120)
    elif k=='updates': send('updates '+v,60)
    elif k=='swipe': send('swipe '+v.replace(',',' '))
    elif k=='games':
        s.write(b'games\n'); [getdump() for _ in range(4)]
    elif k=='animals':
        s.write(b'animals\n'); [getdump() for _ in range(6)]; log(1)
    elif k=='brown':
        s.write(b'brown\n'); [getdump() for _ in range(11)]; log(1)
    elif k=='drive':
        s.write(b'drive\n'); [getdump() for _ in range(7)]; log(1)
    elif k=='alerts':
        s.write(b'alerts\n'); [getdump() for _ in range(11)]; log(1)
    elif k=='dump': time.sleep(.3); s.write(f'dump {v}\n'.encode()); getdump()
    elif k=='type': typ(v)
    elif k=='pick':
        s.write(b'list\n'); nets={}; l=''; t=time.time()
        while l!='OK' and time.time()-t<5:
            l=line()
            if l.startswith('net '): _,i,n=l.split(' ',2); nets[n]=int(i)
        i=nets[v]; print('    found as number',i+1)
        for _ in range(i//5): tap(350,440)
        tap(200,105+(i%5)*66)
    elif k=='samples':
        s.write(b'samples\n'); [getdump() for _ in range(7)]
