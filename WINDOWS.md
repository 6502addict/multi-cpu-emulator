# em on Windows

Windows version : 64 bits.

## Build

Under WSL (Ubuntu) :

    sudo apt install mingw-w64 make
    make -f Makefile.win

The result is the folder `win32-em/`. Copy it to Windows (not under `Program Files` : em writes in
the disk images). Without `EMPATH`, em uses the folder where `em.exe` is.

## Run

    cd win32-em
    em altair/altair

The machine has its own window. The window where em was started is the monitor : Ctrl-C stops the
machine, `G` starts it again, `X` leaves em. Closing the window of the machine ends em too.

The window is the same source as under Linux (`common/consoles/std_console.c`) : the functions of
X11 that it uses are written over Win32 in `common/win32/x11_win32.c`. Fonts, cursor, scale, scroll
back (wheel, scroll bar, Shift + Page Up) and drag and drop of files work the same way :

- `.hex` `.ihx` `.s19` `.srec` `.mot` `.bin` are loaded into the memory
- any other file (and every file with Shift held down) is typed on the keyboard, for the program
  that runs in the machine. A key typed by hand stops it.

On Windows only : a right click or Shift + Insert types the text of the clipboard.

Without the window, with the serial line on the network :

    em -net altair/altair

Then connect PuTTY (connection type "Telnet") or telnet to `localhost`, port **8001**. Windows may
ask to let em use the network.

## Not in this version

- the monitor on the network (port 8000) : it stays in the window of em
- the command `machine` of the monitor, `--daemon`, `tty:` serial ports
- the JavaScript debugger

The plugins are DLL files that keep the extension `.so`, so the scripts of the machines are the
same as on Linux. `em.exe` must keep its name : the plugins look for it.
