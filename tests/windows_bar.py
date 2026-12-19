from windows_install_pictures import *
from pathlib import Path
from PIL import ImageDraw

out=Path('out/install')
out.mkdir(parents=True,exist_ok=True)
bigger_screen()
for hwnd, t, c, proc, pid, f in windows():
    if proc.lower() in ("windowsterminal.exe", "cmd.exe", "powershell.exe", "pwsh.exe", "conhost.exe"):
        user32.ShowWindow(hwnd, 6)

home=Path('rel/darksun-recompiled').resolve()
exe=home/'dsun.exe'
gog=Path(r'C:\GOG Games')
gog.mkdir(exist_ok=True)
sl=gog/'Dark Sun Shattered Lands'
shutil.move('game/ds1',sl)
os.environ.update(DS_WINDOW='800x600',DS_FULLSCREEN='0',DS_WIDE='0',DS_TRACE_MOUSE='1')
def launch(*args):
    return subprocess.Popen([exe,*args],cwd=home)
def show(title='Dark Sun Recompiled',timeout=45):
    w=wait_for(lambda:find(proc='dsun.exe',title=title),timeout)
    if not w: raise RuntimeError('missing '+title)
    front(w)
    print('found',w,flush=True)
    return w[0]
def snap(h,name):
    time.sleep(.45)
    ImageGrab.grab(frame(h)).save(out/(name+'.png'))
    print(name,frame(h),flush=True)
def mouse(flag):
    send(INPUT(INPUT_MOUSE,_U(mi=MOUSEINPUT(0,0,0,flag,0,0))))
from windows_install_pictures import _U
def exercise(h,name):
    l,t,r,b=frame(h)
    area=(l-15,t-15,r+90,b+52)
    frames=[]
    def grab(wait=.22):
        time.sleep(wait)
        im=ImageGrab.grab(area)
        p=wt.POINT()
        user32.GetCursorPos(ctypes.byref(p))
        x,y=p.x-area[0],p.y-area[1]
        ImageDraw.Draw(im).polygon([(x,y),(x+1,y+17),(x+5,y+13),(x+9,y+20),(x+12,y+18),(x+8,y+11),(x+15,y+11)], fill='white',outline='black')
        frames.append(im)
    art=name in ('picker','question','building')
    if art:
        x,y=l+25,(t+b)//2
        assert user32.WindowFromPoint(wt.POINT(l+1,t+1)) != h, name+" opaque corner"
        assert user32.WindowFromPoint(wt.POINT(x,y)) == h, name+" missing stone"
        snap(h,name)
        if name=='picker':
            sky=wt.POINT(l+342,t)
            sun=wt.POINT(l+342,t+40)
            assert user32.WindowFromPoint(sky) != h
            assert user32.WindowFromPoint(sun) == h
            assert ImageGrab.grab(frame(h)).getpixel((342,40))[:3]==(0,0,0)
            print("Black sun opaque, sky transparent",flush=True)
        print(name,"transparent corner and solid frame passed",flush=True)
    else:
        x,y=l+195,t+19
    move(x,y)
    grab()
    mouse(MOUSEEVENTF_LEFTDOWN)
    grab()
    for step in range(1,6):
        move(x+step*13,y+step*5)
        grab(.13)
    mouse(MOUSEEVENTF_LEFTUP)
    grab()
    print(name,'drag',frame(h),flush=True)
    assert frame(h)[0] > l+20, name+" drag"
    l,t,r,b=frame(h)
    if art:
        grab(.3)
        if name == 'picker':
            move(r-104,b-63)
            grab()
            mouse(MOUSEEVENTF_LEFTDOWN)
            grab()
            mouse(MOUSEEVENTF_LEFTUP)
        else:
            key(VK['ESC'])
        grab(.75)
        frames[0].save(out/(name+'.gif'),save_all=True,append_images=frames[1:],duration=[550,300]+[140]*5+[400,500]+([450,400] if name=="picker" else [])+[700],loop=0)
        assert not user32.IsWindowVisible(h),name+" dismiss"
        return
    move(r-67,t+20)
    grab()
    mouse(MOUSEEVENTF_LEFTDOWN)
    grab()
    mouse(MOUSEEVENTF_LEFTUP)
    grab(.7)
    assert user32.IsIconic(h), name+" minimise"
    user32.ShowWindow(h,9)
    user32.SetForegroundWindow(h)
    grab(.7)
    move(r-27,t+20)
    grab()
    mouse(MOUSEEVENTF_LEFTDOWN)
    grab()
    mouse(MOUSEEVENTF_LEFTUP)
    grab(.65)
    frames[0].save(out/(name+'.gif'),save_all=True,append_images=frames[1:],duration=[450,200]+[110]*5+[400,350,200,750,550,350,200,800],loop=0)
    if user32.IsWindowVisible(h):
        snap(h,name+"-close-failed")
        key(VK["ESC"])
        raise RuntimeError("close failed on "+name)
    print(name,'close passed',flush=True)

