#!/usr/bin/env python3
"""Starts the image in a virtual machine and checks that the computer goes straight into the program.
  start_test.py <fortuan-system.img> <out folder> [--deb] [--only start,unplug,power,repair,forgotten]
The image itself is never written to (the machine works on a layer on top). Pictures and result.json go to the out folder.
Without /dev/kvm the machine is slow, so times are not judged there."""
import argparse, json, os, re, shutil, socket, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument('image'); ap.add_argument('out'); ap.add_argument('--only', default='start,unplug,power,repair,forgotten')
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
    def __init__(self, name, entry='fortuan-a', check='fortuan.check'):
        self.name, self.serial = name, f'{out}/{name}.serial.txt'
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
        self.wav = {c: f'{out}/{name}.{c}.wav' for c in ('usb', 'own')}
        self.mon = f'/tmp/{name}-{os.getpid()}.sock'
        self.t0 = time.time()
        self.p = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '3072', '-smp', '4',
            *(['-accel', 'kvm', '-cpu', 'host'] if kvm else ['-accel', 'tcg,thread=multi', '-cpu', 'max']),
            '-drive', 'if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd', '-drive', f'if=pflash,format=raw,file={out}/{name}.vars',
            '-device', 'nvme,drive=d,serial=fortuan', '-drive', f'if=none,id=d,format=qcow2,file={self.disk}',
            '-vga', 'none', '-device', 'virtio-vga,xres=1440,yres=900', '-display', 'none', '-device', 'qemu-xhci,id=x', '-device', 'usb-kbd', '-device', 'usb-tablet',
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
        self.p.wait(); os.remove(self.disk); os.remove(f'{out}/{self.name}.vars')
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
            r = m.wait('sound going on', lambda r: app(r) and (a.deb or r['standin']['sound_blocks'] > b0 + 20), 20)
            check(a.deb or (r.get('standin') or {}).get('sound_blocks', 0) > b0 + 20, 'and it plays there')
            m.say(f'device_add usb-audio,id=zoom,audiodev=usb,bus=x.0')
            r = m.wait('the USB card again', lambda r: any(c['usb'] for c in r['cards']) and app(r) and r['default_card'] == usb[0], 20)
            check(r.get('default_card') == usb[0], 'plugged in again: it is the default again')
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
            check(not ended and r.get('program', '') != '', f"Fortuan {r.get('program')} ran all the time", '; '.join(ended))
            print('      what the program said:'); [print('        ' + l.strip()[:200]) for l in log[-40:]]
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
if 'forgotten' in do and not a.deb:
    m = Machine('forgotten', check='fortuan.check=forgotten')
    try:
        end = time.time() + (45 + 125) * (1 if kvm else 3)
        while time.time() < end and m.p.poll() is None: time.sleep(1)
        off = m.p.poll() is not None
        said = dict(re.findall(r'\bCHECK (\S+) (\w*)', open(m.serial, errors='replace').read(), re.M)); seen['forgotten'] = said
        check(said.get('playing-battery-empty') == 'On', 'while something plays the screen stays on, even with the battery nearly empty', said.get('playing-battery-empty'))
        check(said.get('nothing-in-use') == 'Off', 'nothing in use: the screen goes dark', said.get('nothing-in-use'))
        check(said.get('after-a-note') == 'On', 'a note from a controller brings it back', said.get('after-a-note'))
        check(off and 'still-running' not in said, 'dark and the battery nearly empty: it switches off cleanly')
    finally:
        m.end()
json.dump({'failed': bad, 'kvm': kvm, 'reports': seen}, open(f'{out}/result.json', 'w'), indent=1)
print(f'{len(bad)} failed'); sys.exit(1 if bad else 0)
