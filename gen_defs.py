#!/usr/bin/env python3
"""从 win.h 里的 API(...) 行生成各 DLL 的 .def 文件(x86 带 @N 修饰,x64 不带)。"""
import re, sys, collections
arch, outdir = sys.argv[1], sys.argv[2]
libs = collections.OrderedDict()
for line in open('win.h', encoding='utf-8'):
    m = re.match(r'^(API|APIC)\((\w+),\s*[^,]+,\s*(\w+),\s*\((.*)\)\)\s*$', line.strip())
    if not m: continue
    kind, dll, name, args = m.groups()
    args = args.strip()
    n = 0 if args in ('', 'void') else args.count(',') + 1
    if kind == 'APIC' or arch == 'x64': entry = name
    else: entry = f'{name}@{4*n}'          # 本程序所有导入参数均为 4 字节
    libs.setdefault(dll, []).append(entry)
for dll, ents in libs.items():
    with open(f'{outdir}/{dll}.def', 'w') as f:
        f.write(f'LIBRARY {dll}.dll\nEXPORTS\n' + ''.join(f'  {e}\n' for e in ents))
print(', '.join(f'{d}:{len(e)}' for d, e in libs.items()))
