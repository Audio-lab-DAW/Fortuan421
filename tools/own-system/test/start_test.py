#!/usr/bin/env python3
"""Starts the image in a virtual machine and checks that the computer goes straight into the program.
  start_test.py <fortuan-system.img> <out folder> [--deb] [--only start,unplug,power,repair,simple,forgotten,install]
install: the image is a USB stick in a computer whose inside disk is laid out as a Mac's (4096-byte sectors, the Mac's own
start part, a macOS part, a part FORTUAN made in Disk Utility); the installer runs, and the Mac's parts must be the same
byte for byte afterwards; then the computer starts from its inside disk without the stick.
The image itself is never written to (the machine works on a layer on top). Pictures and result.json go to the out folder.
Without /dev/kvm the machine is slow, so times are not judged there."""
import argparse, hashlib, json, os, re, shutil, socket, struct, subprocess, sys, time, uuid, zlib

ap = argparse.ArgumentParser()
ap.add_argument('image'); ap.add_argument('out'); ap.add_argument('--only', default='start,unplug,power,repair,simple,forgotten,install')
ap.add_argument('--drivers', action='store_true', help="the MacBook's drivers are in the image")
ap.add_argument('--deb', action='store_true', help="Fortuan itself is in the image, not the stand-in")
a = ap.parse_args()
image, out = os.path.realpath(a.image), os.path.realpath(a.out)
os.makedirs(out, exist_ok=True)
kvm = os.access('/dev/kvm', os.W_OK)
slow = 1 if kvm else 6
bad, seen = [], {}

def check(ok, what, got=''):
    print(('ok    ' if ok else 'FAIL  ') + what + (f'  ({got})' if got != '' else ''), flush=True)
    if not ok: bad.append(what)

