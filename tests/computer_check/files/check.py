"""What the bundled Python is asked by the test: does it run, can it open a window (the Loader's kind),
and can it start the compiler, as Recompiled's builder does. Each answer is one line, ended by ' | '."""
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
print('python: ok', end=' | ')


def say(name, act):
    try:
        act()
        print(f'{name}: ok', end=' | ')
    except BaseException as e:
        code = getattr(e, 'winerror', None)
        print(f'{name}: {type(e).__name__}: {e}' + (f' (winerror {code})' if code else ''), end=' | ')


def window():
    import tkinter
    top = tkinter.Tk()
    top.title('Test of a window')
    tkinter.Label(top, text='A window of the kind that the Loader uses', padx=40, pady=30).pack()
    top.after(700, top.destroy)
    top.mainloop()


def compiler():
    gcc = os.path.join(HERE, '..', 'builder', 'gcc', 'mingw64', 'bin', 'gcc.exe')
    subprocess.run([os.path.abspath(gcc), '--version'], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW, timeout=60)


say('window', window)
say('compiler', compiler)
