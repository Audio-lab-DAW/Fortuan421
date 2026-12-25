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
TALAVERA_PRESETS = [   # all marked good by Ilja, 25 Dec 2026; the ones marked so-so or no are out
    ('woodkit', 'Drums|Carved out of wood', dict(tiles='wood', size=110, layers=2, stick=0, keep=60)),
    ('mutedkit', 'Drums|A hand on the strings', dict(tiles='muted', size=90, layers=2, stick=0, keep=70)),
    ('splinters', 'Drums|Splinters', dict(tiles='wood', size=42, layers=4, stick=0, pitch=12, width=130)),
    ('woodgrid', 'Drums|Wood in sixteenths', dict(tiles='wood', sync='1/16', layers=2, stick=0, keep=80, faith=80)),
    ('harpdust', 'Melody|Harp dust', dict(tiles='plucks', size=48, layers=4, stick=0, pitch=12, width=110)),
    ('groutb', 'Subtle|Fine grout', dict(tiles='plucks', size=30, layers=6, stick=0, width=140, mix=65)),
    ('live', 'Subtle|Quick hands', dict(tiles='plucks', size=60, layers=3, stick=20, resp='quick', mix=80, keep=100)),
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
CHIMERA_PRESETS = [   # all marked good by Ilja, 25 Dec 2026; the ones marked so-so or no are out
    ('pocket', 'Voices|Pocket animal', dict(tiles='speak', colour=100, rhythm=60, size=7, breath=60)),
    ('giant', 'Voices|Giant behind the wall', dict(tiles='speak', colour=100, rhythm=45, size=-9, breath=0, smooth=40)),
    ('whisper', 'Voices|It whispers', dict(tiles='speak', rhythm=60, size=3, breath=100, keep=100, mix=80)),
    ('insideb', 'Voices|A choir inside', dict(tiles='choir', colour=75, rhythm=30, note=30, meet='fade', size=3, breath=60, mix=75)),
    ('growlgroove', 'Rhythm|Growling groove', dict(tiles='beast', colour=90, rhythm=70, keep=110)),
    ('bothsing', 'Melt|Both sing at once', dict(tiles='speak', colour=55, rhythm=50, note=50, meet='fade')),
    ('mist', 'Quiet|Mist of a choir', dict(tiles='choir', colour=55, rhythm=20, note=25, size=4, breath=70, meet='fade', mix=55)),
    ('live', 'Quiet|Quick tongue', dict(tiles='speak', colour=85, rhythm=60, resp='quick', keep=120, mix=85)),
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
    'hits': 'How much of the sound\'s own hits stands in front of the sand',
    'glit': 'The trails stop humming and flash up one after another on the beat, each a short plucked tone. Trails sets how long they ring',
    'beat': 'How often new flashes come', 'pitch': 'The flashes this much higher or lower', 'tune': 'The flashes go to the nearest note in key, or stay at the pitch the grain had',
    'width': 'Every trail and every flash gets its own place between left and right', 'keep': 'Below this the sound itself stays, so a kick or a bass keeps its weight', 'mix': 'Between the sound itself and the sand',
    'hold': 'Holds the trails as they are. New sound still comes on top', 'resp': 'Best tells close notes apart. Quick is late by less, for playing live'}
DUNE = dict(sift=0, trails=0, wind=0, slide=0, drift=0, damp=30, hits=0, mix=100, hold='0', resp='best', glit=0, pitch=0, width=0, keep=0, beat='1/16', tune='key', src='song', root='0', scale='minor', srcT='')
DUNE_PRESETS = [   # Ilja marked none of the first seventeen good (25 Dec 2026): a hum behind everything, the lows smeared, in the middle. These leave the lows and the hits alone, are wide, and most of them pluck
    ('sparks', 'Glitter|Sparks on the beat', dict(glit=85, trails=35, pitch=12, width=100, keep=120)),
    ('goldrain', 'Glitter|Gold rain', dict(glit=75, trails=28, beat='1/32', pitch=12, width=100, keep=120)),
    ('embers', 'Glitter|Embers', dict(glit=90, trails=60, beat='1/8', width=100, keep=150)),
    ('caravan', 'Glitter|Caravan bells', dict(glit=85, trails=46, beat='1/24', pitch=12, width=90, keep=120)),
    ('flint', 'Glitter|Flint and steel', dict(glit=100, trails=24, sift=15, hits=100, pitch=12, width=100, keep=150)),
    ('strings', 'Glitter|Strings under the sand', dict(glit=90, trails=50, beat='1/8', pitch=-12, width=80, keep=90)),
    ('glints', 'Glitter|A few glints', dict(glit=90, trails=45, pitch=24, width=100, keep=200, sift=25, mix=65)),
    ('wideshade', 'Shadows|Wide shadows', dict(sift=30, trails=62, hits=100, width=100, keep=150, mix=80)),
    ('halob', 'Shadows|Halo at dusk', dict(sift=55, trails=80, hits=100, damp=15, width=100, keep=200, mix=80)),
    ('risingb', 'Shadows|Heat rises', dict(sift=60, trails=68, drift=9, damp=50, hits=100, width=100, keep=180, mix=80)),
    ('sinkingb', 'Shadows|Sinking sun', dict(sift=55, trails=70, drift=-9, damp=30, hits=100, width=100, keep=150, mix=80)),
    ('feetb', 'Sieve|Footprints', dict(sift=45, trails=38, hits=100, glit=75, width=100, keep=120)),
    ('airb', 'Wind|Air over hot sand', dict(sift=10, trails=40, wind=5, hits=100, width=100, keep=180, mix=50)),
    ('groundb', 'Landslide|Loose ground', dict(sift=50, trails=45, slide=25, drift=3, hits=100, width=100, keep=150, mix=70)),
]


def dune(cat):
    return with_tips({
        'color': '#e0ab63', 'desc': 'Your sound as sand: let it glitter on the beat, sieve it, let it trail into long shadows, blow it up or down, or start a landslide',
        'group': 'Modulation', 'kind': 'fx', 'midi': False, 'name': 'Dune',
        'p': [dial('sift', 'Sift', 0, 100, 0, '%'), dial('trails', 'Trails', 0, 100, 0, '%'), dial('wind', 'Wind', -800, 800, 0, 'Hz'),
              dial('slide', 'Landslide', 0, 100, 0, '%'), dial('drift', 'Drift', -12, 12, 0, 'st'), dial('damp', 'Dusk', 0, 100, 30, '%'),
              dial('hits', 'Hits', 0, 100, 0, '%'), dial('glit', 'Glitter', 0, 100, 0, '%'), dial('pitch', 'Pitch', -24, 24, 0, 'st'),
              dial('width', 'Width', 0, 100, 0, '%'), dial('keep', 'Keep lows', 0, 600, 0, 'Hz'), dial('mix', 'Mix', 0, 100, 100, '%')],
        'sel': [tick('hold', 'Hold'), pick('beat', 'Beat', ('1/32', '1/32'), ('1/24', '1/16 T'), ('1/16', '1/16'), ('1/12', '1/8 T'), ('1/8', '1/8'), ('1/4', '1/4')),
                pick('tune', 'Tuning', ('key', 'In key'), ('off', 'As they are'))] + notes_from(cat) +
               [pick('resp', 'Response', ('best', 'Best (64 ms)'), ('quick', 'Quick (32 ms)'))],
        'presets': [{'id': i, 'name': n, 'v': {**DUNE, **v}} for i, n, v in DUNE_PRESETS],
        'sec': None, 'tabs': None, 'type': 'dune', 'viz': True, 'start': 'sparks'}, DUNE_TIPS)


KEYSTONE_OUT = [   # the reverb without the key's notes. Ilja marked Haunted cellar good (25 Dec 2026), never change it; big bright rooms were so-so, so the others are small and dark
    ('o-haunt', 'Out of the way|Haunted cellar', dict(size=28, decay=1.6, pdly=0, damp=4500, lo=90, early=45, strength=100, width=40, mix=50)),
    ('o-well', 'Out of the way|Voice down the well', dict(size=16, decay=3.2, pdly=0, damp=2600, lo=110, early=70, strength=100, width=40, mix=42)),
    ('o-pipe', 'Out of the way|Inside the pipe', dict(size=5, decay=.7, pdly=0, damp=6500, lo=180, early=90, strength=100, width=30, mix=50)),
    ('o-stairs', 'Out of the way|Steps on the stairs', dict(size=22, decay=1.1, pdly=117, damp=3800, lo=120, early=60, strength=100, width=40, mix=52)),
    ('o-attic', 'Out of the way|Rain on the attic', dict(size=38, decay=1.3, pdly=0, damp=9500, lo=320, early=75, strength=100, width=35, mix=48)),
    ('o-breath', 'Out of the way|It breathes behind the door', dict(size=34, decay=2.4, pdly=0, damp=3400, lo=90, early=20, duck=30, strength=100, width=45, mix=60)),
    ('o-crypt', 'Out of the way|Crypt', dict(size=48, decay=3, pdly=0, damp=2200, lo=80, early=35, strength=100, width=45, mix=52)),
]


def keystone(cat):
    """the switch that turns Keystone round, on every preset, and the ones that use it"""
    d = next(x for x in cat['fx'] if x['type'] == 'kstone')
    c = pick('side', "Key's notes", ('keep', 'Stay'), ('out', 'Go'))
    c['t'] = 'Stay: only the notes of the key ring on. Go: the other way round, they are taken out of the reverb, so what plays them stays clear in front of it'
    d['sel'] = [c] + [x for x in d['sel'] if x['k'] != 'side']
    base = dict(damp=7000, decay=4, duck=0, early=25, freeze=False, hold=False, lo=120, mix=35, pdly=20, root='0', scale='minor', shimmer=0, size=55, src='song', srcT='', strength=80, width=30)
    mine = {i for i, _, _ in KEYSTONE_OUT}
    d['presets'] = [x for x in d['presets'] if x['id'] not in mine and not x['id'].startswith('o-')] + [{'id': i, 'name': n, 'v': {**base, **v}} for i, n, v in KEYSTONE_OUT]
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