class Machine:
    """A PC with a 4 GB disk, an inside sound chip, a USB sound card and a battery-less power button."""
    def __init__(self, name, entry='fortuan-a', check='fortuan.check', stick=False, inside=(), image=image):
        self.name, self.serial = name, f'{out}/{name}.serial.txt'
        if image is None: return self.run(None, inside)
        self.disk = f'{out}/{name}.qcow2'
        subprocess.run(['qemu-img', 'create', '-q', '-f', 'qcow2', '-b', image, '-F', 'raw', self.disk, '4G'], check=True)
        # the start line gets "fortuan.check" and a serial port: on a copy of the start part, never in the image
        efi = f'{out}/{name}.efi'
        with open(image, 'rb') as f, open(efi, 'wb') as o:
            f.seek(1 << 20); o.write(f.read(384 << 20))
        conf = subprocess.run(['mtype', '-i', efi, f'::loader/entries/{entry}.conf'], check=True, capture_output=True, text=True).stdout
        conf = re.sub(r'^options (.*?)\s*$', r'options \1 ' + check + ' console=tty0 console=ttyS0', conf, flags=re.M)
        t = f'{out}/{name}.conf'
        open(t, 'w').write(conf); subprocess.run(['mcopy', '-o', '-i', efi, t, f'::loader/entries/{entry}.conf'], check=True)
        open(t, 'w').write('macaddr=00:90:4c:0d:f4:3e\nboardtype=0x61b\n'); subprocess.run(['mcopy', '-o', '-i', efi, t, '::fortuan/brcmfmac43602-pcie.txt'], check=True)  # not the real one
        if entry != 'fortuan-a':
            open(t, 'w').write(f'default {entry}.conf\ntimeout 0\n'); subprocess.run(['mcopy', '-o', '-i', efi, t, '::loader/loader.conf'], check=True)
        subprocess.run(['qemu-io', '-f', 'qcow2', '-c', f'write -q -s {efi} 1M 384M', self.disk], check=True)
        os.remove(efi); os.remove(t)
        shutil.copy('/usr/share/OVMF/OVMF_VARS_4M.fd', f'{out}/{name}.vars')
        self.run(stick, inside)
    def run(self, stick, inside):
        """stick: the image is a USB stick (None: there is no image). inside: [(file, serial)], inside disks with 4096-byte sectors."""
        name = self.name
        if stick is None: self.disk = None
        first = (['-device', 'usb-storage,drive=d,bus=x.0,removable=on,bootindex=1'] if stick else ['-device', 'nvme,drive=d,serial=fortuan']) + ['-drive', f'if=none,id=d,format=qcow2,file={self.disk}'] if self.disk else []
        for i, (file, serial) in enumerate(inside):
            first += ['-device', f'nvme,drive=m{i},serial={serial},logical_block_size=4096,physical_block_size=4096' + (',bootindex=1' if not self.disk else ''), '-drive', f'if=none,id=m{i},format=raw,file={file}']
        if not os.path.exists(f'{out}/{name}.vars'): shutil.copy('/usr/share/OVMF/OVMF_VARS_4M.fd', f'{out}/{name}.vars')
        self.wav = {c: f'{out}/{name}.{c}.wav' for c in ('usb', 'own')}
        self.mon = f'/tmp/{name}-{os.getpid()}.sock'
        self.t0 = time.time()
        self.p = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '3072', '-smp', '4',
            *(['-accel', 'kvm', '-cpu', 'host'] if kvm else ['-accel', 'tcg,thread=multi', '-cpu', 'max']),
            '-drive', 'if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd', '-drive', f'if=pflash,format=raw,file={out}/{name}.vars',
            '-vga', 'none', '-device', 'virtio-vga,xres=1440,yres=900', '-display', 'none', '-device', 'qemu-xhci,id=x', *first, '-device', 'usb-kbd', '-device', 'usb-tablet',
            '-audiodev', f'wav,id=own,path={self.wav["own"]}', '-device', 'intel-hda', '-device', 'hda-output,audiodev=own',
            '-audiodev', f'wav,id=usb,path={self.wav["usb"]}', '-device', 'usb-audio,id=zoom,audiodev=usb,bus=x.0',
            '-serial', f'file:{self.serial}', '-monitor', f'unix:{self.mon},server,nowait', '-nic', 'none'],
            stdout=open(f'{out}/{name}.qemu.txt', 'w'), stderr=subprocess.STDOUT)
    def say(self, line):
        s = socket.socket(socket.AF_UNIX); s.settimeout(10); s.connect(self.mon)
        s.recv(4096); s.sendall((line + '\n').encode()); time.sleep(0.4)
        r = s.recv(65536).decode(errors='replace'); s.close(); return r
    def report(self):
        if not os.path.exists(self.serial): return None
        lines = [l for l in open(self.serial, errors='replace').read().split('\n')[:-1] if 'REPORT {' in l]
        for l in reversed(lines):
            try: return json.loads(l[l.index('{'):])
            except ValueError: pass
        return None
    def wait(self, what, ok, seconds):
        end = time.time() + seconds * slow; r = None
        while time.time() < end and self.p.poll() is None:
            r = self.report()
            if r and ok(r): return r
            time.sleep(1)
        print(f'      gave up waiting: {what}; last report: {json.dumps(r)}')
        return r or {}
    def picture(self, name, middle=False):
        """A picture of the screen. middle: how much of its middle is as light as the menu."""
        ppm = f'{out}/{name}.ppm'
        self.say(f'screendump {ppm}'); time.sleep(1.5)
        subprocess.run(['convert', ppm, f'{out}/{name}.png'], check=True); os.remove(ppm)
        if not middle: return f'{out}/{name}.png'
        b = subprocess.run(['convert', f'{out}/{name}.png', '-gravity', 'center', '-crop', '200x100+0+0', '+repage', '-depth', '8', 'rgb:-'], check=True, capture_output=True).stdout
        px = [b[i:i + 3] for i in range(0, len(b), 3)]
        return sum(min(p) > 200 for p in px) / len(px)
    def end(self):
        if self.p.poll() is None: self.p.kill()
        self.p.wait(); os.remove(f'{out}/{self.name}.vars')
        if self.disk: os.remove(self.disk)
        if os.path.exists(self.mon): os.remove(self.mon)