p=launch()
h=show()
snap(h,'9-not-found')
exercise(h,'picker')
p.wait(10)
shutil.move('game/ds2',gog/'Dark Sun Wake of the Ravager')
def ask():
    p=launch()
    h=show()
    digit(4)
    snap(h,'6-picker')
    digit(3)
    key(VK['RET'])
    time.sleep(2)
    q=show()
    snap(q,'7-build-it')
    return p,q
p,q=ask()
exercise(q,'question')
p.wait(10)
p,q=ask()
key(VK['RET'])
h=show('Building',90)
for i in range(3):
    time.sleep(8)
    snap(h,'8-building'+str(i))
exercise(h,'building')
h=show('Shattered Lands',800)
print('game continued after hiding meter',flush=True)
time.sleep(3)
click(frame(h)[2]-27,frame(h)[1]+20)
p.wait(20)
for wide in [0,1]:
    for f in Path('mod/playtest/saves/pens-after-arena').glob('*'):
        if f.is_file(): shutil.copy2(f,sl)
    os.environ.update(DS_WINDOW='960x540' if wide else '800x600',DS_WIDE=str(wide))
    p=launch('--game',sl,'--input','20:key=ESC 24:key=ESC 28:key=ESC 32:key=ESC 40:move=160,106 41:click=160,106 50:click=130,67 56:click=250,48')
    h=show('Shattered Lands')
    time.sleep(72)
    l,t,r,b=frame(h)
    x,y=(l+5+575,t+40+270) if wide else (l+5+495,t+40+300)
    move(x,y)
    snap(h,'map'+str(wide))
    click(x,y)
    for i in range(3): snap(h,'click'+str(wide)+str(i))
    if wide:
        # Resize from the lower right, move with Alt, then restore from full screen.
        def drag(x,y):
            move(x,y)
            time.sleep(.25)
            mouse(MOUSEEVENTF_LEFTDOWN)
            time.sleep(.2)
            for i in range(1,6):
                move(x+10*i,y+6*i)
                time.sleep(.08)
            mouse(MOUSEEVENTF_LEFTUP)
            time.sleep(.7)
        drag(r-2,b-2)
        l2,t2,r2,b2=frame(h)
        assert r2>r and b2>b
        kdown(VK['ALT'])
        drag(l+180,t+140)
        kup(VK['ALT'])
        assert frame(h)[0]>l
        key(0x7A)
        time.sleep(2)
        snap(h,'fullscreen')
        assert frame(h)[0:2]==(0,0)
        key(VK['RET'],VK['ALT'])
        time.sleep(2)
        snap(h,'restored')
        l,t,r,b=frame(h)
        assert r-l==r2-l2 and b-t==b2-t2
    exercise(h,'game'+str(wide))
    p.wait(15)
    ini=(home/'dsun.ini').read_text()
    assert 'window='+str(r-l-10)+'x'+str(b-t-45) in ini and 'fullscreen=0' in ini
    print([k for k in (home/'dsun.ini').read_text().splitlines() if k.startswith(('window=','fullscreen='))],flush=True)

shutil.copytree('mod/obsidian-edition',home/'obsidian-edition')
p=launch()
h=show()
digit(1)
snap(h,'13-mod-picker')
key(VK['RET'])
time.sleep(7)
q=show()
snap(q,'mod-question')
key(VK['RET'])
h=show('Building',90)
time.sleep(18)
snap(h,'14-mod-building')
h=show('Shattered Lands',850)
time.sleep(5)
print('edition',info(h)[0],flush=True)
assert 'Obsidian Edition' in info(h)[0]
snap(h,'mod-game')
kill_dsun()
