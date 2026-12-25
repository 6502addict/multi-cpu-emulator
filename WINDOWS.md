# em on Windows

First Windows version : 64 bits, no window yet.

## Build

Under WSL (Ubuntu) :

    sudo apt install mingw-w64 make
    make -f Makefile.win

The result is the folder `win32-em/`. Copy it to Windows (not under `Program Files` : em writes in
the disk images). Without `EMPATH`, em uses the folder where `em.exe` is.

## Run

    cd win32-em
    em -net altair/altair

Then connect PuTTY or telnet to `localhost`, port **8001** : this is the serial line of the machine.
The window where em was started is the monitor : Ctrl-C stops the machine, `G` starts it again,
`X` leaves em. Windows may ask to let em use the network.

PuTTY : connection type "Telnet", host `localhost`, port 8001.

## Not in this version

- the window of the machines (`std_console`) : always use `-net`
- the monitor on the network (port 8000) : it stays in the window of em
- the command `machine` of the monitor, `--daemon`, `tty:` serial ports
- the JavaScript debugger

The plugins are DLL files that keep the extension `.so`, so the scripts of the machines are the
same as on Linux. `em.exe` must keep its name : the plugins look for it.