def loud(path):  # QEMU leaves the wav's length at 0 when it is stopped hard: read the samples as they are
    import array
    b = open(path, 'rb').read()[44:]
    s = array.array('h', b[:len(b) // 2 * 2])
    return max((abs(v) for v in s), default=0)

do = a.only.split(',')
if {'start', 'unplug', 'power'} & set(do):
    m = Machine('start')
    try:
        app = lambda r: r.get('session') == 'active' and r.get('xorg') and ((a.deb and r.get('program_up', -1) >= 8 * slow) or ((r.get('standin') or {}).get('frames', 0) > 60 and r['standin']['sound_open']))
        r = m.wait('the program on the screen with sound', app, 60)
        took = time.time() - m.t0; seen['start'] = r; s = r.get('standin') or {}
        if not a.deb and s.get('width') != s.get('screen_width'):   # the report can be a moment older than the window's last size
            r = m.wait('the window at its full size', lambda r: app(r) and r['standin'].get('width') == r['standin'].get('screen_width'), 10) or r; s = r.get('standin') or {}
        check(bool(r) and app(r), 'it starts straight into the program, with sound', f'{took:.0f} s' + ('' if kvm else ' without KVM'))
        if kvm: check(took < 45, 'within 45 s', f'{took:.0f} s')
        if not a.deb: check(s.get('width') == s.get('screen_width') and s.get('height') == s.get('screen_height'), 'the window fills the screen', f"{s.get('width')} x {s.get('height')}")
        check(r.get('realtime_kernel') is True, 'the kernel is a real-time one', r.get('kernel'))
        if not a.deb: check(s.get('realtime') is True, 'the sound thread has real time')
        check(r.get('root') == 'overlay' and r.get('system_locked') is True, 'the system part is locked')
        check(r.get('failed') == '', 'no service failed', r.get('failed'))
        check(r.get('awake') is True, 'fortuan-awake runs')
        check(r.get('can_suspend') in ('no', 'na') and r.get('can_hibernate') in ('no', 'na'), 'the computer cannot sleep', f"suspend {r.get('can_suspend')}, hibernate {r.get('can_hibernate')}")
        usb = [c['id'] for c in r.get('cards', []) if c['usb']]
        check(len(usb) == 1 and r.get('default_card') == usb[0], 'the USB sound card is the default', f"{r.get('default_card')} of {[c['id'] for c in r.get('cards', [])]}")
        check(all(int(x.rsplit(':', 1)[1]) == 80 for x in r.get('irq_first', '').split(',') if x) and r.get('irq_first', '') != '', "sound and USB interrupts come first", r.get('irq_first'))
        check(r.get('session_type') == 'x11,no,yes' or r.get('session_type') == 'no,x11,yes', 'the session is the one in front of the computer (the Touch Bar asks for that)', r.get('session_type'))
        check(r.get('wifi_file') is True, 'the Wi-Fi file goes from the stick to where the kernel looks')
        if a.drivers:
            fits = dict(re.findall(r'CHECK driver-(\S+) (\w*)', open(m.serial, errors='replace').read()))
            check(len(fits) == 3 and set(fits.values()) == {'fits'}, "the MacBook's drivers fit this kernel", fits)
        p = m.picture('1-started')
        colours = int(subprocess.run(['identify', '-format', '%k', p], capture_output=True, text=True).stdout or 0)
        check(colours > (200 if a.deb else 2), 'there is a picture on the screen', f'{colours} colours')
        if a.deb:
            m.say('sendkey esc'); time.sleep(slow); m.say('sendkey spc')   # Play
            r = m.wait('Play', lambda r: r.get('playing_on') not in ('', None), 15)
            check(usb and r.get('playing_on') == usb[0], 'Space plays, through the USB sound card', r.get('playing_on')); time.sleep(slow); m.picture('1-playing')
        if 'unplug' in do and usb:
            m.say('device_del zoom')
            r = m.wait('the inside sound', lambda r: not any(c['usb'] for c in r['cards']) and app(r) and r['default_card'] not in ('', usb[0]), 20)
            b0 = (r.get('standin') or {}).get('sound_blocks', 0)
            check(r.get('default_card') not in ('', None, usb[0]), "USB card pulled out: the computer's own sound takes over", r.get('default_card'))
            r3 = m.wait('the sign in the corner', lambda r: 'unplugged' in r.get('notice', ''), 10)
            time.sleep(slow); p = m.picture('3-unplugged')
            w = int(subprocess.run(['identify', '-format', '%w', p], capture_output=True, text=True).stdout)
            # the corner where the sign stands: nearly black ground, light letters on it
            corner = subprocess.run(['convert', p, '-crop', f'200x24+{w - 230}+14', '+repage', '-colorspace', 'Gray', '-format', '%[fx:mean] %[fx:maxima]', 'info:'], capture_output=True, text=True).stdout.split()
            check('unplugged' in r3.get('notice', '') and len(corner) == 2 and float(corner[0]) < 0.35 and float(corner[1]) > 0.7, 'and a sign in the corner says that the USB sound card is unplugged', f"{r3.get('notice')}; corner {' '.join(corner)}")
            r = m.wait('sound going on', lambda r: app(r) and (a.deb or r['standin']['sound_blocks'] > b0 + 20), 20)
            check(a.deb or (r.get('standin') or {}).get('sound_blocks', 0) > b0 + 20, 'and it plays there')
            m.say(f'device_add usb-audio,id=zoom,audiodev=usb,bus=x.0')
            r = m.wait('the USB card again', lambda r: any(c['usb'] for c in r['cards']) and app(r) and r['default_card'] == usb[0], 20)
            if 'unplugged' in r.get('notice', ''): time.sleep(3 * slow); r = m.report()
            check(r.get('default_card') == usb[0] and r.get('notice', '') == '', 'plugged in again: it is the default again, the sign is gone', r.get('notice', ''))
            if a.deb:   # told, not counted yet: whether Fortuan itself comes back to the card
                r2 = m.wait('Fortuan back on the USB card', lambda r: r.get('playing_on') == usb[0], 12)
                print(f"seen  plugged in again: Fortuan plays through {(r2 or {}).get('playing_on') or 'nothing'} (wanted: {usb[0]})", flush=True)
            seen['unplug'] = r; time.sleep(5 * slow)
        if 'power' in do:
            m.say('system_powerdown')
            r = m.wait('the menu', lambda r: r['windows'] == 'menu', 20)
            check(r.get('windows') == 'menu', 'the power button asks')
            end = time.time() + 15 * slow; share = 0
            while share < 0.5 and time.time() < end: time.sleep(2); share = m.picture('2-power-button', middle=True)
            check(share >= 0.5, 'its menu stands in the middle of the screen, drawn', f'{share:.0%}')
            check(m.p.poll() is None and m.report().get('session') == 'active', 'and does not switch off by itself')
            m.say('sendkey esc'); time.sleep(3)
        if a.deb:
            log = re.findall(r'LOG (.*)', open(m.serial, errors='replace').read())
            ended = [l for l in log if l.startswith('Fortuan ended')]
            check(not ended and r.get('program', '') != '', f"Fortuan {r.get('program')} ({r.get('program_from') or 'from a file'}) ran all the time", '; '.join(ended))
            print('      what the program said:'); [print('        ' + l.strip()[:200]) for l in log[-40:]]
            print('      the sound cards in the first seconds, in tenths (card:state:process):')
            for l in re.findall(r'TRACE (.*)', open(m.serial, errors='replace').read()): print('        ' + l.strip()[:230])
            print('      who held which sound card, report by report (card:state:process; Fortuan is process ' + str(r.get('program_pid')) + '):')
            last = None
            for l in open(m.serial, errors='replace').read().split('\n'):
                if 'REPORT {' not in l: continue
                try: j = json.loads(l[l.index('{'):])
                except ValueError: continue
                now = (j.get('sound_held'), j.get('default_card'))
                if now != last: print(f"        {j.get('up')} s: held {now[0] or 'by nobody'}; default {now[1]}"); last = now
    finally:
        m.end()
    if not a.deb: check(loud(m.wav['usb']) > 300, 'the tone came out of the USB sound card', loud(m.wav['usb']))
    if 'unplug' in do and not a.deb: check(loud(m.wav['own']) > 30, "and out of the computer's own sound while it was unplugged", loud(m.wav['own']))
if 'repair' in do:
    m = Machine('repair', 'fortuan-repair')
    try:
        r = m.wait('the start', lambda r: r.get('up', 0) > 0 and r['session'] != 'activating', 60); seen['repair'] = r
        time.sleep(5 * slow); m.picture('3-repair')
        check(r.get('session') == 'inactive' and r.get('xorg') is False, 'Repair starts a terminal and not the program', r.get('session'))
    finally:
        m.end()
if 'simple' in do:
    m = Machine('simple', 'fortuan-simple')   # the entry for a screen that stays dark: no graphics driver, the picture the firmware set up
    try:
        ok = lambda r: r.get('session') == 'active' and r.get('xorg') and ((a.deb and r.get('program_up', -1) >= 8 * slow) or (r.get('standin') or {}).get('frames', 0) > 20)
        r = m.wait('the program with the simple picture', ok, 90); seen['simple'] = r
        check(bool(r) and ok(r), '"Simple picture" in the start menu brings the program up without a graphics driver', r.get('graphics'))
        time.sleep(3 * slow); m.picture('6-simple-picture')
    finally:
        m.end()
if 'forgotten' in do and not a.deb:
    m = Machine('forgotten', check='fortuan.check=forgotten')
    try:
        end = time.time() + (45 + 140) * (1 if kvm else 3)
        while time.time() < end and m.p.poll() is None: time.sleep(1)
        off = m.p.poll() is not None
        said = dict(re.findall(r'\bCHECK (\S+) (\w*)', open(m.serial, errors='replace').read(), re.M)); seen['forgotten'] = said
        check(said.get('playing-battery-empty') == 'On', 'while something plays the screen stays on, even with the battery nearly empty', said.get('playing-battery-empty'))
        check(said.get('notice-low') == 'Battery_3_plug_in_the_charger', 'battery low: the sign in the corner says so', said.get('notice-low'))
        check(said.get('notice-out') == 'Battery_60_', 'charger out: a small sign with the percent stays', said.get('notice-out'))
        check(said.get('notice-charging') == 'gone', 'charger back: the sign leaves', said.get('notice-charging'))
        check(said.get('nothing-in-use') == 'Off', 'nothing in use: the screen goes dark', said.get('nothing-in-use'))
        check(said.get('after-a-note') == 'On', 'a note from a controller brings it back', said.get('after-a-note'))
        check(off and 'still-running' not in said, 'dark and the battery nearly empty: it switches off cleanly')
    finally:
        m.end()

SS = 4096   # a Mac's inside disk counts in sectors of 4096 bytes
APFS, ESP, DATA = '7C3457EF-0000-11AA-AA11-00306543ECAC', 'C12A7328-F81F-11D2-BA4B-00A0C93EC93B', 'EBD0A0A2-B9E5-4433-87C0-68B6B72699C7'
def fat(path, mb, label, files):
    """A FAT part as macOS makes it, with these files in it."""
    with open(path, 'wb') as f: f.truncate(mb << 20)
    subprocess.run(['mkfs.vfat', '-S', str(SS), '-F', '32', '-n', label, path], check=True, stdout=subprocess.DEVNULL)
    for name, data in files.items():
        d = ''
        for part in name.split('/')[:-1]:
            d += '/' + part; subprocess.run(['mmd', '-D', 's', '-i', path, '::' + d], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        open(path + '.f', 'wb').write(data); subprocess.run(['mcopy', '-i', path, path + '.f', '::/' + name], check=True); os.remove(path + '.f')
def mac_disk(path, gb, parts):
    """A disk with a list of parts as Apple writes it: the list in sectors 2 to 5, the first part at sector 6.
    parts: [(megabytes or None for the rest, type, name, file with its contents or None)]. Gives [(first byte, bytes)]."""
    total = (gb << 30) // SS; lba = 6; rows = []; where = []
    with open(path, 'wb') as f:
        f.truncate(gb << 30)
        for mb, kind, name, src in parts:
            n = (mb << 20) // SS if mb else total - 5 - lba
            rows.append(uuid.UUID(kind).bytes_le + uuid.uuid4().bytes_le + struct.pack('<QQQ', lba, lba + n - 1, 0) + name.encode('utf-16-le').ljust(72, b'\0'))
            where.append((lba * SS, n * SS))
            if src:
                with open(src, 'rb') as g:   # only what is not empty is written, the file stays small
                    at = 0
                    while True:
                        b = g.read(1 << 20)
                        if not b: break
                        if b.count(0) != len(b): f.seek(lba * SS + at); f.write(b)
                        at += len(b)
            lba += n
        table = b''.join(rows).ljust(128 * 128, b'\0'); guid = uuid.uuid4().bytes_le
        def header(me, other, entries):
            h = struct.pack('<8sIIIIQQQQ16sQIII', b'EFI PART', 0x10000, 92, 0, 0, me, other, 6, total - 6, guid, entries, 128, 128, zlib.crc32(table))
            h = h[:16] + struct.pack('<I', zlib.crc32(h)) + h[20:]
            return h.ljust(SS, b'\0')
        mbr = bytearray(SS); mbr[446:462] = struct.pack('<B3sB3sII', 0, b'\0\2\0', 0xEE, b'\xff\xff\xff', 1, min(total - 1, 0xFFFFFFFF)); mbr[510:512] = b'\x55\xaa'
        f.seek(0); f.write(mbr); f.write(header(1, total - 1, 2)); f.write(table)
        f.seek((total - 5) * SS); f.write(table); f.write(header(total - 1, 1, total - 5))
    return where
def mark(path, at, n):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        f.seek(at)
        while n > 0:
            b = f.read(min(n, 4 << 20)); h.update(b); n -= len(b)
    return h.hexdigest()

if 'install' in do and not a.deb:
    t = f'{out}/part'
    fat(t + '.efi', 300, 'EFI', {'EFI/APPLE/EMBEDDEDOS/FDRData': os.urandom(300000), 'EFI/APPLE/EMBEDDEDOS/combined.memboot': os.urandom(3 << 20), 'EFI/APPLE/EXTENSIONS/Firmware.scap': os.urandom(1 << 20)})
    with open(t + '.macos', 'wb') as f:   # stands for macOS: nobody here can read it, it only has to stay the same
        f.truncate(900 << 20)
        for at in (0, 100 << 20, 450 << 20, (900 << 20) - (16 << 20)): f.seek(at); f.write(os.urandom(16 << 20))
    mac_os_droppings = {'.fseventsd/fseventsd-uuid': b'1', '.Spotlight-V100/VolumeConfiguration.plist': b'x', '._.DS_Store': b'x'}
    fat(t + '.fortuan', 13 << 10, 'FORTUAN', mac_os_droppings)
    fat(t + '.files', 300, 'FORTUAN', {**mac_os_droppings, 'My songs/first.wav': b'RIFF'})
    fat(t + '.small', 300, 'FORTUAN', {})
    two = [(300, ESP, 'EFI System Partition', t + '.efi'), (900, APFS, '', t + '.macos')]
    mac = f'{out}/mac.img'
    where = mac_disk(mac, 16, two + [(None, DATA, '', t + '.fortuan')])
    mac_disk(f'{out}/files.img', 2, two + [(None, DATA, '', t + '.files')])
    mac_disk(f'{out}/two.img', 2, two + [(300, DATA, '', t + '.small'), (None, DATA, 'FORTUAN', t + '.small')])
    mac_disk(f'{out}/none.img', 2, two)
    for x in ('efi', 'macos', 'fortuan', 'files', 'small'): os.remove(f'{t}.{x}')
    before = [mark(mac, *w) for w in where[:2]] + [mark(mac, 2 * SS, 256)]; others = {x: mark(f'{out}/{x}.img', 0, 2 << 30) for x in ('files', 'two', 'none')}
    m = Machine('install', check='fortuan.check=install', stick=True, inside=[(mac, 'mac')] + [(f'{out}/{x}.img', x) for x in ('files', 'two', 'none')])
    try:
        end = time.time() + 240 * (1 if kvm else 6); said = {}; shown = False; share = 0
        while time.time() < end and m.p.poll() is None:
            time.sleep(2); text = open(m.serial, errors='replace').read() if os.path.exists(m.serial) else ''
            said = dict(re.findall(r'\bCHECK (\S+) (\w*)', text))
            if 'dialog' in said and not shown:
                until = time.time() + 20 * slow; share = 0
                while share < 0.5 and time.time() < until: time.sleep(2); share = m.picture('4-install-question', middle=True)
                shown = True; m.say('sendkey esc')
        text = open(m.serial, errors='replace').read(); seen['install'] = said
        for l in re.findall(r'LOG ((?:files|two|none|look|go|update): .*)', text): print('      ' + l.strip()[:230])
        for x, why in (('files', 'has files in its part FORTUAN'), ('two', 'has two parts FORTUAN'), ('none', 'has no part FORTUAN')):
            check(said.get(f'refuse-{x}') == '10' and said.get(f'refuse-go-{x}') == '10' and mark(f'{out}/{x}.img', 0, 2 << 30) == others[x], f'a disk that {why} is refused and not one byte of it changes', said.get(f'refuse-{x}'))
        check(said.get('look') == '0' and said.get('dialog') == 'shown' and share >= 0.5, 'the empty part FORTUAN of a Mac disk is found and the question is on the screen', f'{share:.0%}')
        check(said.get('wrong-plan') == '10', 'nothing happens without the plan that was shown')
        check(said.get('go') == '0', 'the installer finishes', said.get('go'))
        check(said.get('look-again') == 'there' and said.get('update') == '0', 'an update of the installed Fortuan finishes, too', f"{said.get('look-again')}, {said.get('update')}")
        check(m.p.poll() is not None, 'and the computer switches off after it')
    finally:
        m.end()
    after = [mark(mac, *w) for w in where[:2]]
    check(after[0] == before[0], "the Mac's own start part is the same, byte for byte (the Touch Bar chip's software lives there)")
    check(after[1] == before[1], 'the macOS part is the same, byte for byte')
    check(mark(mac, 2 * SS, 256) == before[2], 'their two lines in the list of parts are the same, byte for byte')
    with open(mac, 'rb') as f: f.seek(2 * SS); rows = [f.read(128) for _ in range(128)]
    names = [r[56:].decode('utf-16-le').rstrip('\0') for r in rows if r[:16] != bytes(16)]
    check(names[2:] == ['FORTUAN-START', 'Fortuan'] and len(names) == 4, "FORTUAN became a start part and Fortuan's own part", ', '.join(n or '(no name)' for n in names))
    m = Machine('installed', inside=[(mac, 'mac')], image=None)
    try:
        ok = lambda r: r.get('session') == 'active' and r.get('xorg') and (r.get('standin') or {}).get('frames', 0) > 60 and r['standin']['sound_open']
        r = m.wait('the program, started from the inside disk', ok, 90); seen['installed'] = r
        said = dict(re.findall(r'\bCHECK (\S+) (\w*)', open(m.serial, errors='replace').read()))
        check(bool(r) and ok(r) and said.get('started-from') == 'nvme', 'without the stick, the computer starts Fortuan from its inside disk', said.get('started-from'))
        check(said.get('song-kept') == 'yes', 'a song made on the stick came along')
        check(r.get('failed') == '', 'no service failed there', r.get('failed'))
        m.picture('5-from-the-inside-disk')
    finally:
        m.end()
    for x in ('mac', 'files', 'two', 'none'): os.remove(f'{out}/{x}.img')
json.dump({'failed': bad, 'kvm': kvm, 'reports': seen}, open(f'{out}/result.json', 'w'), indent=1)
print(f'{len(bad)} failed'); sys.exit(1 if bad else 0)
