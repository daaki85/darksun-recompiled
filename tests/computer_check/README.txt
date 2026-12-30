DARK SUN RECOMPILED: WHAT THIS COMPUTER ALLOWS

This is a test, not a game. It tries the things that Dark Sun Recompiled does, one at a time, and says which
of them this computer allows. It needs no administrator, installs nothing and sends nothing. It writes only in
this folder.

If the computer belongs to your employer, check first that you may run personal programs on it. A company's
security software may record what the test tries.

1. Right-click the zip and choose Extract All. Pick a folder of yours, such as Documents.
2. Open the new folder and double-click dsun.exe.
3. If a blue "Windows protected your PC" box comes up, click More info, then Run anyway. If there is no
   Run anyway, or another message says that the program is blocked, stop there. That is the answer: note what
   the message says.
4. Wait for the window's title to say Finished, about a minute. Two small windows open and close by themselves.
5. Send back RESULT.txt from this folder, or use the Copy the result button.
6. Delete the folder and the zip.

WHAT IS IN THE FOLDER
dsun.exe      the test, unsigned as Recompiled is. Its source: https://github.com/daaki85/darksun-recompiled
SDL2.dll      draws the game's window (zlib licence)
builder       Python, GCC, TinyCC and NASM, as in Recompiled's release, with their licences beside them
innoextract   unpacks an installer without running it (its licences are beside it)
test-files    what the test uses: a little C, a little Python and a practice installer holding one text file
