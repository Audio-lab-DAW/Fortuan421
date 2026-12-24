#!/usr/bin/env python3
"""Presets of Ballistic can play one of the app's own recorded sounds and hold only its number (acn, bcn under 0; the records are
in native/app/devices/casts.json). The app adds the record when it plays them; the measuring programs here play the instruments
by themselves, so they need it in the preset:
  python3 tools/native-lab/preset_casts.py > /tmp/presets.json     inst_presets.json with the records filled in, for
                                                                   preset_alike, api_inst_presets_check and the like
preset_loudness.py does it by itself."""
import functools
import json
import os
import sys

DEVICES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices')


@functools.lru_cache(None)
def casts():
    with open(os.path.join(DEVICES, 'casts.json'), encoding='utf-8') as f:
        return {c['k']: c for c in json.load(f)}


def filled(kind, p):
    """a preset's settings as an instrument by itself needs them"""
    if kind != 'venom':
        return p
    more = {rec: casts()[p[key]] for key, rec in (('acn', '_casta'), ('bcn', '_castb')) if p.get(key, 0) < 0}
    return {**p, **more} if more else p


if __name__ == '__main__':
    with open(os.path.join(DEVICES, 'inst_presets.json'), encoding='utf-8') as f:
        presets = json.load(f)
    for kind, part in presets.items():
        for p in part.get('list', []):
            p['p'] = filled(kind, p['p'])
    json.dump(presets, sys.stdout, ensure_ascii=False)
