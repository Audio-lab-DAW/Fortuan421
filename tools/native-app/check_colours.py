#!/usr/bin/env python3
"""No new literal colours in the app's code: a colour comes from the theme, so that every theme (Fortuan flat first) can answer for it.

A literal colour is 0xAARRGGBB, SkColorSetRGB(1, 2, 3) or SkColorSetARGB(4, 1, 2, 3) written in native/app. It is fine
  - inside a helper that gives the flat theme its own answer: pageC(0xff111217), wellGround(...), cardBody(...) and the others in HELPERS,
  - in a file that is itself a list of colours (OWN),
  - as the other themes' side of a choice that answers for flat: th.flat ? th.lab : 0xff9a9ea7,
  - pure black and pure white, solid or thin: shade and light are the same in every theme,
  - on a line that says why: `// colour: the warning's amber means the same everywhere`.
Every other one counts. tools/native-app/colours.txt holds how many each file still has; a file may only go down.

Usage: check_colours.py            the check (exit code 1 = a new literal colour)
       check_colours.py --write    after a clean-up: writes the lower numbers (it never raises one)
       check_colours.py --list F   the counted lines of one file"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
APP = ROOT / "native/app"
LIST = pathlib.Path(__file__).with_name("colours.txt")
HELPERS = "wellBody faceBody accentInk accentBody pageC flatPage wellGround boxEdge cardBody cardEdge winBody winEdge tipBody tipEdge litColor flatFace flatOr flatRun shownCol own signInk".split()
OWN = {"mice/mice_data.cpp", "core/ui/theme.h", "core/ui/theme.cpp", "core/ui/theme_maker.cpp", "core/ui/flat.h"}
HEX = re.compile(r"\b0x[0-9a-fA-F]{8}\b")
SET = re.compile(r"\bSkColorSet(?:RGB|ARGB)\(\s*(?:0x[0-9a-fA-F]+|\d+)(?:\s*,\s*(?:0x[0-9a-fA-F]+|\d+)){2,3}\s*\)")
HELPED = re.compile(r"\b(?:%s)\(" % "|".join(HELPERS))
LIT = r"(?:SkColor\()?(?:0x[0-9a-fA-F]{8}|SkColorSetA?RGB\([^()]*\))\)?"
ASKED = [re.compile(r"(?<!!)(?<!!\w\.)(?<!!\w\w\.)(\b(?:\w+\.)*flat(?:Look\(\))?(?:\s*&&[^?;]*)?\s*\?(?:[^:;?]|::)*?[^:]:\s*(?:\([^()?:]*\?\s*)?)(?:%s)(?:\s*:\s*%s\))?" % (LIT, LIT)),
         re.compile(r"(!(?:\w+\.)*flat(?:Look\(\))?\s*\?\s*)%s" % LIT)]
PLAIN = re.compile(r"\b0x[0-9a-fA-F]{2}(?:000000|ffffff|FFFFFF)\b|\bSkColorSet(?:RGB\(|ARGB\([^,()]*,)\s*(?:0,\s*0,\s*0|255,\s*255,\s*255)\s*\)")
NOTE = re.compile(r"//\s*colour:\s*\S")

def unhelped(code):
    """the line without what stands between the brackets of a helper"""
    while m := HELPED.search(code):
        depth, i = 1, m.end()
        while i < len(code) and depth:
            depth += {"(": 1, ")": -1}.get(code[i], 0)
            i += 1
        code = code[:m.start()] + "theme" + code[i:]
    return code

def counted(path):
    """(line number, line, how many) for every line of a file with a literal colour that counts"""
    for i, ln in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        if NOTE.search(ln):
            continue
        code = unhelped(ln.split("//")[0])
        for a in ASKED:
            code = a.sub(r"\1", code)
        code = PLAIN.sub("", code)
        n = len(SET.findall(code)) + len(HEX.findall(SET.sub("", code)))
        if n:
            yield i, ln.strip(), n

def files():
    for p in sorted(APP.rglob("*")):
        rel = p.relative_to(APP).as_posix()
        if p.suffix in (".cpp", ".h", ".mm") and not rel.startswith(("tests/", "third_party/")) and rel not in OWN:
            yield rel, p

def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--list":
        for i, ln, n in counted(APP / sys.argv[2]):
            print(f"{i}: {ln}")
        return 0
    allowed = {}
    if LIST.exists():
        for ln in LIST.read_text().splitlines():
            if ln and ln[0] != "#":
                n, name = ln.split(None, 1)
                allowed[name] = int(n)
    now = {rel: sum(n for _, _, n in counted(p)) for rel, p in files()}
    now = {k: v for k, v in now.items() if v}
    if not LIST.exists() and "--write" in sys.argv:
        allowed = dict(now)
    more = {k: v for k, v in now.items() if v > allowed.get(k, 0)}
    if "--write" in sys.argv:
        keep = {k: min(v, allowed.get(k, 0)) for k, v in now.items()}
        LIST.write_text("# literal colours each file still has, see check_colours.py; the numbers only go down\n" + "".join(f"{v} {k}\n" for k, v in sorted(keep.items()) if v))
    for k, v in sorted(more.items()):
        print(f"{k}: {v} literal colours, {allowed.get(k, 0)} allowed. Take the colour from the theme (core/ui/theme.h, core/ui/flat.h),")
        print(f"  or say why it is the same in every theme: `// colour: ...`. The lines: tools/native-app/check_colours.py --list {k}")
    less = sum(allowed.values()) - sum(min(v, allowed.get(k, 0)) for k, v in now.items())
    print(f"literal colours: {sum(now.values())} in {len(now)} files" + (f"; {less} fewer than colours.txt says, run it with --write" if less else ""))
    return 1 if more else 0

if __name__ == "__main__":
    sys.exit(main())
