# Compare HEAD with the working tree after undoing the 1.26.70 wrappers: V70(a,b)->a, F_X(a)->a, VT_X(a)->a.
# What is left is every real change to the reference-build code path.
import re, subprocess, sys, difflib
sys.path.insert(0, 'tools'); import check_game_builds as cg
WRAP = re.compile(r'(?:game::)?(V70|F_[A-Z0-9_]+|VT_[A-Z0-9_]+)\(')
def args(s, i):
    depth = 0; out = []; start = i
    while i < len(s):
        c = s[i]
        if c in '([{': depth += 1
        elif c in ')]}':
            if depth == 0: out.append(s[start:i]); return out, i + 1
            depth -= 1
        elif c == ',' and depth == 0: out.append(s[start:i]); start = i + 1
        i += 1
    return None, i
def deport(s):
    while True:
        m = WRAP.search(s)
        if not m: return s
        a, end = args(s, m.end())
        if a is None: return s
        s = s[:m.start()] + '(' + a[0].strip() + ')' + s[end:]
TOK = re.compile(r'[A-Za-z_]\w*|0x[0-9a-fA-F]+|\d+(?:\.\d+)?|\S')
def norm(t):
    if re.fullmatch(r'0x[0-9a-fA-F]+u?l*', t, re.I) or re.fullmatch(r'\d+u', t): 
        try: return str(int(t.rstrip('uUlL'), 0))
        except ValueError: return t
    if t.isdigit(): return str(int(t))
    return t
def toks(text, new):
    lines = []
    for line in text.splitlines():
        line = cg.code_part(line)
        if 'port70_gate' in line: continue
        if new: line = deport(line)
        t = [norm(x) for x in TOK.findall(line)]
        # drop redundant parentheses around a lone literal / identifier: ( x ) -> x
        changed = True
        while changed:
            changed = False
            for i in range(len(t) - 2):
                if t[i] == '(' and t[i + 2] == ')' and re.fullmatch(r'\w+', t[i + 1]) and (i == 0 or not re.fullmatch(r'\w+|\)|\]', t[i - 1])):
                    del t[i + 2]; del t[i]; changed = True; break
        t = [x for x in t if x != 'u']
        if t: lines.append(t)
    return [x for l in lines for x in l]
files = subprocess.run(['git', 'diff', '--name-only', 'HEAD', '--', 'native'], capture_output=True, text=True).stdout.split()
total = 0
for f in files:
    if 'generated_' in f: continue
    old = subprocess.run(['git', 'show', 'HEAD:' + f], capture_output=True).stdout.decode('utf-8-sig', 'replace')
    new = open(f, encoding='utf-8-sig', errors='replace').read()
    a, b = toks(old, False), toks(new, True)
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    n = 0; out = []
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal': continue
        n += 1
        out.append('  %s | %s  ->  %s' % (' '.join(a[max(0, i1 - 6):i1]), ' '.join(a[i1:i2])[:160], ' '.join(b[j1:j2])[:260]))
    total += n
    print('%s: %d' % (f, n))
    for o in out[:int(sys.argv[1]) if len(sys.argv) > 1 else 0]: print(o)
print('total', total)
