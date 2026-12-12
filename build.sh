#!/bin/bash
# 用法: ./build.sh x86|x64   (需要 clang、lld-link、llvm-dlltool、llvm-rc)
set -e
cd "$(dirname "$0")"
A=${1:-x86}
if [ "$A" = x86 ]; then T=i686-pc-windows-msvc; M=i386; MACH=x86; EXTRA="-mstackrealign -msse2"; else T=x86_64-pc-windows-msvc; M=i386:x86-64; MACH=x64; EXTRA=""; fi
O=build/$A; rm -rf $O; mkdir -p $O
python3 gen_defs.py $A $O
for d in $O/*.def; do llvm-dlltool -m $M -k -d $d -l ${d%.def}.lib; done
llvm-rc /FO $O/app.res app.rc
clang --target=$T -O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-stack-protector -fno-asynchronous-unwind-tables \
  -fno-unwind-tables -fshort-wchar $EXTRA -c main.c -o $O/main.obj
lld-link /nologo /subsystem:windows,6.01 /entry:WinMainCRTStartup /machine:$MACH /nodefaultlib /opt:ref /opt:icf \
  /manifest:embed /manifestinput:app.manifest /manifestuac:no /out:$O/WorldClock.exe \
  $O/main.obj $O/app.res $O/kernel32.lib $O/user32.lib $O/gdi32.lib $O/advapi32.lib $O/ws2_32.lib $O/comctl32.lib
ls -l $O/WorldClock.exe
