#!/usr/bin/env python3
"""One-shot helper (port-wasm): wraps every live `__attribute__((naked))` definition in src/game/*.c as
   #ifdef VC2_WASM <portable stub> #else <original> #endif.
Class (b) thin entries (push stale slot, call C body) get a call to the body with stale=0; everything else gets
port_naked_todo("name") (logs once, returns 0) until a portable C body is written. Idempotent (skips wrapped ones)."""
import re, glob, sys
def sig_of(line):
    s = line.replace('__attribute__((naked))', '').strip()
    return s
total = 0
for f in sorted(glob.glob('src/game/*.c')):
    L = open(f).read().split('\n'); out = []; i = 0; ch = False
    while i < len(L):
        ln = L[i]
        if '__attribute__((naked))' in ln and not ln.lstrip().startswith(('//', '*', '/*')) and not (out and out[-1].strip() == '#ifdef VC2_WASM'):
            if '{' in ln and '}' in ln:      # one-liner
                j = i; blk = [ln]
            else:
                j = i
                while L[j] != '}': j += 1
                blk = L[i:j + 1]
            text = '\n'.join(blk)
            sig = sig_of(blk[0]).rstrip('{').strip()
            if '{' in blk[0] and '}' in blk[0]: sig = sig_of(blk[0].split('{')[0]).strip()
            m = re.search(r'(\w+)\s*\(([^)]*)\)\s*$', sig)
            name, params = m.group(1), m.group(2).strip()
            isvoid = re.match(r'\s*(static\s+)?void\b', sig) is not None
            body = None
            calls = re.findall(r'call\s+_(\w+)', text)
            pushes = re.findall(r'pushl\s+([^\\"]+?)\\n', text)
            if len(calls) == 1 and 'jmp' not in text and 'call *' not in text and len(blk) <= 14:
                argp = [p for p in pushes if re.match(r'\d+\(%esp\)', p.strip())]
                n = len(argp); k = len(pushes) - n
                if n >= 1 and k >= 0:
                    if params in ('', 'void'):
                        params = ', '.join('void *a%d' % q for q in range(n)); names = ['a%d' % q for q in range(n)]
                    else:
                        names = [re.split(r'[\s*]+', p.strip())[-1] for p in params.split(',')]
                    args = names[:n] + ['0'] * k
                    body = '%s(%s);' % (calls[0], ', '.join(args))
                    sig = re.sub(r'\(([^)]*)\)\s*$', '(%s)' % params, sig)
            if body is None:
                body = 'port_naked_todo("%s");%s' % (name, '' if isvoid else ' return 0;')
            out.append('#ifdef VC2_WASM')
            out.append('%s\n{\n    %s\n}' % (sig, body))
            out.append('#else')
            out.extend(blk)
            out.append('#endif')
            i = j + 1; ch = True; total += 1
            continue
        out.append(ln); i += 1
    if ch: open(f, 'w').write('\n'.join(out))
print(total, 'wrapped')
