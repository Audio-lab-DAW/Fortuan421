// Fortuan Native: the hand-made layouts of the devices (design.h).
#include "devices/design.h"

#include "devices/inst_pics.h"

#include <map>
#include <set>

namespace fn::dev {
namespace {

struct Line {
  const char* type;
  bool inst;
  const char* text;
};

// The order inside a line is the order the sound takes, left to right. The first group holds what you reach for first.
const Line kLines[] = {
    // ---- dynamics
    {"comp", false,
     "Level: threshold! + ratio* | Times: attack ^ release | Detail: knee= rms= hpf= look= | ~Output: makeup* / mix"},
    {"limit", false,
     "Limit: gain! + ceil* | Style: c:style / c:tp | Timing: rel= look= | ~Output: out"},
    {"gate", false,
     "Gate: c:mode / thr! + floor* | Detail: ratio= hyst= | Times: att ^ rel | Hold: hold= look= | Key filter: c:listen / hpf [] lpf"},
    {"glue", false,
     "Squeeze: thr! + range* | Character: c:ratio / c:att / c:rel | Detector: c:clip / hpf= | ~Output: makeup* / mix"},
    {"ott", false,
     "Amount: depth! + time | Direction: up* down* | Bands: lo= mid= hi= | Detail: look= | ~Output: out"},
    {"mband", false,
     "Bands: c:mode / c:solo / x1= x2= | Low: t1* r1 / a1 ^ l1 | Mid: t2* r2 / a2 ^ l2 | High: t3* r3 / a3 ^ l3 | Gains: g1= g2= g3= | Detail: look= | ~Output: out"},
    {"trans", false,
     "Shape: attack! + sustain! | Detection: c:focus / speed= sens= look= | Times: atime= rtime= | Bands: c:bands / c:bl c:bm c:bh / x1= x2= | ~Output: c:clip / mix* out"},
    {"deess", false,
     "Sibilance: c:mode / freq! + q | Reduce: thr* ratio range | Times: att ^ rel | ~Output: c:listen / out"},
    {"dbus", false,
     "Drive: c:shape / drive! + crunch | Shape: c:comp / trans damp | Boom: boom* freq decay | ~Output: mix* / out"},
    {"duck", false,
     "Duck: amt! + cv | Trigger: c:fo / th gain ff | Times: at ^ rl | Detail: hd= la= | Listen: c:ls / c:bd / bq="},
    {"side", false,
     "Pump: depth! + shape* / c:sync | Feel: punch sustain"},
    {"reson", false,
     "Suppress: c:mode / depth! + max* | Detail: sel= sharp= | Range: lo [] hi | Times: att ^ rel | ~Output: mix*"},
    // ---- echoes
    {"delay", false,
     "Echo: feedback! + time* diff / c:sync | Tone: lowcut [] highcut | What comes back: c:part / blo [] bhi / blv | ~Output: mix* / duck / c:ping"},
    {"tdelay", false,
     "Echo: feedback! + time* diff / c:sync | Tape: drive* wow* / rate tape | Tone: lowcut [] highcut | Stereo: width= | ~Output: mix* / duck / c:ping"},
    // ---- the large ones: tabs named after what they hold (the automatic tabs were called Main, More, Shape, Detail ...)
    {"etape", false,
     "Echo > Machine: c:mode / c:mach / c:hfb / c:empty | Echo: c:sync / c:note / rep! + time* glide / patlen= | Detail: drive= fade= tone= duck= duckr= | ~Output: blend* / level"
     " || Tape > Warmth: c:wtype / warm* + lheat= oheat= age= | Drag: c:dshape / drag* + drate dlink | Tone: lowc [] highc"
     " || Stereo > Right side: c:noteR / timeR* offset | Width: spread* lean | Cross feed: xfeed* xbias"
     " || Pattern > Rhythm: c:patshape / c:patpan / swing= pulse= | Smear: c:splace / smear* + ssize | Lock: c:unlock"
     " || Heads > Place, 1 to 4: hp1= hp2= hp3= hp4= | Place, 5 to 8: hp5= hp6= hp7= hp8= | Level, 1 to 4: hl1= hl2= hl3= hl4= | Level, 5 to 8: hl5= hl6= hl7= hl8="
     " || Head tone > Tone, 1 to 4: ht1= ht2= ht3= ht4= | Tone, 5 to 8: ht5= ht6= ht7= ht8= | Side, 1 to 4: hs1= hs2= hs3= hs4= | Side, 5 to 8: hs5= hs6= hs7= hs8="},
    {"vdelay", false,
     "Delay > Echo: c:sync / fb! + time* | Loop: c:rec c:rev / glide= | Voices: num* / sc spd | Each voice: pitch* gain / fine pan | Filter: c:ft / c:damp / cut* q | ~Output: mix*"
     " || Field > Motion: c:mot | Forces: grav* mag / cen drag | Flow: flow* det dri | Particles: mass* rm / chg kick seed"
     " || Targets > Left and right: c:tx / ax | Up and down: c:ty / ay | Distance: c:td / ad | Speed: c:ts / as | Mass: c:tm / am | Pitch steps: c:psc"
     " || Emitter > Emit: c:em / c:erate | Burst: burst* life skip | Fade: fade* fsh | Aim: ea* ew"},
    {"bhole", false,
     "Hole > Mass: mass! + depth* sense | Trigger: c:trig / c:listen | Grid: c:gsync / c:gnote | Freeze: hang linger | ~Output: mix* / level morph"
     " || Horizon > Horizon: c:hsync / c:hnote / hor* plunge* + edge= hold= tex="
     " || Bend > Redshift: c:blue / shift* bend dim dilate | Tidal: tilt* tstr / smear tear | Disk: grain= heat= turb= | Quality: c:pol / c:q"
     " || Spin > Spin: c:ssync / c:snote / spin* srate | Direction: c:sdir | Stereo: kepler= dopp= swid="
     " || Light > Photon ring: ring* orbits + pgap= pfade= glow= | Hawking: c:hdsync / c:hdnote / hawk* htemp hdel | Second output: c:hout"
     " || Orbit > Orbit: c:osync / c:onote / cap* oper | Loop: odec= insp= loop="
     " || Space > Place: c:place / c:shold c:smute | Room: sp! + curve exp | Light delay: c:pdsync / c:pdnote / pdel | Tone: lo= hi= res= | Drift: drift drate"},
    {"voice", false,
     "Voice > Character: c:ch / c:rg | Tune: c:key / c:scaleN / corr! + spd* | Shift: c:keep / pitch* fm* | ~Output: mix*"
     " || Choir > Choir: c:harm / nv* dbl* | Detail: tune= spr= det= fsp= wd="},
    {"crk", false,
     "Steps > Pattern: c:md / spd! + ns* len* | Levels: l1 l2 l3 l4 / l5 l6 l7 l8 | Feel: shp= sm= sw= | Chance: rl= rt= seed= | ~Output: mix*"
     " || Space > 3D: spr* dep | Phaser: pha* phr phf"},
    {"snps", false,
     "Model: c:m / in! mix* level gate | Shapes: s1= s2= s3= s4= | Colour: width= noise="},
    {"sing", false,
     "Voice: c:mode / c:range | Pitch: c:key / c:resp / glide* oct | Notes: gate= vel= rel= | Harmony: c:harm / hlev"},
    {"fila", false,
     "String > Model: c:body / c:len | Pitch: c:ksrc / c:knote / c:ksrcT | String: loss! / nonlin + bright* / stiff | ~Output: mix* / lv"
     " || Play > Exciter: c:exc / c:mode | Strike: strike* hard* / pick noise | Bow: bpres bspd | Sympathetic: c:syset / symp | Body: c:bodyr / pwid="
     " || Keys > Voices: voices= glide= | Tune: tune= fine="},
    {"latt", false,
     "Surface: c:grid / c:gshape / c:edge | Pitch: c:ksrc / c:knote / c:ksrcT | Material: tens! / stiff + loss* / hiloss | Rattle: c:rtype / rattle* gap | Pick-up: c:hifi / px= py= pwid= | ~Output: mix* / gain"},
    {"rmat", false,
     "Object > Shape: c:shape / modes= size= | Material: mat! / inh + damp* / bright | Ring: bloom / mute | Pitch: c:ksrc / c:knote / c:ksrcT | ~Output: mix* / lv"
     " || Play > Exciter: c:exc / c:mode | Strike: strike* hard* / pick noise | Bow and width: bpres bspd / pwid"
     " || Ratios > Free ratios: free1= free2= free3= free4= + free5= free6= free7= free8="
     " || Keys > Voices: voices= glide= | Tune: tune= fine="},
    // ---- the physical instruments: what the thing is, how it is played, the keys
    {"mlth", true,
     "Exciter > Impact: imp! + ihard* / idiff | Noise: c:ntype / nlev* ncol nrate | Envelope: natt ^ ndec ndel / nsus nrel vsens"
     " || Resonators > Modal: c:mtpl / mlev* mdec* / mtilt mpick | Object: c:otype / olev* osize odec / olow ohigh odisp | Motion: ocoup ocoll / opos opmod"
     " || Bands > Ratios: r1= r2= r3= r4= + r5= r6= r7= r8= | Levels: g1= g2= g3= g4= + g5= g6= g7= g8="
     " || Voice > Mix: c:route / xlev* spread rdamp | Voices: c:vmode / voices= glide= | Tune: tune= fine= | ~Output: gain*"},
    {"topo", true,
     "Orbit > Path: c:oshape / c:ratio / size! + cx cy | Shape: tilt* sq / chaos drift | Envelope: eatt ^ edec / esus erel | Envelope moves: esize* / emorph*"
     " || Terrain > Landscape: c:ta / c:tb / morph! + det | Water: rip* ten damp | Touch: push press rain"
     " || Tone > Filter: c:fmode / cut! + res fenv / drive ktrk | Amp: att ^ dec vsens / sus rel"
     " || Voice > Voices: c:vmode / c:hifi | Play: voices= glide= spread= | Tune: tune= fine= | ~Output: gain*"},
    {"vxsyn", true,
     "Voice > Pitch: c:key / c:scale / str! + rt | Range: c:rng / c:lat / lo [] hi oct | Feel: hum= vib= trn= glide= | Loudness: thr= l2v= l2f= b2f= br2n="
     " || Sound > Osc 1: c:w1 / uni= det= | Osc 2: c:w2 / mix* o2 | Sub and noise: c:subw / sub noise drv | Filter: c:fty / cut! + res* fenv fdec"
     " || Shape > Envelope: aa ^ ad / as ar | Gate: c:g16 / c:leg / gl= | ~Output: vol* + dly rev"},
    {"quasar", true,
     "Start > Fate: c:fate / c:event / c:shot | Voice: voices= glide= tune= fine= | Scale: c:real / msun | Compare: c:ab / c:setb | ~Output: level* / mix + morph"
     " || Binary > Spiral: bin! + btime* bratio | Spiral time: c:bsync / c:bnote | Orbit shape: bstart= becc= btilt= | Tone: bharm* bwave bcurve"
     " || Ring > Ring: rng! + rspin* rstrike* rmodes / rlen rover | Drone: drn* dripple dscan / dmoan dcav doct"
     " || Disk > Disk: dsk! + din [] dout / dheat dvisc | Flicker: dflick* dfrate | Colour: dfifth= dspots="
     " || Matter > Wave: c:mtab / mat! + mpos* mwarp | Layers: msub= mnoise= | Filter: mcut* mres"
     " || Hole > Mass: mass! + depth sense / hold tex | Horizon: c:hsync / c:hnote / hor* plunge edge | Freeze: hang= linger= | Quality: c:pol / c:q"
     " || Bend > Redshift: c:blue / shift! + bend* dim dilate | Tidal: tilt tstr / smear tear | Gas: grain heat turb"
     " || Spin > Spin: spin! + srate* | Rate: c:ssync / c:snote | Direction: c:sdir | Stereo: kepler= dopp= swid="
     " || Light > Photon ring: ring! + orbits* glow / pgap pfade | Hawking: hawk* htemp hdel / c:hdsync / c:hdnote | Second output: c:hout"
     " || Orbit > Orbit: cap! + oper* | Period: c:osync / c:onote | Loop: odec insp loop*"
     " || Space > Place: c:place / c:shold c:smute | Room: sp! + curve exp | Light delay: pdel / c:pdsync / c:pdnote | Tone: lo= hi= res= | Drift: drift= drate="},
    {"acen", true,
     "Start > Mode: c:mode / c:shot c:mono | Voice: voices= glide= tune= fine= | Length: c:lsync / c:lnote / len* ticks drift | Compare: c:ab / c:setb | ~Output: level* / morph"
     " || Reactor > Isotope: c:iso / charge! + half* stab | Reactions: fiss* fus* e115* | Detail: ipos= ctrack= seed= | Sample: c:buf / sstart ssize"
     " || Sweep > Charge: cenv! + ctime | Pitch: c:plock / penv* ptime | Hit: accent | Sub: c:suboct / c:subiso / sub* | Envelope: aa ^ ad ah / as ar"
     " || Amps > Order: c:config / c:asel | Bend: a1* a1amt / lens folds | Lattice: c:lfix / a2* a2amt lring / lshape lsize | Beam: c:bpol / a3* a3amt bsweep btime"
     " || Focus > Focus: c:fshape c:belly / focus! | Emitters: e1x= e1y= e2x= e2y= e3x= e3y="
     " || Talk > Text: c:text / c:rand | Mouth: talk! + lang* / tongue throat | Steps: c:tsync / c:tstep / tseed= tloop="
     " || Abduct > Abduct: c:abd c:abhold / c:abdir / c:abmw | Pull: c:absync / c:abnote / abdep* abtime | Wobble: abwob abrate absnap | Field: space* shim | Echo: c:enote / echo efb"
     " || Motion > Wave 1: c:w1shape / c:w1to / w1rate w1amt | Wave 1 time: c:w1sync / c:w1note / c:w1retrig | Wave 2: c:w2shape / c:w2to / w2rate w2amt | Wave 2 time: c:w2sync / c:w2note / c:w2retrig | Envelope 2: c:mto / ma ^ md mh / ms mr mamt"},
    {"grid", true,
     "Filter: cutoff! + res* | Envelope: a ^ d / s r | Voices: det | ~Output: gain*"},
    {"latt", true,
     "Surface > Grid: c:grid / c:gshape / c:edge | Material: tens! / stiff + loss* / hiloss | Rattle: c:rtype / rattle* gap"
     " || Play > Exciter: c:exc / hard* noise bpres bspd | Strike: sx= sy= | Pick-up: px= py= pwid="
     " || Keys > Voices and tune: c:hifi / voices= tune= fine= | Pitch: c:ksrc / c:knote / c:ksrcT | ~Output: mix* / gain"},
    // ---- group G5, the creative instruments (tools/native-lab/creative_g5.py)
    {"starl", true,
     "Flock > Flight: c:sky / tog! + rest* rng | Landing: c:lsync / c:start / land* glide | Birds: birds* oct / det vib | Chord: c:src / c:play / c:root c:scale c:srcT | ~Output: gain*"
     " || Sound > Colour: tone! + vary | Filter: cut* res / fenv fdec | Voice: vox / vow | Layers: air= sub= | Envelope: att ^ dec / sus rel | Hand: vsens= leave="
     " || Place > Room: space! + depth* width | Hawk: hk* / hx hy | Tune: tune= fine= seed="},
    {"bfly", true,
     "Path > Leash: c:path / chaos! + place* heat* | Cycle: c:turns / seam* view | Flight: c:flys / flya* flyr / penv | Many: uni* det* / spread width | ~Output: gain*"
     " || Sound > Drive: drive! | Filter: c:ft / cut* res* / fenv fdec / ktrk= | Envelope: att ^ dec / sus rel | Ground: sub* / c:subo"
     " || Play > Room: space! | Keys: c:play / glide* vsens* | Tune: tune= fine="},
    // the two-part synth (tools/native-lab/creative_meldo.py)
    {"meldo", true,
     "Melt > Melt: c:way / melt! + into* / c:how | By playing: hard* long* / after | Keys: c:zone / zkey zsoft | Whole note: tone* drive* | ~Output: gain*"
     " || A > Sound: c:aeng / ax! ay! | Pitch: aoct= / asemi= / afin= | Filter: c:aft / acut* ares* / am | Envelope: c:alp / aatt ^ adec / asus arel | Level: alev / apan"
     " || B > Sound: c:beng / bx! by! | Pitch: boct= / bsemi= / bfin= | Filter: c:bft / bcut* bres* / bm | Envelope: c:blp / batt ^ bdec / bsus brel | Level: blev / bpan"
     " || Move > LFO 1: c:l1w c:l1s / l1r* l1a / c:l1k | Its tools: c:l1f c:l1g / l1p l1q | Envelope: c:mlp / matt ^ mdec / msus mrel | LFO 2: c:copy / c:l2w c:l2s / l2r* l2a / c:l2k | Its tools: c:l2f c:l2g / l2p l2q"
     " || Table > 1 to 4: c:ms0 c:mt0 ma0= / c:ms1 c:mt1 ma1= / c:ms2 c:mt2 ma2= / c:ms3 c:mt3 ma3= | 5 to 8: c:ms4 c:mt4 ma4= / c:ms5 c:mt5 ma5= / c:ms6 c:mt6 ma6= / c:ms7 c:mt7 ma7="
     " || Table 2 > 9 to 12: c:ms8 c:mt8 ma8= / c:ms9 c:mt9 ma9= / c:ms10 c:mt10 ma10= / c:ms11 c:mt11 ma11= | 13 to 16: c:ms12 c:mt12 ma12= / c:ms13 c:mt13 ma13= / c:ms14 c:mt14 ma14= / c:ms15 c:mt15 ma15="
     " || Play > Copies: c:stk / uni* det* / width | Glide: c:play c:gst / glide* | Pitch: c:pst / tune vsens | Notes: c:src / c:root c:scale c:srcT | Room: space!"},
    // any two instruments melted into each other (tools/native-lab/creative_etrum.py)
    {"etrum", true,
     "Melt > Melt: c:way / melt! | By playing: hard* long* / after | A: c:apin / c:apre / c:aopen | B: c:bpin / c:bpre / c:bopen | ~Output: gain* / c:swap"
     " || A and B > A: a1! a2! / aoct= / alev= / apan= | B: b1! b2! / boct= / blev= / bpan="},
    {"carou", true,                                     // tools/native-lab/creative_carousel.py
     "Wheel > Turning: c:step / turn! + pins* gap | Feel: acc* loose / miss | Bow: rub* / press | Ring: c:tun / c:ord / strs* reach | Chord: c:src / c:root c:scale c:srcT | ~Output: gain*"
     " || Sound > Made of: c:mat / c:mat2 / c:pin | Touch: hard! + place* bright* | Ringing: ring! + stiff / bend wear | Letting go: rel* damp | Case: case* size / tick drone | Hand: vsens="
     " || Pins > Pin 1: r1! + k1 | Pin 2: r2! + k2 | Pin 3: r3! + k3 | Pin 4: r4! + k4 | Pin 5: r5! + k5 | Way round: c:dir / c:start"
     " || Places > Places: c:fill | One to six: s1 s2 s3 / s4 s5 s6 | Seven to twelve: s7 s8 s9 / s10 s11 s12 | Room: space! + width* whirl | Tune: tune= fine="},
    {"thrt", true,
     "Mouth > Tongue: front! open* / tip nose | Lips: lips* / sqz | Throat: size! / walls keyf | ~Output: gain*"
     " || Words > Word: c:word c:tsync / c:once / talk! trate | Way: slide*"
     " || Voice > Folds: press! / voice rasp | Breath: breath* human | Vibrato: vib* / vrate vdel | Choir: sing* spread / width seed="
     " || Play > Envelope: att ^ dec / sus rel | Keys: c:play / glide* scoop= / vsens | Sound: cut sub | Room: space! | Tune: tune= fine="},
    {"canvs", true,
     "Picture > Sheet: c:pic / c:@tools | Line: c:len c:way / c:play c:rep / pace! secs pos | Rows: c:src c:root c:scale c:srcT / low range | ~Output: gain*"
     " || Paint > Colour: col! / tilt cut* | Strokes: soft* / line contr focus | Ring: ring* pluck | Life: drift* / rough vib"
     " || Play > Keys: c:keys / vsens* | Envelope: att* rel* | Sound in it: c:buf / snd! | Level: even / seed= | Room: space! / width | Tune: tune= fine="},
    {"thrt", false,
     "Mouth > Tongue: front! open* / tip nose | Lips: lips* / sqz | Throat: size! / walls | ~Output: mix* / gain"
     " || Moves > Word: c:word c:tsync / c:start c:once / talk! trate | Follows: loud* / copy* dyn | Way: slide"
     " || Sound > Going in: drive! / breath | Low end: lows* | Sides: wide*"},
    // ---- curves that move a sound in time
    {"shaper", false,
     "Target: c:tgt / depth! | Time: c:rsync / rate phase | Detail: c:smooth / fbase | c:@tools"},
    {"ftvs", false,
     "Shape: c:cyc c:smooth / depth! + soft phase | Bands: c:bnd / c:bs / x1= / x2= | c:@tools | Start: c:trig / c:nf / thr= | & Snap: c:snap"},
    {"ftms", false,
     "Curve: c:tg / depth! + soft phase | c:@tools | Targets: c:on_flt c:on_pan / c:on_wid c:on_crs / res | Grid: c:cyc / c:snap / c:smooth"},
    {"ftsf", false,
     "Step: c:div | Reverse: c:curve / hit | ~Output: mix! | c:@tools"},
    // ---- note effects
    {"arp", false,
     "Pattern: c:style c:rate c:@tools | Notes: gate! + oct* swing len"},
    {"chord", false,
     "Chord: strum! + vel*"},
    {"mutil", false,
     "Pitch > Transpose: trans! | Scale: c:scale / root= | Range: c:rmode / lo [] hi | Harmony: h1 h2 / strum"
     " || Velocity > Velocity: vcomp! + voff | Feel: hum* humlen chance | Detail: vfix= vrnd="
     " || Echo > Echo: c:edel / echo! + efb* etr"},
    {"bnotes", false,
     "Bounce > Ball: c:bmode / grav! + speed* mass fric | Notes: life* len / voices | Velocity: vh vfade | Chance: rdir= rlen= range= seed="
     " || Notes > Key: c:scale / c:tonic | Timing: c:sync / c:quant | Melody: c:walk / c:ivl | Harmony: c:harm | Play: c:auto c:thru"
     " || Chords > Chord steps: c:pg0 c:pg1 c:pg2 c:pg3 / c:pg4 c:pg5 c:pg6 c:pg7 / c:prate | Next balls: c:r2 / c:r3 / c:r4"},
    {"nrep", false,
     "Repeat: c:rate / count! + gate* | Feel: decay chance | Pattern: c:pat / steps= fills= rot="},
    {"nvel", false,
     "Curve: drive! + rnd | In: lo [] hi | Out: olo [] ohi | Outside: c:mode"},
    {"nfilt", false,
     "Keys: lo* [] hi* | Velocity: vlo [] vhi | Keep: c:mode"},
    {"nstrum", false,
     "Order: c:dir | Strum: c:sync / ms! + tilt* | Detail: grace="},
    {"nlen", false,
     "Length: c:sync / ms! | Starts: c:trig / vel="},
    {"nquant", false,
     "Grid: c:grid / amt! + swing* | Detail: forg="},
    {"nrand", false,
     "Chance: chance! + range* | Pitch: c:dir / c:scale / c:root | Detail: seed="},
    {"nacc", false,
     "Shape: c:shape / c:cycle | Accent: depth! + width / boost"},
    {"ndelay", false,
     "Delay: c:sync / ms!"},
    {"nharm", false,
     "Fit: c:snap / c:follow | More notes: c:add / vel!"},
    {"nseq", false,
     "Play > Steps: c:rate / c:@tools / gate! + swing* | Order: c:dir / steps= | Key: c:scale / c:root"
     " || Steps 1-8 > Pitch 1 to 8: n1= / n2= / n3= / n4= + n5= / n6= / n7= / n8= | Level 1 to 8: v1= / v2= / v3= / v4= + v5= / v6= / v7= / v8="
     " || Steps 9-16 > Pitch 9 to 16: n9= / n10= / n11= / n12= + n13= / n14= / n15= / n16= | Level 9 to 16: v9= / v10= / v11= / v12= + v13= / v14= / v15= / v16="},
    {"ntide", false,
     "Water> Floats: c:rate / c:when / floats* most | Waves: c:sync / c:dir / waves* level* | Shape: ripple deep / refl start | Stones: stones* / speed calm"
     " || Notes> Pitch: c:psync / c:alone / range* pwaves* fan* | Lands on: c:src / c:srcT / mid* | Touch: v1= / v2= / l1= / l2= / swing="},
    {"nbend", false,
     "Bend: c:mode / from! | Time: c:sync / ms* | Slide: c:curve / c:when"},
    {"nlfo", false,
     "Wave: c:shape / depth! | Moves: c:to | Speed: c:sync / hz* | Comes in: c:start / delay= fade="},
    {"ncan", false,
     "Melody > Melody: c:from / c:srcM / c:phrase / c:thru | Notes: gate* drift / keep= | Key: c:src / c:root / c:scale / c:srcT"
     " || Head 2 > Reads: c:on2 / c:sp2 / c:dir2 | Height: up2! / c:mir2 | Start: c:wait2 / lv2*"
     " || Head 3 > Reads: c:on3 / c:sp3 / c:dir3 | Height: up3! / c:mir3 | Start: c:wait3 / lv3*"
     " || Head 4 > Reads: c:on4 / c:sp4 / c:dir4 | Height: up4! / c:mir4 | Start: c:wait4 / lv4*"},
    {"colny", false,
     "Life > Life: c:life / c:ret / c:@tools | Reads: c:rate / c:dir / len= | Notes: voices! + gate* / c:tie | Height: c:by / oct="
     " || Notes > Key: c:src / c:root / c:scale / c:srcT | Feel: vel* acc fade swing | Plays: c:play"},
    {"nhab", false,
     "Habit > Habit: habit! | Ring: c:rate / steps= / gate* | Notes: range* rests long | Height: oct="
     " || Notes > Key: c:src / c:root / c:scale / c:srcT | Feel: vel* swing | Chance: seed= / c:play"},
    {"nmet", false,
     "Trains > Trains: trains! + chg* | Time: c:rate / c:again / gate | Lines: c:l1 c:l2 / c:l3 c:l4 | Height: c:spread / oct="
     " || Notes > Key: c:src / c:root / c:scale / c:srcT | Feel: vel* acc swing | Chance: seed= / c:play"},
    {"nffl", false,
     "Together > Together: tog! | Speed: c:rate / diff* | Crowd: num* / c:place | Plays: c:kit / oct="
     " || Notes > Key: c:src / c:root / c:scale / c:srcT | Feel: vel* gate | Chance: seed= / c:play"},
    {"nans", false,
     "Answer > Freedom: free! | Notes: more* gate / up= | Turns: c:turn / c:when / c:thru"
     " || Listens > To: c:from / c:srcM | Key: c:src / c:root / c:scale / c:srcT | Feel: vel* / seed="},
    // ---- meters and tools
    {"measure", false,
     "Show: c:view / c:tgt / c:hold | Own target: tlufs* ttp | Range: lo [] hi | Curve: slope= smooth= decay="},
    {"spec", false,
     "Level: top* floor | Range: lo [] hi | Curve: slope= smooth= decay= | Detail: c:fft / c:peak"},
    {"tuner", false,
     "Tuning: c:mode / c:hold | Reference: ref= trans="},
    {"loud", false,
     "Target: target! + tpmax"},
    {"ftrack", false,
     "Macros: m1* m2* m3* m4* | ~Output: out"},
    // ---- rooms
    {"reverb", false,
     "Space: decay! + predelay c:psync | Tone: lowcut [] damp | ~Output: mix* / duck"},
    {"hall", false,
     "Type: c:mode / c:freeze | Space: decay! + size* | Tone: lowcut [] damp | Detail: pdl= diff= duck= | Motion: mod* shim rate | ~Output: mix* + width= out="},
    {"conv", false,
     "Space: c:type / c:ts | Time: decay! + size* | Tone: lowcut [] damp | Detail: pdel= width= | ~Output: mix* / out"},
    // ---- filters
    {"filter", false,
     "Cutoff: freq! + q*"},
    {"afilt", false,
     "Cutoff: freq! + res* / drive | Type: c:type / c:q / vowel= | {type=dial}Dial: ty! | LFO: c:lshape / c:lsync / lamt* lrate | Follow: env* erel | ~Output: mix* / out"},
    {"filter2", false,
     "Cutoff: freq! + res* / drive | Model: c:model / c:mode / vowel= | {model=dial}Dial: ty! | {model=crunch,switched}Dirt: dirt! | {model=ring}Plate: mat! | {model=ring}Key: c:src / c:root / c:scale / c:srcT | Quality: c:os | ~Output: mix* / out"},
    // ---- dirt
    {"drive", false,
     "Drive: c:mode / drive! + bias | ~Output: tone out / mix*"},
    {"sat", false,
     "Low: c:m1 / d1* l1 | Mid: c:m2 / d2* l2 | High: c:m3 / d3* l3 | Colour: bias tone | Splits: x1= x2= | ~Output: mix* / out"},
    {"crush", false,
     "Crush: c:shape / bits! + rate* | Dirt: drive jit dith | Filters: aa= post= | ~Output: mix* / out"},
    {"clip", false,
     "Clip: gain! + ceil* / knee | Quality: c:os / c:ph / c:tp | Listen: c:match / c:delta | ~Output: mix* / out"},
    // ---- movement and pitch
    {"phaser", false,
     "Sweep: rate! + depth* | Colour: fb | ~Output: mix*"},
    {"chorus", false,
     "Motion: c:sync / rate! + depth* / delay | Mode: c:mode / c:shape | Colour: fb width | Wet tone: lowcut [] highcut | ~Output: mix*"},
    {"fshift", false,
     "Mode: c:mode / c:dir | Shift: shift! + fb | LFO: lfoRate lfoDepth | ~Output: mix* / out"},
    {"pshift", false,
     "Pitch: pitch! | Detail: fine= | Formant: c:keep / formant* | ~Output: mix*"},
    {"pcorr", false,
     "Correction: amount! + speed* | Scale: c:key / c:scaleN / c:cus / c:keep | Detail: tune= | ~Output: mix*"},
    {"vocoder", false,
     "Carrier: c:carrier / c:chordName / pitch* noise | Bands: bands! + formant* / sib | Detail: detune= oct= bw= | Times: att ^ rel | ~Output: mix* / out"},
    {"prism", false,
     "Prism: amt! + pitch* spread* / fb tone | Sweep: c:dir / c:sync / c:band | Detail: sdepth= trans= / xlo= xhi= | ~Output: mix*"},
    {"tstop", false,
     "Pattern: c:@tools | Effect: c:fx / c:hold | ~Stop: stop! | Step size: c:rate | Stutter size: c:slen | Reverse: c:curve / hit"},
    // ---- stereo and tools
    {"imager", false,
     "Width: w1* w2* w3* w4* | Splits: x1= x2= x3= | Mid and side: mg= sg= | Listen: c:bmono / c:solo | ~Output: out"},
    {"util", false,
     "Level: gain! + pan* width* | Tone: tone* | Sides: c:bmf / c:mono / c:phl / c:phr"},
    {"ftrot", false,
     "Phase: deg! + hz="},
    {"sdly", false,
     "Delay: c:u / ms!"},
    // ---- clouds and resonators
    {"blur", false,
     "Blur: blur! + size* / hold | Tone: tone | ~Output: mix*"},
    {"clouds", false,
     "Grains: c:freeze / pos! + size* dens* | Pitch: pitch* pj | Scatter: scat= chaos= rev= smooth= | Space: spread fb | ~Output: mix* / out"},
    {"tide", false,
     "Water> Water: c:mode / amt! + level* edge* | Time: c:sync / c:dir / rate* start / c:hold | Waves: waves* ripple* / deep refl | Stones: stones* / speed calm"
     " || Sound> Bands: c:bands / c:src / c:srcT / ring* | Banks: lo [] hi / land= | Sides: c:st / width* | Boat: boat drift | ~Output: mix* / out"},
    {"comb", false,
     "Type: c:mode / c:chord / c:psrc / c:ptrk | Pitch: freq! + fb* / damp | Motion: mod rate | Colour: spread drive | ~Output: mix* / out"},
    {"bdelay", false,
     "Bounce: c:shape / c:fit | Ball: c:sync / bounce! + time* / taps | Detail: decay= tone= fb= | ~Output: mix* pan"},
    {"kstone", false,
     "Key: c:src / c:root / c:scale / c:srcT | Space: decay! + size* | Tone: lo [] damp | Detail: pdly= early= duck= | Harmony: c:side / strength* shimmer width | Hold: c:hold / c:freeze | ~Output: mix*"},
    // ---- G3 spectrum (25 Dec 2026)
    {"tala", false,
     "Tiles: c:tiles / c:own / size! + layers* | Choice: faith* stick / c:sync / c:resp | Notes: c:tune / c:src / c:root / c:scale / c:srcT | Tiles' sound: rhythm pitch / rev width | Detail: keep= seed= | ~Output: mix*"},
    {"chim", false,
     "Melt: c:tiles / colour! + rhythm! | Notes: note! / c:meet | Notes from: c:src / c:root / c:scale / c:srcT | Animal: size* breath / detail smooth | Detail: keep= / c:resp | ~Output: mix*"},
    {"dune", false,
     "Sand: sift! + trails! / wind* + slide* | Glitter: glit! + pitch* / c:beat | Notes: c:tune / c:src / c:root / c:scale / c:srcT | Shadows: c:hold / drift damp / hits width | Detail: keep= / c:resp | ~Output: mix*"},
    // ---- end G3
    // ---- group Ringing and feedback
    {"ceiba", false,
     "Tree: count! + trunk* / ring* | Nature: wood= season= sway= leaves= | Crown: reach= spread= crown= rise= | Key: c:src / c:root / c:scale / c:srcT / letgo= | ~Output: mix* / out"},
    {"obsid", false,
     "Hit: force! + brittle* + whole / c:brk | Pieces: shards* pieces* | Glass: ring* ringt* glass | Kind: freeze= turn= steps= spread= | Room: fly= flyt= | Key: c:src / c:root / c:scale / c:srcT | ~Output: mix* / out"},
    {"serp", false,
     "Lap: c:lap / len! note + glide= | Bite: bite! / c:hold / c:gate | Every lap: climb* step* venom* / shade thin= | Sides: wide= duck= | Key: c:src / c:root / c:scale / c:srcT | ~Output: mix* / out"},
    // ---- drums and small instruments
    {"kick", true,
     "Pitch: tune! + start* sweep bend / c:kt | Body: len* tail | Click: c:ctype / click | Drive: drive | ~Output: gain*"},
    {"zsnare", true,
     "Drum: tune! + body* sweep / dec tone | Snares: snap* nd / rattle | Noise: nhp [] nlp | Hit: click drive | Detail: bl= vt= rr= | ~Output: gain*"},
    {"zclap", true,
     "Hands: bursts! + tail* spread bd | Tone: freq* q room drive | Feel: vt= rr= | ~Output: gain*"},
    {"zhat", true,
     "Metal: pitch! + dec* | Tone: noise tone hp drive | Feel: vt= rr= | ~Output: gain*"},
    {"ztom", true,
     "Drum: tune! + dec* body sweep | Hit: skin click noise drive | Feel: vt= rr= | ~Output: gain*"},
    {"perc", true,
     "Body: c:rt / tune! + decay* | Hit: pos* / stiff noise | Material: mat* / inh bright | ~Output: gain*"},
    {"acid", true,
     "Wave: c:wave / dist* sub | Filter: cut! + res* env* / dec trk | Accent: acc* ad / slide sa | ~Output: gain*"},
    {"sfx", true,
     "Effect: c:kind / tone! + len* wob space | ~Output: gain*"},
    {"plant", true,
     "Oscillators: c:w1 / c:w2 | Mix: morph* sub noise / fm ratio | Unison: uni= det= width= | Filter: cut! + res* fenv* | Envelope: a ^ d s r | Motion: lamt* lfo | ~Output: gain* / space"},
    {"fm6", true,
     "Operators > Algorithm: c:alg / fb! | Operators: l1* l2* l3* l4* l5* l6* / r1 r2 r3 r4 r5 r6 | Fine tuning: t1= t2= t3= t4= t5= t6="
     " || Sound > Movement: ei! + vi* | Envelope: att ^ dec / sus rel | Pitch: cpit* cfin | ~Output: gain* / wd"},
    // ---- instruments that had the automatic tabs Main, More ...
    {"wtab", true,
     "Wave > Table: c:wt / c:tables / pos! | Scan: lamt lfoRate / penv pd | Unison: uni= det= width= | Spread: spos= scut= ust= / c:usd c:src / c:root c:scale c:srcT | ~Output: gain*"
     " || Shape > Layers: sub= noise= | Filter: c:ftype / cut! + res* fenv* | Envelope: a ^ d / s r"},
    {"growl", true,
     "Tone > Oscillator: fm! + ratio shape / det sub | Vowel: va* vb* / q mouth | ~Output: gain* / wide tone"
     " || Move > Movement: c:lsh / c:rate | Reach: depth! + mfm | Scrape: scr* / scrR | Squeal: sq* / sq1 sq2 | Bend: gl* / gt"
     " || Dirt > Dirt: drive! + fold* / crush squash | Envelope: a ^ r"},
    {"psyb", true,
     "Bass > Oscillator: mix* sub* ph / bl bt | Filter: c:ft / cut! + res* fe kt | Filter shape: fa ^ fd / fs fc | Amp: aa ^ ad ar / as ac"
     " || Punch > Tick and gate: c:go / c:snap / tk* gt* | Drive: ld* drv sat | Velocity: vl= vc= | ~Output: lv* / lc"
     " || Roll > Pattern: c:pon / c:pdv / c:ppk | Accent: acc* | Pitch: c:oc / c:so / c:rt"},
    {"crk", true,
     "Pattern > Pattern: c:md / c:kf / spd! + ns* len* | Levels: l1 l2 l3 l4 / l5 l6 l7 l8 | Feel: shp= sm= sw= | Chance: rl= rt= seed= | ~Output: mix*"
     " || Sound > Sound: c:wv / c:oc / c:rtg | Colour: tone! + det* / sub* | Envelope: att ^ rel vs | Phaser: pha phr phf | 3D: spr* / dep"},
    {"rmat", true,
     "Object > Shape: c:shape / modes= size= | Material: mat! / inh + damp* / bright | Ring: bloom / mute | Ratios: free1= free2= free3= free4= + free5= free6= free7= free8="
     " || Play > Exciter: c:exc / c:mode / hard* noise bpres bspd | Where: strike= pick= pwid= | Voice: voices= glide= tune= fine= | Pitch: c:ksrc / c:knote / c:ksrcT | ~Output: lv* / mix"},
    {"fila", true,
     "String > Model: c:body / c:len | String: loss! / nonlin + bright* / stiff | Sympathetic: c:syset / symp* | Body: c:bodyr"
     " || Play > Exciter: c:exc / c:mode / hard* noise bpres bspd | Where: strike= pick= pwid= | Voice: voices= glide= tune= fine= | Pitch: c:ksrc / c:knote / c:ksrcT | ~Output: lv* / mix"},
    {"drums", true, "Sound: c:pad:type / c:pad:kp / c:pad:chk | Pad: pad:tune! + pad:dec* pad:tone pad:pan pad:lvl* | ~Kit: gain*"},
    {"vxkit", true, "Pad: tune! + dec lvl* | Listening: c:lat / thr= | ~Kit: gain*"},
    {"sbass", true,
     "Tone > Tone: c:wv / shp! + h2* h3* | Envelope: att ^ dec / sus rel | Dirt: drv* asy | Top: oct= tp= ss= | Range: lc [] cut | ~Output: wid"
     " || Pitch and level > Pitch: pa! + pt* / oc | Glide: c:gm / gl* | Start: c:rt / ph | Level: vs* kt"},
    {"sampler", true,
     "Source > Sample: c:buf / c:mode / c:zones | Range: c:rev c:loop / start [] end | Filter: c:ftype / cut! + res* fenv* | Envelope: a ^ d / s r | LFO: lfor / lfoa | ~Output: gain* / tune"
     " || Grains > Grains: pos! + size* dens* | Motion: scan* | Scatter: spray / prand"},
    {"bball", true,
     "Ball > Ball: c:bmode / c:hold / grav! + fric* | Motion: speed* life / mass rdir | Rhythm: c:sync / c:ivl / c:auto | Height: vh"
     " || Sound > Material: c:mat / hard! + bfol* | Ring: dec* dmp / clk dyn | Pitch: tune= fine= spr= | Voices: voices / seed"},
    {"emit", true,
     "Emitter 1 > Emitter: c:on1 / c:bip1 c:ym1 / ang1* wid1 | Force: frc1* fri1 | Flow: rate1* bur1 / spr1 grn1 | Grain: life1* pit1 / gl1 blur1 | Filter: fw1 / fq1 | Level: lv1*"
     " || Emitter 2 > Emitter: c:on2 / c:bip2 c:ym2 / ang2* wid2 | Force: frc2* fri2 | Flow: rate2* bur2 / spr2 grn2 | Grain: life2* pit2 / gl2 blur2 | Filter: fw2 / fq2 | Level: lv2*"
     " || Movement > Movement 1: c:ms1 / c:mt1 / c:me1 | Amount 1: mr1* ma1* | Movement 2: c:ms2 / c:mt2 / c:me2 | Amount 2: mr2* ma2*"
     " || Field > Sample: c:buf / c:kf | Edges: c:edx / c:edy | Cloud: seed= | ~Output: gain*"},
    {"vgrain", true,
     "Grains > Sample: c:buf / c:kf c:pn / c:rev | Cloud: num! / sc spd | Grain: gst* gsz* / gfd gfc | Each grain: gpan= ggn= gpit= | Envelope: att ^ dec / sus rel | ~Output: gain*"
     " || Field > Motion: c:mot / c:sync / c:div | Forces: grav* mag / cen drag | Flow: flow* det dri | Particles: mass= rm= kick= seed="
     " || Targets > Left and right: c:tx / ax= | Up and down: c:ty / ay= | Distance: c:td / ad= | Speed: c:ts / as= | Mass: c:tm / am="},
    {"vfm", true,
     "FM > Operators: c:ops / c:alg / idx* rat* | Waves: c:cw / c:mw / c:rn c:x10 | Tone: ei* fb* / cpit cfin | Envelope: att ^ dec / sus rel | ~Output: gain* / num"
     " || Field > Motion: c:mot / grav* mag cen drag | Flow: flow* det dri | Particles: mass= rm= kick= seed= | Field: sc* spd*"
     " || Targets > Left and right: c:tx / ax= | Up and down: c:ty / ay= | Distance: c:td / ad= | Speed: c:ts / as= | Mass: c:tm / am="
     " || Output > Filter: c:ft / cut! + q* | Pitch: c:snap / c:kf c:pn | Each one: gpan= ggn="},
    {"orb", true,
     "FM > Operators: c:ops / c:alg / idx* rat* | Waves: c:cw / c:mw / c:rn c:x10 | Tone: ei* fb* / cpit cfin | Envelope: att ^ dec / sus rel | ~Output: gain* / num"
     " || Orbits > Star: cen! + grav* pre / kick | Balls: mass= rm= mag= drag= seed= | Direction: c:rvs | Field: sc* spd*"
     " || Texture > Dust: dust! + dsz trn | Hits: clk* png* std"
     " || Targets > Left and right: c:tx / ax= | Up and down: c:ty / ay= | Distance: c:td / ad= | Speed: c:ts / as= | Mass: c:tm / am="
     " || Output > Filter: c:ft / cut! + q* | Pitch: c:snap / c:kf c:pn | Each one: gpan= ggn="},
    // ---- Ballistic: a table or a cast (a recorded sound) on each oscillator, then the tabs its picture follows
    {"venom", true,
     "Wavetable A> Source: c:acn | & {acn} Curves: acp= / acl= | {!acn} Table: c:aw c:tables / ap! | {acn} Attack: c:aca / c:ack c:acr / acv= | {acn} Body: c:acm c:aci / acs! ap* | {acn} Loop: c:aco / acb= / ace= / acj= / acz= | Oscillator: c:awm / al* awa fma / c:arn | Stack: aun aud abl | & Tune: aoc ase afi aph | Unison in key: c:akd / aks"
     " || Wavetable B> Source: c:bcn | & {bcn} Curves: bcp= / bcl= | {!bcn} Table: c:bw / bp! | {bcn} Attack: c:bca / c:bck c:bcr / bcv= | {bcn} Body: c:bcm c:bci / bcs! bp* | {bcn} Loop: c:bco / bcb= / bce= / bcj= / bcz= | Oscillator: c:bwm / bl* bwa fmb / c:brn | Stack: bun bud bbl | & Tune: boc bse bfi bph | Unison in key: c:bkd / bks"
     " || Mix> Sub: c:sw / sl* soc | Noise: c:nt / nl* | Voice: c:mono / vol! gl maxv | Through the filter: c:fa c:fb / c:fs c:fn | Unison in key: c:src c:srcT / c:root c:scale"
     " || Filter> Filter: c:fo c:ft / fc! fr* fd fcl | Movement: fe* fk"
     " || Env> Env 1 (level) over Env 2 (filter): a1* d1* s1* r1* / a2* d2* s2* r2* | Env 3 over Env 4: a3* d3* s3* r3* / a4* d4* s4* r4* | Loop: c:e1m c:e2m / c:e3m c:e4m / c:elp"
     " || LFO> LFO 1: c:l1s c:l1m / c:l1y c:l1i / l1r* l1p l1f l1sm | Workshop 1: c:l1t c:l1u / c:l1h / l1ta l1ua l1d l1q | LFO 2: c:l2s c:l2m / c:l2y c:l2i / l2r* l2p l2f l2sm | Workshop 2: c:l2t c:l2u / c:l2h / l2ta l2ua l2d l2q"
     " || Plan> Flight plan: c:mgl c:mgy c:mgi / mgt! mgs"
     " || Matrix> Macros: m1* m2* m3* m4*"
     " || FX> Distortion: c:dt / dm* dd* dn | Chorus: cm* cr cd cf | Output: wd* mb"
     " || Space> Echo: c:dly c:dli c:dlp / dlm* dlt* dlf* dlc | Reverb: rvm* rvs rvd"},
    // ---- creative devices, group Time
    {"pcard", false,
     "Card tools: c:@tools | Card: c:step c:roll / tears! slack! | ~Output: mix*"
     " || More > Holes: c:row c:mode / skip seed | Reverse: c:curve / hit"},
    {"bsig", false,
     "Crusher > Crusher: c:kind c:dith / crush! clock! | Sound: c:edge / ride low | Time: c:comes / hop flips | ~Output: mix*"
     " || Faults > Faults: squeeze! lost! jump! recep! | Chance: c:when c:turn / seed hold"},
    {"colib", false,
     "Birds > Flight: c:sip c:stay / birds! + oct* rev* | Garden: c:how c:when / lo width seed | ~Output: mix*"
     " || Held > Each bird stays on: p1= p2= p3= p4="},
    {"abac", false,
     "Echo > Steps: c:step c:split / slide! + rep* width* | ~Output: mix*"
     " || Beads > Low: b0= b1= b2= b3= | High: b4= b5= b6= b7="},
    // ---- the analog synths: one layout for all nine
    {"saw", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"square", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"sub", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"bass", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"reese", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"pad", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"strings", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"pluck", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
    {"keys", true, "Wave: c:wave / det= | Filter: cutoff! + res* | Envelope: a ^ d / s r | ~Output: gain*"},
};

std::vector<std::string> split(const std::string& s, const std::string& by) {
  std::vector<std::string> o;
  size_t at = 0;
  for (;;) {
    const size_t e = s.find(by, at);
    o.push_back(s.substr(at, e == std::string::npos ? e : e - at));
    if (e == std::string::npos) break;
    at = e + by.size();
  }
  return o;
}
std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> o;
  for (auto& w : split(s, " ")) if (!w.empty()) o.push_back(w);
  return o;
}

bool hasTools(const DeviceDef& d) {
  const InstPic* pic = ownPic(d.type, d.inst);
  return pic && pic->tools;
}

// the line as tabs; bad: what it names that the device does not have, or names twice
std::vector<Tab> parse(const DeviceDef& d, const std::string& text, std::vector<std::string>* bad) {
  std::vector<Tab> tabs;
  std::map<std::string, std::string> seen;  // a control, and when its group shows ("" = always)
  for (auto& tabText : split(text, "||")) {
    Tab tab;
    std::string body = tabText;
    if (const size_t gt = body.find('>'); gt != std::string::npos) {
      tab.name = trim(body.substr(0, gt));
      body = body.substr(gt + 1);
    }
    for (auto& groupText : split(body, "|")) {
      Section sec;
      std::string cols = groupText;
      if (const size_t c = cols.find(": "); c != std::string::npos) {
        sec.name = trim(cols.substr(0, c));
        if (!sec.name.empty() && sec.name[0] == '&') { sec.under = !tab.sections.empty(); sec.name = trim(sec.name.substr(1)); }
        if (const size_t e = sec.name.find('}'); !sec.name.empty() && sec.name[0] == '{' && e != std::string::npos) {
          sec.when = sec.name.substr(1, e - 1);
          sec.name = trim(sec.name.substr(e + 1));
          std::string k = sec.when.substr(sec.when[0] == '!');
          k = k.substr(0, k.find('='));
          if (bad && !d.param(k) && !d.choice(k)) bad->push_back(d.type + ": no setting '" + k + "'");
        }
        if (!sec.name.empty() && sec.name[0] == '~') { sec.floats = true; sec.name = sec.name.substr(1); }
        cols = cols.substr(c + 2);
      }
      for (auto& colText : split(cols, " + ")) {
        std::vector<std::vector<Cell>> col;
        for (auto& rowText : split(colText, " / ")) {
          std::vector<Cell> row;
          for (std::string w : words(rowText)) {
            // a pair: the dial before and the dial after face each other, with a small picture between them
            if (w == "^" || w == "[]") { if (!row.empty() && !row.back().choice && row.back().job != 3) row.back().pair = w == "^" ? 1 : 2; continue; }
            Cell cell;
            if (w.rfind("c:", 0) == 0) { cell.choice = true; w = w.substr(2); }
            cell.job = 2;  // small unless marked (Ilja, 23 Dec 2026: more of the small dials)
            if (!w.empty() && w.back() == '!') { cell.job = 1; w.pop_back(); }
            else if (!w.empty() && w.back() == '*') { cell.job = 0; w.pop_back(); }
            else if (!w.empty() && w.back() == '=') { cell.job = 3; w.pop_back(); }  // a one-line slider
            else if (!w.empty() && w.back() == '-') w.pop_back();
            cell.k = w;
            const bool there = w == kToolsCell ? hasTools(d) : cell.choice ? d.choice(w) != nullptr : d.param(w) != nullptr;
            const std::string id = (cell.choice ? "c:" : "") + w;
            if (!there) { if (bad) bad->push_back(d.type + ": no control '" + id + "'"); continue; }
            if (auto [was, first] = seen.emplace(id, sec.when); !first) {
              const bool never = !sec.when.empty() && !was->second.empty() && ("!" + sec.when == was->second || "!" + was->second == sec.when);
              if (!never) { if (bad) bad->push_back(d.type + ": '" + id + "' stands twice"); continue; }  // twice on screen
            }
            if (w != kToolsCell) (cell.choice ? sec.choices : sec.params).push_back(w);
            row.push_back(cell);
          }
          if (!row.empty()) col.push_back(row);
        }
        if (!col.empty()) sec.cols.push_back(col);
      }
      if (!sec.cols.empty()) tab.sections.push_back(sec);
    }
    if (!tab.sections.empty()) tabs.push_back(tab);
  }
  // what the line forgot is never hidden: a last group holds it
  Section more;
  more.name = "More";
  std::vector<Cell> dials, picks;
  for (auto& p : d.params)
    if (!seen.count(p.k)) { dials.push_back({p.k, 2, false, 0}); more.params.push_back(p.k); if (bad) bad->push_back(d.type + ": '" + p.k + "' has no place"); }
  for (auto& c : d.choices) {
    if (c.presets()) continue;  // the instrument's preset list: the presets button at the card's top left is that list
    // Vector FM and Orbit: the catalog lists Carrier and Mod a second time under their tip text as the key, which
    // no engine reads ("cw" and "mw" are the real ones). A designed layout shows the working pair only.
    if (c.k.rfind("The wave of the ", 0) == 0) continue;
    if (!seen.count("c:" + c.k)) { picks.push_back({c.k, 0, true, 0}); more.choices.push_back(c.k); if (bad) bad->push_back(d.type + ": 'c:" + c.k + "' has no place"); }
  }
  if (hasTools(d) && !seen.count(std::string("c:") + kToolsCell) && bad) bad->push_back(d.type + ": its picture's tools have no place");
  if (!dials.empty() || !picks.empty()) {
    std::vector<std::vector<Cell>> col;
    for (size_t i = 0; i < dials.size(); i += 4) col.push_back({dials.begin() + (long)i, dials.begin() + (long)std::min(dials.size(), i + 4)});
    if (!picks.empty()) col.push_back(picks);
    more.cols.push_back(col);
    if (tabs.empty()) tabs.push_back(Tab{});
    tabs.back().sections.push_back(more);
  }
  if (tabs.size() > 1)
    for (size_t i = 0; i < tabs.size(); ++i) if (tabs[i].name.empty()) tabs[i].name = i ? "More" : "Main";
  return tabs;
}

}  // namespace

const char* designOf(const std::string& type, bool inst) {
  for (auto& l : kLines) if (l.inst == inst && type == l.type) return l.text;
  return nullptr;
}

void applyDesign(DeviceDef& d) {
  const char* text = designOf(d.type, d.inst);
  if (!text) return;
  auto tabs = parse(d, text, nullptr);
  if (tabs.empty()) return;
  for (auto& t : tabs)  // a tab that keeps its name keeps what it says about itself
    for (auto& was : d.tabs) if (t.tip.empty() && was.name == t.name) t.tip = was.tip;
  d.tabs = std::move(tabs);
  d.designed = true;
}

std::vector<std::string> designProblems(const std::vector<DeviceDef>& fx, const std::vector<DeviceDef>& inst) {
  std::vector<std::string> bad;
  for (auto& l : kLines) {
    const DeviceDef* d = nullptr;
    for (auto& x : l.inst ? inst : fx) if (x.type == l.type) d = &x;
    if (!d) { bad.push_back(std::string(l.type) + ": no such device"); continue; }
    parse(*d, l.text, &bad);
  }
  return bad;
}

}  // namespace fn::dev
