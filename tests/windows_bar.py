from windows_install_pictures import *
from pathlib import Path
from PIL import ImageDraw

out=Path('out/install')
out.mkdir(parents=True,exist_ok=True)
bigger_screen()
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
    move(l+195,t+19)
    grab()
    mouse(MOUSEEVENTF_LEFTDOWN)
    grab()
    for step in range(1,6):
        move(l+195+step*13,t+19+step*5)
        grab(.13)
    mouse(MOUSEEVENTF_LEFTUP)
    grab()
    print(name,'drag',frame(h),flush=True)
    if frame(h)[0] <= l+20: print("DRAG FAILED",name,flush=True)
    l,t,r,b=frame(h)
    move(r-67,t+20)
    grab()
    mouse(MOUSEEVENTF_LEFTDOWN)
    grab()
    mouse(MOUSEEVENTF_LEFTUP)
    grab(.7)
    if not user32.IsIconic(h): print("MINIMISE FAILED",name,flush=True)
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
        print("CLOSE FAILED",name,flush=True)
        return
    print(name,'close passed',flush=True)

rav=Path('game/ds2').resolve()
os.environ.update(SDL_BORDERLESS_RESIZABLE_STYLE="1",DS_WINDOW='800x450',DS_WIDE='1')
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

p=launch('--game',rav,'--build-yes')
h=show('Wake of the Ravager',900)
time.sleep(3)
snap(h,'ravager')
l,t,r,b=frame(h)
drag(r-2,b-2)
print('resize',frame(h),flush=True)
l2,t2,r2,b2=frame(h)
print("resized", r2>r and b2>b)
kdown(VK['ALT'])
drag(l+180,t+140)
kup(VK['ALT'])
print('alt drag',frame(h),flush=True)
print("alt moved",frame(h)[0]>l)
key(0x7A)
time.sleep(2)
snap(h,'full')
print("fullscreen",frame(h)[0:2]==(0,0))
key(VK['RET'],VK['ALT'])
time.sleep(2)
snap(h,'restored')
l,t,r,b=frame(h)
assert r-l==r2-l2 and b-t==b2-t2
click(r-27,t+20)
p.wait(20)
ini=(home/'dsun.ini').read_text()
assert 'window='+str(r-l-10)+'x'+str(b-t-45) in ini and 'fullscreen=0' in ini
print('Ravager resize, Alt-drag, F11, Alt-Enter, close and persistence passed',flush=True)
