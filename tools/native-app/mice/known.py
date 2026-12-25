"""The numbers of mice that are in use, each with its name and the drawing that comes closest (called by make.py).

Sources: usb.ids (https://github.com/gentoo/hwids, GPL-2.0-or-later or BSD-3-Clause), the most used USB devices of
https://github.com/linuxhw/LsUSB (332,025 computers), libratbag, openrazer, and Solaar's list of Logitech's wireless numbers
(https://github.com/pwr-Solaar/Solaar, GPL-2.0-or-later). A chip maker's own number ("Optical Mouse" by Pixart) is left out: it is in
hundreds of different mice, so it says nothing, and the finder asks instead."""
import re

# makers of chips and of mice that others sell: their numbers do not say which mouse it is
CHIPS = {'093a', '0000', '1ea7', '275d', '1bcf', '1c4f', '248a', '18f8', '25a7', '10c4', '3938', '062a', '258a', '1a2c', '04d9', '04f3', '03eb', '0403', '05e3', '0c45', '04fc',
         '04b4', '0603', '0e8f', '1d57', '1a81', '15d9', '0538', '3151', '1532f', '0b38', '0bda', '16c0', '1b1cf'}
NOT = r'keyboard|kvm|adapter|presenter|receiver|mouse ?(pad|mat)|touchscreen|boot|webcam|tablet|dock|\bhub\b|headset|demo|virtual|scanner|clock|irda|remote|firmware|fingerprint|braille|cookie|smartmouse|skype|port\b|k/b|kbd|transceiver|dongle|space ?mouse|space ?ball|space ?navigator|space ?traveler|space ?pilot|cad ?mouse'
MAKER = {'046d': 'Logitech', '045e': 'Microsoft', '05ac': 'Apple', '1532': 'Razer', '047d': 'Kensington', '056e': 'Elecom', '03f0': 'HP', '413c': 'Dell', '17ef': 'Lenovo', '04b3': 'IBM', '0458': 'Genius', '09da': 'A4Tech', '1e7d': 'Roccat',
         '1038': 'SteelSeries', '1b1c': 'Corsair', '0b05': 'ASUS', '145f': 'Trust', '1a7c': 'Evoluent', '0b33': 'Contour', '05b8': 'Contour', '046a': 'Cherry', '0461': '', '04e8': 'Samsung', '054c': 'Sony', '0951': 'HyperX', '2516': 'Cooler Master'}
