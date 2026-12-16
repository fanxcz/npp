# Studio local preview
Build on Linux x86-64 with Bash, GCC C++20, GNU Make, Python 3.12 and Tk.
Run `bash local.sh` for an incremental optimized build and tests.
Run `python3 studio/studio.py` from the checkout.
Windows source users can use START.bat with Python and set NPP_COMPILER to an installed npp.exe.

Lab → Benchmark runs the selected trusted program repeatedly. Results include process startup.
Lab → Panel designer edits button layouts on a 16 px grid. JSON files store labels and positions only.
Lab → Memory monitor reads one UTF-8 line per sample via the serial monitor.
Example in bytes, with [used, total] and [0,0] meaning unavailable:

    NPP_MEM {"RAM":[50,100],"PSRAM":[0,0],"Flash":[12,30]}

RAM and PSRAM must be reported separately. Flash refers to filesystem usage.
The firmware must emit this format. Hardware integration is pending.
The Linux archive includes a local compiler and embedding library. Windows and firmware binaries are not included.
