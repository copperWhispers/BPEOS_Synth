"""Minimal s-expression reader/writer + KiCad symbol-library access."""
import re, os, functools
SYMDIR = "/usr/share/kicad/symbols"
TOK = re.compile(r'\s*(\(|\)|"(?:\\.|[^"\\])*"|[^\s()]+)')
class Q(str): pass   # quoted string
def parse(s):
    stack, cur = [], []
    for m in TOK.finditer(s):
        t = m.group(1)
        if t == "(": stack.append(cur); cur = []
        elif t == ")": done = cur; cur = stack.pop(); cur.append(done)
        elif t[0] == '"': cur.append(Q(t[1:-1]))
        else: cur.append(t)
    return cur[0]
def dump(e, ind=0):
    if isinstance(e, Q): return '"' + e + '"'
    if isinstance(e, str): return e
    flat = "(" + " ".join(dump(x) for x in e) + ")"
    if len(flat) < 110: return flat
    pad = "\n" + "  " * (ind + 1)
    return "(" + dump(e[0]) + "".join((" " if not isinstance(x, list) else pad) + dump(x, ind + 1) for x in e[1:]) + ")"
@functools.lru_cache(None)
def lib(name): return parse(open(os.path.join(SYMDIR, name + ".kicad_sym")).read())
def find(e, key): return [x for x in e[1:] if isinstance(x, list) and x and x[0] == key]
def raw_symbol(libname, sym):
    for s in find(lib(libname), "symbol"):
        if s[1] == sym: return s
    raise KeyError(f"{libname}:{sym}")
def flat_symbol(libname, sym):
    """Return symbol sexpr named 'lib:sym' with any 'extends' parent flattened in."""
    import copy
    s = copy.deepcopy(raw_symbol(libname, sym))
    ext = find(s, "extends")
    if ext:
        parent = copy.deepcopy(raw_symbol(libname, ext[0][1]))
        props = {p[1]: p for p in find(s, "property")}
        out = []
        for x in parent[1:]:
            if isinstance(x, list) and x[0] == "property" and x[1] in props: out.append(props.pop(x[1]))
            elif isinstance(x, list) and x[0] == "symbol":
                x[1] = Q(x[1].replace(parent[1], sym, 1)); out.append(x)
            else: out.append(x)
        s = ["symbol", Q(sym)] + out[1:] + list(props.values())
    s[1] = Q(f"{libname}:{sym}")
    return s
def pins(symx):
    """{number: (x, y, angle, name, type, unit)} for a flattened symbol."""
    out = {}
    for sub in find(symx, "symbol"):
        unit = int(sub[1].rsplit("_", 2)[1])
        for p in find(sub, "pin"):
            at = find(p, "at")[0]; num = find(p, "number")[0][1]; nm = find(p, "name")[0][1]
            out.setdefault(str(num), (float(at[1]), float(at[2]), int(at[3]), str(nm), p[1], unit))
    return out
def propval(symx, name):
    for p in find(symx, "property"):
        if p[1] == name: return str(p[2])
    return ""