# words of a name -> the drawing, the first that fits
RULES = [
    (r'magic mouse', 'magic-mouse'), (r'mighty', 'mighty-mouse'), (r'magic trackpad', 'magic-trackpad'),
    (r'mx master 4', 'mx-master-4'), (r'mx master 3', 'mx-master-3'), (r'mx master', 'mx-master-2'), (r'anywhere.*3', 'mx-anywhere-3'), (r'anywhere|vx nano|vx revolution|m905|m-?rcl|mx revolution|mx ?1100|mx ?air', 'mx-anywhere-2'), (r'mx vertical', 'mx-vertical'), (r'mx ergo', 'mx-ergo'),
    (r'\blift\b', 'lift'), (r'm720|triathlon', 'm720'), (r'm570|m575|ergo m', 'ergo-m575'), (r'marble mouse|trackman marble(?! wheel)', 'marble'), (r'trackman|cordless trackball|marble wheel', 'trackman'),
    (r'm650|m750|m550', 'm650'), (r'pebble|m350|m340', 'pebble'), (r'm500|g500|\bg5\b', 'g500'), (r'm585|m590|m510|m705|m310|m545|m525|m345|m515|m600|v450|v550|v470|v320|m505|m555|mx ?610|mx ?620|mx ?700|mx ?900|mx ?1000|lx ?7|\bg7\b', 'm585'),
    (r'mx ?5\d\d|mx ?400|mx ?300|mx ?310', 'mx518'), (r'g502 ?x', 'g502-x'), (r'g502', 'g502'), (r'g402', 'g402'), (r'g600', 'g600'), (r'g604|g602', 'g604'), (r'g90[03]', 'g900'), (r'g30[23]\b', 'g303'), (r'g30[45]', 'g305'), (r'g300', 'g300'), (r'g[47]03|g603', 'g403'), (r'g700', 'g700'), (r'\bg9x?\b', 'g9'),
    (r'g10[23]|g203|gpro gaming|g pro gaming', 'g203'), (r'superlight', 'superlight'), (r'g ?pro', 'g-pro-wireless'), (r'g400', 'mx518'), (r'g100|g90', 'g100s'),
    (r'deathadder.*(v3|v4)', 'deathadder-v3'), (r'deathadder.*(elite|v2)', 'deathadder-elite'), (r'deathadder', 'deathadder'), (r'naga hex', 'naga-hex'), (r'naga', 'naga'), (r'basilisk v3', 'basilisk-v3'), (r'basilisk (x|ess)', 'basilisk-x'), (r'basilisk', 'basilisk'), (r'viper', 'viper-ultimate'), (r'mamba|imperator|boomslang', 'mamba'),
    (r'lancehead|diamondback|taipan|ouroboros|copperhead|krait', 'lancehead'), (r'abyssus|salmosa|habu', 'abyssus'), (r'orochi|atheris', 'orochi'),
    (r'expert|turbo|studio ?mouse.*ball', 'expert'), (r'slimblade trackball', 'slimblade'), (r'orbit.*ring', 'orbit'), (r'orbit', 'orbit-plain'), (r'pro fit ergo', 'pro-fit'),
    (r'huge', 'huge'), (r'deft|m-dpt', 'deft'), (r'm-xt4', 'ex-g-left'), (r'ex-g|m-xpt', 'ex-g'), (r'trackball explorer', 'trackball-explorer'), (r'trackball|track ball', 'protoarc'),
    (r'verticalmouse', 'evoluent'), (r'rollermouse', 'rollermouse'), (r'vertical|ergo 525v|m618', 'generic-vertical'), (r'intellimouse|comfort|explorer', 'intellimouse'), (r'arc (touch )?mouse', 'arc-mouse'), (r'sculpt', 'sculpt'), (r'surface|designer|modern mobile', 'surface-mouse'),
    (r'scimitar|m908|m913|mmo', 'scimitar'), (r'\bm65\b|m60\b', 'm65'), (r'sensei|xai|kinzu|kana', 'sensei'), (r'rival (6|7)', 'rival-600'), (r'rival', 'rival'), (r'aerox 9', 'aerox-9'), (r'aerox 5', 'aerox-5'), (r'kone', 'kone'), (r'savu|pyra|lua|kova|nyth|tyon|burst', 'corsair-5'), (r'chakram', 'chakram'), (r'gladius|strix|keris|harpe|pugio|sica', 'asus'),
    (r'model o', 'model-o'), (r'model d', 'model-d'), (r'pulsefire', 'pulsefire'), (r'bloody', 'a4tech'),
    (r'gaming|gx\b|x7\b|x-7', 'generic-6'), (r'5.?button|side button', 'hp-5'),
]
BASIC = {'Logitech': 'm185', 'Microsoft': 'ms-basic', 'Dell': 'dell', 'HP': 'hp', 'Lenovo': 'lenovo', 'IBM': 'lenovo', 'Genius': 'genius', 'A4Tech': 'a4tech', 'Trust': 'trust', 'Cherry': 'cherry', 'Elecom': 'hp-5', 'Apple': 'pro-mouse', 'Razer': 'deathadder', 'SteelSeries': 'rival', 'Roccat': 'corsair-5', 'Corsair': 'corsair-5'}

def drawing(maker, name, models):
    for r, m in RULES:
        if m in models and re.search(r, name, re.I): return m
    return BASIC.get(maker, 'generic-3')

