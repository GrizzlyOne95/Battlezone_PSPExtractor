#!/usr/bin/env python3
"""hook_units.py <generated dir>: lets the host step in at the start of each
function in host/replaced_functions.inc. Safe to run again."""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__))
text = open(os.path.join(here, '../host/replaced_functions.inc')).read()
functions = [int(a, 16) for a in re.findall(r'^BZ_(?:FUNCTION|POINT)\((0x[0-9a-f]+)', text, re.M)]
labels = {0x08804000 + f: i for i, f in enumerate(functions)}
MARK = '/*bz*/'
declare = f'{MARK} extern unsigned char bz_step_in[]; void bz_enter(unsigned, AllegrexContext &);\n'
found = {}
for path in sorted(glob.glob(os.path.join(sys.argv[1], 'generated_unit_*.cpp'))):
    old = open(path).read()
    if not any(f'\nL_{a:08X}:\n' in old for a in labels) and MARK not in old: continue
    new = ''.join(line for line in old.splitlines(True) if not line.startswith(MARK))
    touched = False
    for address, index in labels.items():
        label = f'\nL_{address:08X}:\n'
        n = new.count(label)
        if not n: continue
        assert n == 1 and address not in found, hex(address)
        found[address] = touched = True
        new = new.replace(label, label + f'{MARK} if (bz_step_in[{index}] != 0u) {{ ctx.pc = 0x{address:08X}u; bz_enter({index}u, ctx); '
                          f'local_pc = ctx.pc; if (++local_transfers < 2048u) {{ entry_id = 0u; goto LOCAL_DISPATCH; }} return; }}\n')
    if touched: new = new.replace('namespace psprecomp {\n', 'namespace psprecomp {\n' + declare, 1)
    if new != old: open(path, 'w').write(new); print('changed', os.path.basename(path))
missing = [hex(a - 0x08804000) for a in labels if a not in found]
print(f'{len(found)} of {len(labels)} functions hooked', *missing)
sys.exit(1 if missing else 0)
