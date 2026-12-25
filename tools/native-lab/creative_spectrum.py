#!/usr/bin/env python3
"""The spectrum devices of 25 Dec 2026 (Talavera, Chimera, Dune): their built-in sounds, dials and presets.

    python3 tools/native-lab/creative_spectrum.py

Writes native/engine/core/tala_sets.inc (Talavera's tile sets: presets of our own instruments, with the notes that are
played) and puts the devices into native/app/devices/catalog.json. Run it again after a change; it replaces its own entries only.
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CATALOG = os.path.join(ROOT, 'native/app/devices/catalog.json')

# ---- Talavera's tile sets: instrument, preset, notes, seconds per note
SETS = {
'bells': [
    ('fm6','bell',[60,67,72,79,86,93],1.0),
    ('fm6','m_crystal',[64,71,76,84],1.0),
    ('perc','glock',[72,77,81,88],.7),
    ('rmat','churchbell',[48,55,62],1.6),
    ('perc','crystal',[69,74,83],.9),
    ('mlth','glasschimes',[65,70,78,90],.9),
    ('perc','m_triangle',[84],.8),
    ('fm6','m_musicbox',[67,73,80,87],.6)],
'choir': [
    ('venom','p_choir',[48,55,60,64,67,72],1.5),
    ('growl','m_vox',[50,57,62,69],1.0),
    ('growl','oo2ah',[45,52],1.6),
    ('plant','choirpad',[53,58,65,70],1.4),
    ('fila','m_airpad',[60,67],1.3),
    ('growl','m_choir',[47,54,61,66],1.2)],
'growls': [
    ('growl','yoi',[33,38,45],1.0),
    ('growl','robot',[36,41,48],1.0),
    ('growl','talkbox',[43,52,60],.9),
    ('venom','b_formant',[31,40],1.0),
    ('growl','tear',[35,47],1.0),
    ('venom','b_metal',[29,42],.9),
    ('growl','neuro',[33,45],1.0),
    ('acid','squelch',[34,39,46,51],.6),
    ('growl','screech',[50,57],.8)],
'drums': [
    ('kick',p,[36],.45) for p in ('n_909','psyzap','house','t808k')]+[('zsnare',p,[38],.35) for p in ('t909','n_909','jungle','brush','rim')]+[('zclap',p,[39],.35) for p in ('c909','snap')]+[('zhat',p,[42],.25) for p in ('c909','tick','psyc','shk','trap')]+[('zhat','o909',[42],.5),
    ('zhat','ride',[42],.6)]+[('ztom',p,[41,48],.4) for p in ('t808','bongo','conga','timb')]+[('perc',p,[60,67],.25) for p in ('block','clave')]+[('perc','m_cowbell',[62],.3),
    ('latt','m_tamb',[60],.4)],
'strings': [
    ('fila','bowedcello',[36,43,48,53],1.5),
    ('fila','m_violin',[57,62,69,76],1.3),
    ('fila','m_section',[48,55,60,67],1.4),
    ('fila','glassbow',[64,72],1.4),
    ('fila','m_bridge',[50,59],1.2)],
'plucks': [
    ('fila','nylonpluck',[40,47,52,59,64,71],.8),
    ('rmat','m_harp',[55,62,69,76],.8),
    ('fila','steelharp',[43,57,66,74],.8),
    ('pno','studiogrand',[36,48,53,60,67,77,84],.8),
    ('perc','m_koto',[58,65,72],.7),
    ('fila','m_pizz',[45,56,63],.5)],
'wood': [
    ('perc','marimba',[45,52,57,64,69,76],.6),
    ('perc','xylo',[72,79,84,91],.4),
    ('perc','block',[60,66,72],.3),
    ('perc','logdrum',[40,47,55],.5),
    ('perc','m_balafon',[50,59,66,74],.5),
    ('perc','clave',[78],.3),
    ('rmat','woodblock',[62,70],.35),
    ('mlth','woodenbox',[43,53],.5),
    ('perc','psyblip',[60,72],.3)],
'keys': [
    ('perc','kalimba',[52,57,64,69,76,81],.6),
    ('perc','handpan',[45,52,57,62],.7),
    ('perc','m_tongue',[48,55,60,67],.6),
    ('rmat','m_celesta',[72,79,84],.6),
    ('fm6','tine',[41,48,53,60,65],.6),
    ('mlth','tinepiano',[50,59,66,74],.6),
    ('perc','vibes',[58,63,70,77],.7),
    ('fm6','m_kalimba',[62,71,78,86],.5)],
'muted': [
    ('fila','m_pizz',[40,45,52,57,64,69],.4),
    ('fila','m_funk',[43,50,55,62,67],.4),
    ('mlth','n_strmute',[47,54,59,66],.4),
    ('perc','m_mute',[48,60,65,72],.4),
    ('fila','m_banjo',[56,61,68,73,80],.5),
    ('mlth','n_strshort',[42,49,58,70],.4),
    ('perc','m_koto',[63,75,82],.5),
    ('perc','pizz',[51,60,71,76],.4)],
'metal': [
    ('latt','springplate',[40,52],1.4),
    ('latt','clangplate',[45,57],1.2),
    ('latt','chainhit',[50,62],.9),
    ('mlth','m_slam',[45],1.2),
    ('rmat','m_anvil',[55,67],.8),
    ('rmat','m_lid',[50],.9),
    ('latt','m_cymbal',[60],1.4),
    ('fm6','metal',[48,60],.8),
    ('rmat','psymetaltick',[72,84],.4),
    ('rmat','gongbloom',[38],2.),
    ('mlth','springrattle',[52],1.2)],
'creatures': [
    ('growl','door',[45,52],1.2),
    ('growl','chair',[40,50],1.2),
    ('growl','rubber',[55,64],1.0),
    ('growl','foghorn',[33],1.4),
    ('growl','forest',[43,55],1.0),
    ('venom','f_alien',[50,62],1.4),
    ('growl','m_whistle',[69,76],.9),
    ('growl','m_scrape',[45],1.0),
    ('acid','zap',[57,69],.6),
    ('growl','m_alarm',[60],1.0)],
'air': [
    ('fila','breathflute',[60,67,72,79],1.2),
    ('rmat','m_bottle',[53,60,65],1.0),
    ('mlth','breathtube',[48,55,64],1.2),
    ('rmat','m_windbell',[60,72],1.4),
    ('plant','air',[60],1.6),
    ('mlth','m_flute',[62,74],1.1),
    ('sampler','rain',[60],1.4),
    ('fila','m_panflute',[69,76],1.0)],
}

PITCHED = {'bells', 'choir', 'growls', 'strings', 'plucks', 'wood', 'keys', 'muted', 'metal', 'creatures', 'air'}


def write_sets():
    out = ['// Made by tools/native-lab/creative_spectrum.py: Talavera\'s built-in tile sets. {set, pitched, instrument, seconds per note,',
           '// notes, how many, the preset}', '']
    presets = json.load(open(os.path.join(ROOT, 'native/app/devices/inst_presets.json'), encoding='utf-8'))
    for name, parts in SETS.items():
        for typ, pre, notes, sec in parts:
            p = next(q for q in presets[typ]['list'] if q['id'] == pre)['p']
            js = json.dumps(p, separators=(',', ':'), ensure_ascii=True)
            out.append('{"%s", %s, "%s", %.2ff, {%s}, %d, R"~(%s)~"},' % (name, 'true' if name in PITCHED else 'false', typ, sec,
                       ', '.join(str(n) for n in notes), len(notes), js))
    path = os.path.join(ROOT, 'native/engine/core/tala_sets.inc')
    open(path, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
    print('tala_sets.inc:', sum(len(x) for x in out), 'bytes')



# ---- Chimera's animals: their parts (as SETS) and what they play in eight beats: beat, part, steps in the song's notes above the
# part's first note (None: as it is), length in beats, loudness
ANIMALS = {
'speak': ([('growl','talkbox',[41,45,48,53],1.1), ('growl','oo2ah',[41,45,48,53],1.1), ('growl','yoi',[41,45,48,53],1.1)],
          [(0,0,0,.9,1), (1,1,0,.4,.8), (1.5,2,1,.45,.9), (2,0,2,.9,1), (3,2,1,.45,.9), (3.5,1,0,.45,.8), (4,1,0,1.4,1), (5.5,0,1,.45,.9), (6,2,0,.7,1), (6.75,0,-1,.2,.7), (7,1,-1,.9,.9)]),
'choir': ([('venom','p_choir',[48,52,55,60,64,67],3.2)],
          [(0,0,0,3.9,.8), (0,0,2,3.9,.8), (0,0,4,3.9,.8), (4,0,1,3.9,.8), (4,0,3,3.9,.8), (4,0,5,3.9,.8)]),
'beast': ([('growl','neuro',[33,38,43],1.6), ('growl','tear',[33,38,43],1.4), ('growl','screech',[45,50],1.0)],
          [(0,0,0,1.4,1), (1.5,1,0,.45,.9), (2.5,1,1,.9,.9), (3.5,2,0,.45,.8), (4,0,0,.9,1), (5,1,0,.9,1), (6,2,2,.4,.7), (6.5,0,-1,1.4,1)]),
'drums': ([('kick','n_909',[36],.45), ('zsnare','n_909',[38],.4), ('zhat','c909',[42],.25), ('zhat','o909',[42],.4), ('perc','m_conga',[60],.35)],
          [(b,0,None,.9,1) for b in (0,2.5,4,6.5)]+[(b,1,None,.9,.9) for b in (1,3,5,7)]+[(b/2,2,None,.4,.35+.2*(b%2==0)) for b in range(16) if b!=15]+[(7.5,3,None,.45,.5), (3.75,4,None,.2,.6), (6,4,None,.4,.6)]),
'bells': ([('fm6','bell',[60,65,70,75,80],1.6)],
          [(i*.5,0,d,1.4,1-.25*(i%2)) for i,d in enumerate((0,2,4,7,5,4,2,4, 1,3,5,8,7,5,3,1))]),
'robot': ([('growl','talkbox',[41,45,48,53],.5), ('growl','robot',[41,45,48],.5), ('growl','yoi',[41,48],.6)],
          [(0,0,0,.45,1), (.75,1,0,.2,.8), (1,0,2,.45,.9), (1.5,2,0,.45,.9), (2.25,1,1,.2,.8), (2.5,0,0,.45,1), (3,0,1,.2,.8), (3.5,2,1,.45,.9),
           (4,1,0,.45,1), (4.75,0,0,.2,.8), (5,0,2,.45,.9), (5.5,2,0,.45,.9), (6,0,3,.45,1), (6.5,1,1,.2,.8), (6.75,1,1,.2,.8), (7,0,0,.7,1)]),
'strings': ([('fila','bowedcello',[43,48,53,58],3.0), ('fila','m_violin',[62,67,72],3.0)],
            [(0,0,0,3.9,1), (0,0,4,3.9,.7), (0,1,2,1.9,.6), (2,1,3,1.9,.6), (4,0,-2,3.9,1), (4,0,2,3.9,.7), (4,1,1,3.9,.6)]),
}
ANIMAL_PITCHED = {'speak', 'choir', 'beast', 'robot', 'bells', 'strings'}


def write_animals():
    out = ['// Made by tools/native-lab/creative_spectrum.py: Chimera\'s animals. Parts: {animal, pitched, instrument, seconds per note, notes,',
           '// how many, the preset}. Calls: {animal, beat, part, steps above the part\'s first note, beats, loudness}', '#ifdef CHIM_PARTS']
    presets = json.load(open(os.path.join(ROOT, 'native/app/devices/inst_presets.json'), encoding='utf-8'))
    for name, (parts, _) in ANIMALS.items():
        for typ, pre, notes, sec in parts:
            js = json.dumps(next(q for q in presets[typ]['list'] if q['id'] == pre)['p'], separators=(',', ':'), ensure_ascii=True)
            out.append('{"%s", %s, "%s", %.2ff, {%s}, %d, R"~(%s)~"},' % (name, 'true' if name in ANIMAL_PITCHED else 'false', typ, sec, ', '.join(str(n) for n in notes), len(notes), js))
    out += ['#endif', '#ifdef CHIM_CALLS']
    for name, (_, calls) in ANIMALS.items():
        out.append(' '.join('{"%s", %.2ff, %d, %s, %.2ff, %.2ff},' % (name, b, i, 'kHit' if d is None else d, n, v) for b, i, d, n, v in calls))
    out.append('#endif')
    open(os.path.join(ROOT, 'native/engine/core/chim_sets.inc'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
    print('chim_sets.inc:', sum(len(x) for x in out), 'bytes')


# ---- the devices in the catalog. dial: key, label, lowest, highest, start, unit, 1 = logarithmic
def dial(k, label, lo, hi, start, unit, log=0):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, start, unit, log]}


def pick(k, label, *opts):
    return {'chk': False, 'k': k, 'l': label, 'o': [list(o) for o in opts]}


NOTE_NAMES = ['C', 'C\u266f', 'D', 'D\u266f', 'E', 'F', 'F\u266f', 'G', 'G\u266f', 'A', 'A\u266f', 'B']


def notes_from(cat):
    """the four choices of song_notes.h, as Keystone has them"""
    k = next(d for d in cat['fx'] if d['type'] == 'kstone')
    scale = next(c for c in k['sel'] if c['k'] == 'scale')
    return [pick('src', 'Notes from', ('song', 'Song key'), ('scale', 'Own scale'), ('chords', 'Chord lane'), ('track', 'MIDI track')),
            pick('root', 'Root', *[(str(i), n) for i, n in enumerate(NOTE_NAMES)]), scale, pick('srcT', 'MIDI track', ('', 'Pick a track'))]


def with_tips(d, tips):
    """every control says what it does"""
    for x in d['p'] + d['sel']:
        x['t'] = tips.get(x['k']) or NOTE_TIPS[x['k']]
    return d


NOTE_TIPS = {
    'src': 'Which notes count as in key: the key of the song, a scale of its own, the chords of the chord lane or the notes of a MIDI track',
    'root': 'The root of its own scale', 'scale': 'Its own scale', 'srcT': 'The track whose notes count'}
TALAVERA_TIPS = {
    'size': 'How long one tile is. Short tiles follow every detail, long ones let you hear what they are made of',
    'layers': 'How many tiles may lie on each other at a time. More come closer to the sound going in',
    'faith': 'How exactly the best tile is taken. Lower, and good ones win by chance too',
    'stick': 'How gladly a tile goes on into the piece that followed it in its own sound, for longer unbroken bits',
    'rhythm': 'How closely the tiles follow the loudness of the sound going in',
    'pitch': 'Tiles this much higher or lower', 'rev': 'How many of the tiles are laid backwards',
    'keep': 'Below this the sound itself stays, so a kick or a bass keeps its weight', 'width': 'How far the tiles stand left and right',
    'seed': 'Another throw of the dice: other tiles where chance decides', 'mix': 'Between the sound itself and the tiles',
    'tiles': 'What the tiles are cut from: a set of ours, your own sounds, another track while it plays, or what this sound was a moment ago',
    'own': 'The sounds of yours that are cut into tiles', 'tune': 'Tiles follow the pitch of the sound, go to the nearest note in key, or stay as they are',
    'sync': 'Tiles laid on the beat instead of by Tile size. Hits get a tile of their own either way',
    'resp': 'Best hears further ahead and chooses better. Quick is late by less, for playing live'}
TALAVERA = dict(size=80, layers=4, faith=100, stick=40, rhythm=100, pitch=0, rev=0, keep=0, width=100, seed=1, mix=100,
                tiles='bells', own='', tune='follow', src='song', root='0', scale='minor', srcT='', sync='off', resp='best')
TALAVERA_PRESETS = [   # Ilja's marks of 25 Dec 2026: woodkit, harpdust and live are good and stay as they are; the five that end in b were so-so
    ('woodkit', 'Drums|Carved out of wood', dict(tiles='wood', size=110, layers=2, stick=0, keep=60)),
    ('mutedkit', 'Drums|A hand on the strings', dict(tiles='muted', size=90, layers=2, stick=0, keep=70)),
    ('handpans', 'Drums|Steel under the fingers', dict(tiles='keys', size=110, layers=2, stick=0, keep=60)),
    ('splinters', 'Drums|Splinters', dict(tiles='wood', size=42, layers=4, stick=0, pitch=12, width=130)),
    ('woodgrid', 'Drums|Wood in sixteenths', dict(tiles='wood', sync='1/16', layers=2, stick=0, keep=80, faith=80)),
    ('harpdust', 'Melody|Harp dust', dict(tiles='plucks', size=48, layers=4, stick=0, pitch=12, width=110)),
    ('kalimba', 'Melody|Thumbs on tin', dict(tiles='keys', size=75, layers=3, stick=0, pitch=12, keep=80)),
    ('banjo', 'Melody|Dry little strings', dict(tiles='muted', size=55, layers=4, stick=0, pitch=12, width=120)),
    ('lowharp', 'Melody|Harp in the cellar', dict(tiles='plucks', size=95, layers=3, stick=0)),
    ('harpgrid', 'Melody|Harp in sixteenths', dict(tiles='plucks', sync='1/16', layers=3, stick=0, pitch=12, keep=120, mix=75)),
    ('carillonb', 'Melody|Carillon', dict(tiles='bells', size=60, layers=3, stick=0, keep=90, mix=60)),
    ('bowedb', 'Melody|Bowed by many', dict(tiles='strings', size=75, layers=4, stick=10, keep=60)),
    ('puzzleb', 'Strange|Wrong puzzle', dict(tiles='creatures', size=60, layers=2, stick=0, faith=70, keep=90, mix=75)),
    ('keydust', 'Subtle|Music box dust', dict(tiles='keys', size=45, layers=4, stick=0, pitch=12, width=130, mix=70)),
    ('groutb', 'Subtle|Fine grout', dict(tiles='plucks', size=30, layers=6, stick=0, width=140, mix=65)),
    ('veilb', 'Subtle|Choir behind it', dict(tiles='choir', size=70, layers=4, stick=20, pitch=12, width=150, mix=35, keep=90)),
    ('live', 'Subtle|Quick hands', dict(tiles='plucks', size=60, layers=3, stick=20, resp='quick', mix=80, keep=100)),
    ('tightmute', 'Subtle|Quick muted hands', dict(tiles='muted', size=60, layers=3, stick=15, resp='quick', mix=80, keep=100)),
]


def talavera(cat):
    return with_tips({
        'color': '#3f6fd8', 'desc': 'Lays the sound again out of small pieces of other sounds: bells, a choir, growls, your own files, another track',
        'group': 'Modulation', 'kind': 'fx', 'midi': False, 'name': 'Talavera',
        'p': [dial('size', 'Tile size', 25, 400, 80, 'ms', 1), dial('layers', 'Layers', 1, 6, 4, 'n'), dial('faith', 'Faithful', 0, 100, 100, '%'),
              dial('stick', 'Sticky', 0, 100, 40, '%'), dial('rhythm', 'Rhythm', 0, 100, 100, '%'), dial('pitch', 'Pitch', -24, 24, 0, 'st'),
              dial('rev', 'Backwards', 0, 100, 0, '%'), dial('keep', 'Keep lows', 0, 600, 0, 'Hz'), dial('width', 'Width', 0, 150, 100, '%'),
              dial('seed', 'Dice', 0, 99, 1, 'n'), dial('mix', 'Mix', 0, 100, 100, '%')],
        'sel': [pick('tiles', 'Tiles', ('bells', 'Bells'), ('choir', 'Choir'), ('growls', 'Growls'), ('drums', 'Drums'), ('strings', 'Strings'),
                     ('plucks', 'Plucks'), ('wood', 'Wood'), ('keys', 'Small keys'), ('muted', 'Muted strings'), ('metal', 'Metal'), ('creatures', 'Creatures'), ('air', 'Air'),
                     ('own', 'My sounds'), ('track', 'Another track'), ('self', 'Its own past')),
                pick('own', 'My sounds', ('', 'Pick sounds')),
                pick('tune', 'Tuning', ('follow', 'Follows the sound'), ('key', 'In key'), ('off', 'As they are'))] + notes_from(cat) +
               [pick('sync', 'Beat', ('off', 'Free'), ('1/64', '1/64'), ('1/32', '1/32'), ('1/24', '1/16 T'), ('1/16', '1/16'), ('1/12', '1/8 T'), ('1/8', '1/8'), ('1/4', '1/4')),
                pick('resp', 'Response', ('best', 'Best (55 ms)'), ('quick', 'Quick (32 ms)'))],
        'presets': [{'id': i, 'name': n, 'v': {**TALAVERA, **v}} for i, n, v in TALAVERA_PRESETS],
        'sec': None, 'tabs': None, 'type': 'tala', 'viz': True, 'start': 'harpdust'}, TALAVERA_TIPS)


CHIMERA_TIPS = {
    'colour': 'Whose colour it has: the vowels, the body and the brightness, from this sound to the second one',
    'rhythm': 'Whose rhythm it has: how loud it is from moment to moment, from this sound to the second one',
    'note': 'Whose notes it plays, from this sound to the second one. On the way every note glides to the nearest one of the other',
    'breath': 'Lets the air, the hiss and the consonants of the second sound through, so words can be understood',
    'size': 'Makes the body it speaks with smaller and higher, or bigger and deeper. The notes stay',
    'detail': 'How finely the colour is taken over: broad strokes or every edge',
    'smooth': 'How slowly the colour may change', 'keep': 'Below this the sound itself stays, so a kick or a bass keeps its weight',
    'mix': 'Between the sound itself and the melted one',
    'tiles': 'The second sound: one of seven we play for you in key and on the beat, or another track',
    'meet': 'Gliding moves the notes from the one to the other, Fading lets one set go while the other comes',
    'resp': 'Best takes the two apart more cleanly. Quick is late by less, for playing live'}
CHIMERA = dict(colour=100, rhythm=100, note=0, breath=40, size=0, detail=80, smooth=0, keep=0, mix=100, tiles='speak', meet='glide', src='song', root='0', scale='minor', srcT='', resp='best')
CHIMERA_PRESETS = [   # Ilja's marks of 25 Dec 2026: pocket, giant, growlgroove, bothsing, mist and live are good and stay as they are; the eight that end in b were so-so
    ('speaksb', 'Voices|Chords that speak', dict(tiles='speak', rhythm=60, breath=60, size=-3, keep=100)),
    ('pocket', 'Voices|Pocket animal', dict(tiles='speak', colour=100, rhythm=60, size=7, breath=60)),
    ('giant', 'Voices|Giant behind the wall', dict(tiles='speak', colour=100, rhythm=45, size=-9, breath=0, smooth=40)),
    ('whisper', 'Voices|It whispers', dict(tiles='speak', rhythm=60, size=3, breath=100, keep=100, mix=80)),
    ('insideb', 'Voices|A choir inside', dict(tiles='choir', colour=75, rhythm=30, note=30, meet='fade', size=3, breath=60, mix=75)),
    ('robotkey', 'Rhythm|Robot on the beat', dict(tiles='robot', rhythm=65, breath=55, keep=100)),
    ('bigrobot', 'Rhythm|Big slow machine', dict(tiles='robot', rhythm=55, breath=20, size=-7, smooth=30, keep=80)),
    ('growlgroove', 'Rhythm|Growling groove', dict(tiles='beast', colour=90, rhythm=70, keep=110)),
    ('cub', 'Rhythm|The beast has a cub', dict(tiles='beast', colour=95, rhythm=60, size=7, breath=50, keep=120)),
    ('oldbeast', 'Rhythm|Old beast', dict(tiles='beast', colour=95, rhythm=50, size=-7, breath=20, smooth=30)),
    ('pumpedb', 'Rhythm|Pumped by drums', dict(tiles='drums', colour=45, rhythm=65, breath=30, keep=100, mix=85)),
    ('stencilb', 'Rhythm|Drum stencil', dict(tiles='drums', colour=70, rhythm=60, breath=50, keep=110, size=4, mix=80)),
    ('bothsing', 'Melt|Both sing at once', dict(tiles='speak', colour=55, rhythm=50, note=50, meet='fade')),
    ('bowedb', 'Melt|Strings grow through it', dict(tiles='strings', colour=60, rhythm=35, note=45, meet='fade', keep=90, mix=80)),
    ('mist', 'Quiet|Mist of a choir', dict(tiles='choir', colour=55, rhythm=20, note=25, size=4, breath=70, meet='fade', mix=55)),
    ('shadowb', 'Quiet|Warm shadow', dict(tiles='choir', colour=80, rhythm=25, size=-6, breath=20, smooth=50, mix=65)),
    ('live', 'Quiet|Quick tongue', dict(tiles='speak', colour=85, rhythm=60, resp='quick', keep=120, mix=85)),
    ('blurredb', 'Strange|Blurred face', dict(tiles='speak', rhythm=45, detail=35, smooth=80, size=5, breath=50)),
    ('glassb', 'Strange|Glass mask', dict(tiles='speak', rhythm=40, size=11, detail=100, breath=30, keep=80)),
]


def chimera(cat):
    return with_tips({
        'color': '#ef7d3c', 'desc': 'Melts two sounds into one new animal: the notes of the first, the colour and the rhythm of the second, or anything between',
        'group': 'Modulation', 'kind': 'fx', 'midi': False, 'name': 'Chimera',
        'p': [dial('colour', 'Colour', 0, 100, 100, '%'), dial('rhythm', 'Rhythm', 0, 100, 100, '%'), dial('note', 'Notes', 0, 100, 0, '%'),
              dial('breath', 'Breath', 0, 100, 40, '%'), dial('size', 'Size', -12, 12, 0, 'st'), dial('detail', 'Detail', 0, 100, 80, '%'),
              dial('smooth', 'Smooth', 0, 500, 0, 'ms'), dial('keep', 'Keep lows', 0, 600, 0, 'Hz'), dial('mix', 'Mix', 0, 100, 100, '%')],
        'sel': [pick('tiles', 'Second', ('speak', 'Speaking'), ('robot', 'Robot'), ('choir', 'Choir'), ('beast', 'Beast'), ('drums', 'Drums'), ('bells', 'Bells'), ('strings', 'Strings'), ('track', 'Another track')),
                pick('meet', 'Notes meet', ('glide', 'Gliding'), ('fade', 'Fading'))] + notes_from(cat) +
               [pick('resp', 'Response', ('best', 'Best (76 ms)'), ('quick', 'Quick (41 ms)'))],
        'presets': [{'id': i, 'name': n, 'v': {**CHIMERA, **v}} for i, n, v in CHIMERA_PRESETS],
        'sec': None, 'tabs': None, 'type': 'chim', 'viz': True, 'start': 'pocket'}, CHIMERA_TIPS)


def tick(k, label):
    return {'chk': True, 'k': k, 'l': label, 'o': []}


DUNE_TIPS = {
    'sift': 'Sieves out what does not stand out. The first half cleans up, the second lets only the strongest grains through, down to four',
    'trails': 'How long every tone goes on by itself after it has stopped, up to 30 seconds. All the way up it never ends',
    'wind': 'Blows the whole sound up or down by so many hertz: a little makes it beat, a lot turns notes into bells',
    'slide': 'A landslide sorts the grains: the strongest slide down to the lowest place, the weakest up to the highest',
    'drift': 'The trails sink or rise while they die away', 'damp': 'High trails die away sooner than low ones, as in a real room',
    'hits': 'How much of the sound\'s own hits stands in front of the sand', 'mix': 'Between the sound itself and the sand',
    'hold': 'Holds the trails as they are. New sound still comes on top', 'resp': 'Best tells close notes apart. Quick is late by less, for playing live'}
DUNE = dict(sift=0, trails=0, wind=0, slide=0, drift=0, damp=30, hits=0, mix=100, hold='0', resp='best')
DUNE_PRESETS = [
    ('shadows', 'Shadows|Long shadows', dict(sift=25, trails=66, damp=35, hits=40)),
    ('halo', 'Shadows|Halo at dusk', dict(sift=45, trails=80, damp=20, mix=55)),
    ('forever', 'Shadows|Mirage that never ends', dict(sift=78, trails=100, damp=0, mix=60)),
    ('sinking', 'Shadows|Sinking sun', dict(sift=50, trails=72, drift=-5, damp=40, hits=50)),
    ('rising', 'Shadows|Heat rises', dict(sift=55, trails=70, drift=7, damp=60, hits=30, mix=80)),
    ('bones', 'Sieve|Only the bones', dict(sift=88, trails=22, damp=20)),
    ('four', 'Sieve|Four grains', dict(sift=100, trails=38, damp=0)),
    ('clean', 'Sieve|Brushed clean', dict(sift=22, hits=60)),
    ('footprints', 'Sieve|Footprints', dict(sift=72, trails=30, damp=50, hits=85)),
    ('storm', 'Wind|Sandstorm', dict(sift=30, trails=48, wind=352, slide=35, hits=30)),
    ('shimmer', 'Wind|Air over hot sand', dict(sift=10, trails=35, wind=5, mix=50)),
    ('bellwind', 'Wind|Bells in the wind', dict(sift=70, trails=60, wind=173, damp=15)),
    ('undertow', 'Wind|Pulled under', dict(sift=35, trails=40, wind=-95, drift=-4, hits=45)),
    ('buried', 'Landslide|Buried', dict(sift=62, trails=55, slide=90, wind=-20, damp=40)),
    ('avalanche', 'Landslide|Halfway down the slope', dict(sift=40, trails=30, slide=45, hits=70)),
    ('upside', 'Landslide|Loose ground', dict(sift=55, trails=45, slide=22, drift=3, hits=60, mix=85)),
    ('live', 'Sieve|Quick rake', dict(sift=45, trails=28, hits=55, resp='quick', mix=85)),
]


def dune(cat):
    return with_tips({
        'color': '#e0ab63', 'desc': 'Your sound as sand: sieve it, let it trail into long shadows, blow it up or down, or start a landslide',
        'group': 'Modulation', 'kind': 'fx', 'midi': False, 'name': 'Dune',
        'p': [dial('sift', 'Sift', 0, 100, 0, '%'), dial('trails', 'Trails', 0, 100, 0, '%'), dial('wind', 'Wind', -800, 800, 0, 'Hz'),
              dial('slide', 'Landslide', 0, 100, 0, '%'), dial('drift', 'Drift', -12, 12, 0, 'st'), dial('damp', 'Dusk', 0, 100, 30, '%'),
              dial('hits', 'Hits', 0, 100, 0, '%'), dial('mix', 'Mix', 0, 100, 100, '%')],
        'sel': [tick('hold', 'Hold'), pick('resp', 'Response', ('best', 'Best (64 ms)'), ('quick', 'Quick (32 ms)'))],
        'presets': [{'id': i, 'name': n, 'v': {**DUNE, **v}} for i, n, v in DUNE_PRESETS],
        'sec': None, 'tabs': None, 'type': 'dune', 'viz': True, 'start': 'shadows'}, DUNE_TIPS)


KEYSTONE_OUT = [   # the reverb without the key's notes, so what plays stays clear in front of it
    ('o-room', 'Out of the way|Clear in front of it', dict(size=70, decay=5, pdly=30, damp=8000, lo=60, early=15, strength=90, width=30, mix=30)),
    ('o-halo', 'Out of the way|Strange halo', dict(size=100, decay=14, pdly=20, damp=12000, lo=150, early=0, strength=100, width=35, shimmer=30, mix=36)),
    ('o-chord', 'Out of the way|Room between the chords', dict(src='chords', hold=True, size=85, decay=8, pdly=40, damp=6000, lo=60, early=10, strength=100, width=40, mix=32)),
]


def keystone(cat):
    """the switch that turns Keystone round, on every preset, and three that use it"""
    d = next(x for x in cat['fx'] if x['type'] == 'kstone')
    c = pick('side', "Key's notes", ('keep', 'Stay'), ('out', 'Go'))
    c['t'] = 'Stay: only the notes of the key ring on. Go: the other way round, they are taken out of the reverb, so what plays them stays clear in front of it'
    d['sel'] = [c] + [x for x in d['sel'] if x['k'] != 'side']
    base = dict(damp=7000, decay=4, duck=0, early=25, freeze=False, hold=False, lo=120, mix=35, pdly=20, root='0', scale='minor', shimmer=0, size=55, src='song', srcT='', strength=80, width=30)
    mine = {i for i, _, _ in KEYSTONE_OUT}
    d['presets'] = [x for x in d['presets'] if x['id'] not in mine] + [{'id': i, 'name': n, 'v': {**base, **v}} for i, n, v in KEYSTONE_OUT]
    for x in d['presets']:
        x['v']['side'] = 'out' if x['id'] in mine else 'keep'


def write_catalog():
    text = open(CATALOG, encoding='utf-8').read()
    cat = json.loads(text)
    for d in (talavera(cat), chimera(cat), dune(cat)):
        at = [i for i, x in enumerate(cat['fx']) if x['type'] == d['type']]
        if at:
            cat['fx'][at[0]] = d
        else:
            cat['fx'].append(d)
    keystone(cat)
    new = json.dumps(cat, separators=(',', ':'), ensure_ascii=False)
    if new != text:
        open(CATALOG, 'w', encoding='utf-8').write(new)
    print('catalog.json:', 'the same' if new == text else 'written')


if __name__ == '__main__':
    write_sets()
    write_animals()
    write_catalog()
