#!/usr/bin/env python3
"""Short on-screen wording (docs/design/wording.md): no needless "the".

  check_wording.py          list short labels that still carry a "the"
  check_wording.py --fix    drop it, in the app and in the tests that name the label
"""
import os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native')
MAX_WORDS = 7
TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|("(?:[^"\\\n]|\\.)*")|\'(?:[^\'\\\n]|\\.)+\'', re.S)
# "the" that the sentence needs.
KEEP = re.compile(r'\b(the (same|other|others|one|ones|rest|more|less|way)\b|all the time|quantize the selected notes, or all|the key the voice|the wave of the|balance the mix had|(in|into|out of) the (room|groove|box)\b)', re.I)
# Not labels: names of sounds, devices and pictures, and text for the assistant's model.
SKIP_FILES = re.compile(r'(preset|catalog|casts?\.|fx_pics|inst_pics|sounds|design\.)')
SKIP_DIRS = {'third_party', 'res'}

def sources():
    for d, dirs, files in os.walk(ROOT):
        dirs[:] = [x for x in dirs if x not in SKIP_DIRS]
        for f in sorted(files):
            if f.endswith(('.cpp', '.h', '.mm')):
                yield os.path.join(d, f)

def is_test(path):
    return bool(re.search(r'/tests/|/testapp/|_checks?\.|_test\.|/headless/|/bench/', path))

def short(text):
    """A label or short hint that should lose its "the", or None."""
    pair = re.match(r'([a-z0-9_.-]*\|)(.+)$', text)  # "key|Label" of a choice: the label counts
    if pair:
        label = short(pair[2])
        return label and pair[1] + label
    if not re.match(r'(\+ )?[A-Z]', text) or len(text.split()) > MAX_WORDS or len(text.split()) < 2:
        return None
    if not re.search(r'\b[Tt]he ', text) or KEEP.search(text):
        return None
    new = re.sub(r'(^|: |\. |\| )The (\w)', lambda m: m[1] + m[2].upper(), text)
    new = re.sub(r'(?<![\w\\])the (?=[\w\\])', '', new)
    return new if new != text else None

def main():
    fix = '--fix' in sys.argv
    files = {p: open(p, encoding='utf-8').read() for p in sources()}
    wanted = {}
    for path, src in files.items():
        if is_test(path) or SKIP_FILES.search(os.path.basename(path)):
            continue
        for m in TOKEN.finditer(src):
            if m[2] and short(m[2][1:-1]):
                wanted[m[2]] = '"%s"' % short(m[2][1:-1])
    count = 0
    for path, src in files.items():
        def swap(m):
            nonlocal count
            if m[2] not in wanted:
                return m[0]
            count += 1
            if not fix and not is_test(path):
                print('%s:%d: %s -> %s' % (os.path.relpath(path, ROOT), src.count('\n', 0, m.start()) + 1, m[2], wanted[m[2]]))
            return wanted[m[2]]
        new = TOKEN.sub(swap, src)
        if fix and new != src:
            open(path, 'w', encoding='utf-8').write(new)
    print('%d labels %s' % (count, 'shortened' if fix else 'to shorten'), file=sys.stderr)
    return 1 if count and not fix else 0

if __name__ == '__main__':
    sys.exit(main())