def tidy(vendor, name):
    vid, n = vendor
    maker = MAKER.get(vid, re.sub(r',? ?(Inc|Ltd|Co|Corp|Corporation|GmbH|International|Technology|Technologies|Electronics?|Company|USA|ApS|PLC|B\.V|\(.*\)|S\.A)\b\.?,?', '', n).strip(' ,.'))
    if vid == '0461': maker = next((m for m in ('HP', 'Dell', 'Kensington') if m in name), 'Primax')
    inner = re.search(r'\[([^\]]+)\]', name)
    if re.match(r'(RZ\d\d|Gaming Mouse \[|M-U00)', name) and inner: name = inner[1]
    name = re.sub(r'\s*\[[^\]]*\]', '', name); name = re.sub(r'\s*\((?!.*(Bluetooth|other)).{12,}\)', '', name).strip(' ,')
    if name.lower().startswith(maker.lower() + ' '): name = name[len(maker) + 1:]
    return maker, name.replace('"', "'").replace('\\', '')

def collect(usbids, lsusb, solaar, ratbag, razer, models, taken):
    """{number: (name, drawing)} without the numbers that the drawings already have"""
    out = {}; v = None
    def put(num, maker, name, sure=False):
        if num in taken or num in out or not name: return
        if not sure and re.search(NOT, name, re.I): return
        out[num] = ((maker + ' ' + name).strip(), drawing(maker, name, models))
    for name, ids in ratbag.items():
        if re.search(NOT, name, re.I): continue
        maker = name.split(' ')[0]; rest = name[len(maker):].strip()
        for i in ids: put(i, maker, rest)
    for name, num in razer.items():
        if 'DONGLE' in name or 'DOCK' in name: continue
        put(num, 'Razer', re.sub(r'\b(Wired|Wireless|Receiver|Alt)\b', '', name.replace('_', ' ').title()).strip())
    t = open(solaar, encoding='utf8').read()
    for m in re.finditer(r'^_D\(\s*(.*?)^\)|^_D\((.*)\)$', t, re.M | re.S):
        d = m[1] or m[2]; n = re.match(r'"([^"]+)"', d.strip())
        if not n or not re.search(r'mouse|trackball|touchpad', n[1] + (re.search(r'kind=.*mouse', d) or [''])[0], re.I) or re.search('keyboard', n[1], re.I): continue
        name = re.sub(r'\b(Wireless|Mouse|Cordless|Laser)\b ?', '', n[1]).strip()
        for k in re.findall(r'(?:wpid|btid|usbid)=\(?([^=]*?)(?:\)|, *\w+=|$)', d, re.S):
            for x in re.findall(r'0x([0-9A-Fa-f]{4})|"([0-9A-Fa-f]{4})"', k): put(0x046d << 16 | int(x[0] or x[1], 16), 'Logitech', name, True)
    for l in open(usbids, encoding='utf8', errors='replace'):
        if l.startswith('C '): break
        if m := re.match(r'([0-9a-f]{4})  (.*)', l): v = (m[1], m[2].strip()); continue
        m = re.match(r'\t([0-9a-f]{4})  (.*)', l)
        if not m or v[0] in CHIPS: continue
        if not re.search(r'mouse|mice|track ?ball|trackman|deathadder|naga|basilisk|viper|lancehead|gaming mouse|optical wheel|^G\d{3}\b|^M\d{3}\b|abyssus|imperator|orbit|slimblade|expert', m[2], re.I): continue
        maker, name = tidy(v, m[2].strip())
        put(int(v[0], 16) << 16 | int(m[1], 16), maker, name)
    t = open(lsusb, encoding='utf8').read(); i = t.index('### Input/mouse (USB)'); used = 0
    for l in t[i:t.index('\n### ', i + 5)].split('\n'):
        if m := re.match(r'\| ([0-9a-f]{4}):([0-9a-f]{4}) \| ([^|]*?) *\| ([^|]*?) *\|', l):
            if m[1] in CHIPS: continue
            maker, name = tidy((m[1], m[3]), m[4]); put(int(m[1], 16) << 16 | int(m[2], 16), maker, name if len(name) > 3 else 'Mouse')
    return out
