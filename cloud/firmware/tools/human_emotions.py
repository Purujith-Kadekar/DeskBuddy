"""
human_emotions.py - the HUMAN face style: every emotion as a set of facial
"muscle" numbers (eyelids, brows, cheeks, mouth corners, jaw ...).

Used by tools/gen_faces.py, which writes src/human_table.inc (firmware) and
the JS tables of the web mirror.  Edit the numbers here, then run
    python3 tools/gen_faces.py

Units are pixels on the 128x64 panel at full size.

EYE   w,h      eye (sclera) size            r      roundness 0..1 (1 = oval)
      dy       vertical offset              lid    upper lid coverage 0..1
      lidB     lower lid coverage           slope  lid tilt (+ angry, - sad)
      cheek    lower lid pushed up (smile)  iris   iris size (fraction of h)
      wet      catch-light / glossiness     by     brow height (- = up)
      bi, bo   brow inner / outer end       arch   brow curvature
MOUTH w        half width                   o      opening
      l, r     left / right corner lift (+ smile, - frown)
      mu       upper-lip bulge (round 'o')  y, x   position offset
      teeth    0..1                         tongue 0..1
      wave     wobble amplitude (worry)
"""

F_JIGGLE, F_TREMBLE, F_WOBBLE, F_LOOK_SIDE, F_LOOK_UP, F_AVERT, F_LOOK_DOWN = 1, 2, 4, 8, 16, 32, 64

GLYPHS = ["none", "spiral", "x", "heart", "flame", "chevron", "paw", "arch"]
ACCS = ["none", "tear", "sweat", "zzz", "heart", "sparkle", "vein", "puff", "qmark", "dots"]

EYE_KEYS = ["w", "h", "r", "dy", "lid", "lidB", "slope", "cheek", "iris", "wet", "by", "bi", "bo", "arch"]
MOUTH_KEYS = ["w", "o", "l", "r", "mu", "y", "x", "teeth", "tongue", "wave"]

EYE0 = dict(w=30, h=25, r=1.0, dy=0, lid=0.16, lidB=0, slope=0, cheek=0, iris=0.62, wet=0.4, by=0, bi=0, bo=0, arch=1.5)
MOUTH0 = dict(w=7, o=0, l=1.2, r=1.2, mu=0, y=0, x=0, teeth=0, tongue=0, wave=0)


def eye(**kw):
    # the numbers below were drawn for a 26x24 eye; the human eye is a little wider and its
    # iris a little bigger (the lid overlaps the iris - that is what makes it look human)
    kw = dict(kw)
    if "w" in kw: kw["w"] = kw["w"] + 4
    if "h" in kw: kw["h"] = kw["h"] + 1
    if "iris" in kw: kw["iris"] = kw["iris"] + 0.03
    d = dict(EYE0)
    d.update(kw)
    return d


def mouth(**kw):
    d = dict(MOUTH0)
    d.update(kw)
    return d


HUMAN = {}     # name -> dict
ORDER = []     # new expressions (after the original 41), in enum order
VA = {}        # name -> (valence, arousal) in -100..100


def X(name, L=None, R=None, M=None, dx=22, tilt=0, glyph="none", blush=0, acc="none", flags=0,
      va=(0, 0), alias=None, new=False):
    """L = both eyes unless R is given.  R may be a dict of overrides applied on top of L."""
    Ld = eye(**(L or {}))
    Rd = dict(Ld)
    if R is not None:
        R = dict(R)
        if "w" in R: R["w"] += 4
        if "h" in R: R["h"] += 1
        if "iris" in R: R["iris"] += 0.03
        Rd.update(R)
    HUMAN[name] = dict(L=Ld, R=Rd, M=mouth(**(M or {})), dx=dx, tilt=tilt,
                       glyph=GLYPHS.index(glyph), blush=blush, acc=ACCS.index(acc), flags=flags)
    VA[name] = va
    if new:
        ORDER.append((name, alias))


# =====================================================================
#  the original 41 names, redesigned as human emotions
# =====================================================================
X("neutral", va=(5, 0))
X("happy", L=dict(w=27, h=23, dy=1, cheek=.2, lid=.12, iris=.62, wet=.8, by=-1.5, bi=-1, arch=2.2),
  M=dict(w=9, l=3.6, r=3.6, o=2.8, teeth=.6), va=(70, 30))
X("laugh", L=dict(w=27, h=22, dy=1, by=-3, bi=-1, arch=2.5),
  M=dict(w=11, l=4.2, r=4.2, o=9, teeth=1, tongue=.7), glyph="arch", flags=F_JIGGLE, va=(90, 80))
X("love", L=dict(w=28, h=26, lid=0, iris=.78, wet=1, by=-2, bi=-1.5, arch=2),
  M=dict(w=7, l=2.8, r=2.8, o=1.5), blush=2, acc="heart", glyph="heart", va=(90, 50))
X("wink", L=dict(w=26, h=24, iris=.6, wet=.7), R=dict(lid=.93, cheek=.7, by=1, bi=1, bo=0, arch=0.5),
  M=dict(w=8, l=2, r=4.5, o=1.6, teeth=.4), va=(60, 50))
X("shy", L=dict(w=24, h=23, lid=.14, dy=2, iris=.62, wet=.6, bi=-2.5, by=1, arch=1.2),
  M=dict(w=4.5, l=1, r=1), blush=2, flags=F_AVERT, va=(30, -20))
X("surprised", L=dict(w=27, h=31, lid=0, iris=.4, wet=.9, by=-6, bi=-1, arch=3),
  M=dict(w=4, o=7, mu=3.5, l=0, r=0), va=(10, 90))
X("angry", L=dict(w=26, h=21, lid=.22, slope=.8, iris=.52, wet=.1, by=2, bi=5.5, bo=-1, arch=-.5),
  M=dict(w=8.5, l=-2.8, r=-2.8, o=2.2, teeth=.9), acc="vein", va=(-80, 80))
X("sad", L=dict(w=25, h=26, lid=.14, slope=-.5, dy=2, iris=.56, wet=1, by=1, bi=-5.5, bo=1, arch=1),
  M=dict(w=6.5, l=-2.4, r=-2.4), va=(-70, -40))
X("cry", L=dict(w=25, h=25, lid=.2, slope=-.55, dy=2, iris=.58, wet=1, by=1, bi=-5.5, bo=1.5),
  M=dict(w=8, o=5, mu=1, l=-2.5, r=-2.5, teeth=.3), acc="tear", blush=1, flags=F_TREMBLE, va=(-90, 20))
X("sleepy", L=dict(w=26, h=23, lid=.55, lidB=.05, dy=2, iris=.6, wet=.3, by=2, bi=0, arch=.8),
  M=dict(w=5, l=0, r=0), va=(-10, -80))
X("sleep", L=dict(w=26, h=22, lid=.97, dy=3, iris=.5, wet=0, by=3, arch=.5),
  M=dict(w=4, o=2.2, mu=1, l=0, r=0), acc="zzz", va=(0, -100))
X("focus", L=dict(w=27, h=21, lid=.18, lidB=.08, slope=.35, iris=.5, wet=.1, by=1, bi=2.5, arch=.3),
  M=dict(w=5.5, l=0, r=0), va=(10, 40))
X("chill", L=dict(w=26, h=23, lid=.4, cheek=.05, dy=2, iris=.6, wet=.4, by=0, arch=1),
  M=dict(w=8, l=2.8, r=1.6), va=(50, -40))
X("dizzy", L=dict(w=28, h=28, lid=0, iris=.5, wet=0, by=-1, bi=-1, arch=1),
  M=dict(w=8, l=-.5, r=-.5, wave=1.6), glyph="spiral", flags=F_WOBBLE, va=(-30, 30))
X("bored", L=dict(w=26, h=22, lid=.5, dy=3, iris=.56, wet=.2, by=2, bi=0, arch=.5),
  M=dict(w=5.5, l=-.6, r=-.6), flags=F_LOOK_SIDE, va=(-40, -60))
X("confused", L=dict(w=26, h=25, iris=.56, wet=.5, by=-3, bi=-.5, bo=-2, arch=2.5),
  R=dict(w=22, h=20, lid=.16, slope=.25, iris=.6, by=2, bi=2.5, bo=0, arch=.5),
  M=dict(w=7, l=-.8, r=1.2, x=1, wave=.8), tilt=2, acc="qmark", va=(-20, 30))
X("panic", L=dict(w=28, h=32, lid=0, iris=.3, wet=.35, by=-6, bi=-3.5, bo=-1, arch=2),
  M=dict(w=9, o=8, mu=4, l=-1, r=-1, teeth=.5), acc="sweat", flags=F_TREMBLE, va=(-80, 95))
X("smug", L=dict(w=26, h=22, lid=.38, slope=.2, cheek=.18, iris=.55, wet=.3, by=0, bi=0, arch=1.5),
  R=dict(by=-2.5, bo=-2.5, lid=.34),
  M=dict(w=8, l=.8, r=4.2, o=0), va=(40, 10))
X("sus", L=dict(w=27, h=19, lid=.3, lidB=.22, slope=.15, iris=.5, wet=.1, by=1, bi=3, arch=.3),
  R=dict(by=-2, bi=1),
  M=dict(w=6, l=-.5, r=-.5, x=1), flags=F_LOOK_SIDE, va=(-30, 20))
X("party", L=dict(w=28, h=25, lid=.1, cheek=.14, iris=.66, wet=1, by=-3.5, bi=-1, arch=2.5),
  M=dict(w=11, o=8, l=5, r=5, teeth=1, tongue=.5), acc="sparkle", blush=1, flags=F_JIGGLE, va=(95, 95))
X("thinking", L=dict(w=26, h=24, iris=.55, wet=.4, by=-1.5, bi=0, arch=1.8),
  R=dict(w=23, h=21, lid=.16, slope=.3, by=-4.5, bi=-1, bo=-3, arch=2.5),
  M=dict(w=4, l=-.6, r=.6, x=3), acc="dots", flags=F_LOOK_UP, tilt=-1.5, va=(0, 20))
X("wow", L=dict(w=29, h=31, lid=0, iris=.46, wet=1, by=-6.5, bi=-2, arch=3),
  M=dict(w=5, o=7, mu=3, l=0, r=0), acc="sparkle", va=(50, 80))
X("dead", L=dict(w=26, h=26, lid=0, iris=.5, wet=0, by=1, bi=-1, arch=.5),
  M=dict(w=7, o=2.4, l=-1, r=-1, tongue=.9), glyph="x", va=(-50, -90))
X("serious", L=dict(w=26, h=21, lid=.3, slope=.5, iris=.5, wet=.1, by=1, bi=3, arch=.2),
  M=dict(w=6, l=-.4, r=-.4), va=(0, 30))
X("bawl", L=dict(w=26, h=24), M=dict(w=10, o=8.5, mu=1, l=-3, r=-3, teeth=.2),
  glyph="chevron", acc="tear", blush=1, flags=F_TREMBLE, va=(-95, 70))
X("cute", L=dict(w=27, h=28, lid=0, dy=1, iris=.74, wet=1, by=-1.2, bi=-2, arch=2),
  M=dict(w=3.5, l=1.2, r=1.2), blush=1, va=(60, 20))
X("kiss", L=dict(w=26, h=22, lid=.52, slope=-.3, cheek=.2, dy=1, iris=.6, wet=.5, by=0, bi=-1.5, arch=1.8),
  M=dict(w=2.6, o=2.6, mu=1.3, l=0, r=0), blush=2, acc="heart", flags=F_AVERT, va=(80, 30))
X("minilove", L=dict(w=28, h=24, dy=1), M=dict(w=6.5, l=3.2, r=3.2), glyph="arch", acc="heart", blush=1, va=(80, 30))
X("animelove", L=dict(w=28, h=28, lid=0, iris=.96, wet=1, by=-3, bi=-1), M=dict(w=5, o=3, mu=1, l=2, r=2),
  glyph="heart", blush=2, va=(90, 60))
X("fire", L=dict(w=28, h=24, lid=.2, slope=.7, iris=.5, wet=.2, by=2, bi=5, bo=-1.5, arch=-.5),
  M=dict(w=9.5, o=3.4, l=3.6, r=3.6, teeth=1), acc="vein", flags=F_TREMBLE, va=(30, 95))
X("blep", L=dict(w=26, h=22, dy=1, by=-1, bi=-1, arch=2),
  M=dict(w=7, o=1.8, l=2.8, r=2.8, tongue=1, x=1), glyph="arch", blush=1, va=(70, 40))
X("yawn", L=dict(w=26, h=22, lid=.6, cheek=0, dy=3, iris=.58, wet=.3, by=-1, bi=0, arch=1.5),
  M=dict(w=7.5, o=10, mu=5, l=0, r=0, tongue=.4), va=(-20, -70))
X("bliss", L=dict(w=28, h=22, dy=2, by=0, bi=-1.2, arch=2),
  M=dict(w=8.5, l=3.4, r=3.4, o=0), glyph="arch", blush=2, va=(80, -50))
X("giggle", L=dict(w=27, h=22, dy=1, by=-2, bi=-1, arch=2.3),
  M=dict(w=9, o=4.2, l=4, r=4, teeth=.8), glyph="arch", blush=1, flags=F_JIGGLE, va=(80, 60))
X("pout", L=dict(w=25, h=23, lid=.16, slope=.3, dy=1, iris=.62, wet=.6, by=0, bi=1, bo=1, arch=.8),
  M=dict(w=4.5, o=0, l=-2.8, r=-2.8, mu=0), blush=2, va=(-30, 20))
X("nervous", L=dict(w=25, h=27, iris=.5, wet=.5, by=-2, bi=-3.5, arch=1.5),
  M=dict(w=7, l=-.6, r=-.6, wave=1.3), acc="sweat", flags=F_TREMBLE | F_LOOK_SIDE, va=(-40, 60))
X("dreamy", L=dict(w=27, h=24, lid=.2, cheek=.05, dy=-1, iris=.72, wet=.95, by=-1, bi=-1.2, arch=2),
  M=dict(w=6.5, l=2.2, r=2.2), blush=1, flags=F_LOOK_UP, va=(60, -30))
X("mischief", L=dict(w=27, h=21, lid=.25, slope=.5, lidB=.1, iris=.52, wet=.2, by=0, bi=3.5, bo=-1.5, arch=.8),
  R=dict(by=-3, bi=2, bo=-3),
  M=dict(w=9, o=1.8, l=3, r=4.6, teeth=1), va=(50, 60))
X("xd", L=dict(w=26, h=24), M=dict(w=11.5, o=9.5, l=4.2, r=4.2, teeth=1, tongue=.6),
  glyph="chevron", flags=F_JIGGLE, va=(90, 90))
X("whistle", L=dict(w=25, h=23, lid=.16, iris=.56, wet=.5, by=-1, bi=0, arch=1.8),
  M=dict(w=3, o=3, mu=1.5, l=0, r=0, x=1), flags=F_LOOK_UP, va=(40, 20))

# =====================================================================
#  NEW human emotions.   alias = which classic face the other eye styles show
# =====================================================================
def N(name, **kw):
    X(name, new=True, **kw)

N("content", alias="chill", L=dict(w=26, h=23, lid=.2, cheek=.08, iris=.62, wet=.6, by=0, bi=-.5, arch=1.5),
  M=dict(w=8, l=2.6, r=2.6), va=(60, -40))
N("joy", alias="happy", L=dict(w=28, h=24, lid=.1, cheek=.16, iris=.66, wet=.95, by=-3, bi=-1, arch=2.5),
  M=dict(w=10, o=6, l=4.8, r=4.8, teeth=1), acc="sparkle", va=(95, 60))
N("amused", alias="smug", L=dict(w=26, h=23, lid=.16, cheek=.08, iris=.6, wet=.6, by=0, arch=1.5),
  R=dict(by=-3.2, bo=-2.5, bi=-.5),
  M=dict(w=8, l=2, r=4.6, o=1), va=(60, 30))
N("excited", alias="party", L=dict(w=28, h=28, lid=0, iris=.7, wet=1, by=-4, bi=-1, arch=2.5),
  M=dict(w=10, o=7, l=4.2, r=4.2, teeth=1), acc="sparkle", flags=F_JIGGLE, va=(90, 90))
N("proud", alias="smug", L=dict(w=26, h=22, lid=.32, cheek=.1, iris=.58, wet=.5, by=-1, arch=1.8),
  M=dict(w=8, l=2.6, r=2.6), flags=F_LOOK_UP, tilt=-1.2, va=(70, 40))
N("relieved", alias="bliss", L=dict(w=26, h=22, lid=.5, cheek=.2, dy=2, iris=.6, wet=.5, by=-1, bi=-2.2, arch=1.8),
  M=dict(w=6, o=4, mu=2, l=0, r=0), acc="puff", va=(50, -50))
N("hopeful", alias="dreamy", L=dict(w=27, h=28, lid=0, iris=.72, wet=1, by=-3, bi=-4, arch=2),
  M=dict(w=5, l=1.8, r=1.8), flags=F_LOOK_UP, va=(30, 40))
N("curious", alias="thinking", L=dict(w=26, h=27, lid=0, iris=.6, wet=.6, by=-2, bi=-.5, arch=2),
  R=dict(w=25, h=24, lid=.1, by=-5, bo=-3.5, arch=3),
  M=dict(w=4, o=1.6, mu=.8, l=.5, r=.5, x=1.5), tilt=3, flags=F_LOOK_SIDE, va=(20, 50))
N("attentive", alias="neutral", L=dict(w=26, h=27, lid=0, iris=.6, wet=.6, by=-2, bi=0, arch=1.8),
  M=dict(w=5, l=.4, r=.4), va=(20, 30))
N("skeptical", alias="sus", L=dict(w=26, h=24, lid=.08, iris=.56, wet=.3, by=-4, bi=-.5, bo=-3, arch=3),
  R=dict(h=21, lid=.36, slope=.35, by=1.5, bi=4.5, bo=0, arch=0),
  M=dict(w=7, l=-1, r=1.6, x=1), va=(-20, 10))
N("worried", alias="nervous", L=dict(w=25, h=27, lid=.12, slope=-.4, iris=.58, wet=.9, by=-1, bi=-5.5, bo=.5, arch=1.2),
  M=dict(w=6, l=-1.6, r=-1.6, wave=.8), va=(-50, 40))
N("anxious", alias="nervous", L=dict(w=25, h=27, lid=.1, slope=-.45, iris=.5, wet=.6, by=-1.5, bi=-5, arch=1.2),
  M=dict(w=7, l=-1.2, r=-1.2, wave=1.4), acc="sweat", flags=F_TREMBLE | F_LOOK_SIDE, va=(-60, 70))
N("scared", alias="panic", L=dict(w=28, h=32, lid=0, iris=.32, wet=.5, by=-5.5, bi=-4.5, bo=-1, arch=2),
  M=dict(w=9, o=6, mu=2, l=-2.6, r=-2.6, teeth=.7), acc="sweat", flags=F_TREMBLE, va=(-80, 90))
N("terrified", alias="panic", L=dict(w=29, h=34, lid=0, iris=.26, wet=.3, by=-7, bi=-5, bo=-1, arch=2),
  M=dict(w=10.5, o=10, mu=4.5, l=-2, r=-2, teeth=.8), acc="sweat", flags=F_TREMBLE | F_JIGGLE, va=(-95, 100))
N("disgusted", alias="serious", L=dict(w=26, h=21, lid=.34, lidB=.15, slope=.5, iris=.5, wet=.1, by=2, bi=4.5, arch=0),
  M=dict(w=8, o=1.8, l=-3.2, r=-1.2, x=1, wave=.5, teeth=.5), tilt=-2, va=(-70, 30))
N("contempt", alias="smug", L=dict(w=26, h=22, lid=.36, slope=.1, iris=.55, wet=.2, by=0, bi=0, arch=1),
  R=dict(by=-2.5, bo=-2),
  M=dict(w=7, l=-1.6, r=3.6, x=1), flags=F_LOOK_SIDE, va=(-40, 10))
N("annoyed", alias="serious", L=dict(w=26, h=22, lid=.38, lidB=.08, slope=.25, iris=.54, wet=.15, by=2, bi=2.5, arch=.3),
  M=dict(w=6, l=-1, r=-1), flags=F_LOOK_SIDE, va=(-40, 30))
N("frustrated", alias="angry", L=dict(w=26, h=22, lid=.26, slope=.6, iris=.5, wet=.1, by=1.5, bi=5.5, arch=-.3),
  M=dict(w=9, o=2, l=-2, r=-2, teeth=1), acc="vein", flags=F_TREMBLE, va=(-70, 70))
N("furious", alias="angry", L=dict(w=27, h=22, lid=.3, slope=.9, iris=.42, wet=0, by=2.5, bi=6.5, bo=-1.5, arch=-.8),
  M=dict(w=10, o=4.2, l=-3.2, r=-3.2, teeth=1), acc="vein", flags=F_TREMBLE, va=(-95, 95))
N("sulky", alias="pout", L=dict(w=25, h=23, lid=.2, slope=-.2, dy=2, iris=.62, wet=.5, by=1, bi=-2.2, bo=1, arch=.5),
  M=dict(w=5, l=-2.8, r=-2.8), blush=1, flags=F_AVERT, va=(-40, -10))
N("sorry", alias="sad", L=dict(w=25, h=25, lid=.1, slope=-.45, dy=2, iris=.6, wet=1, by=0, bi=-5.5, bo=1, arch=1.2),
  M=dict(w=5, l=-1.2, r=-1.2, x=.5), flags=F_AVERT, va=(-30, -10))
N("embarrassed", alias="shy", L=dict(w=25, h=24, lid=.1, iris=.58, wet=.6, by=0, bi=-2.2, arch=1.5),
  M=dict(w=6, l=1, r=1, wave=.6), blush=2, acc="sweat", flags=F_AVERT, va=(-10, 40))
N("flustered", alias="nervous", L=dict(w=26, h=28, lid=0, iris=.5, wet=.8, by=-3, bi=-3.5, arch=2),
  M=dict(w=6, o=2, l=-.6, r=-.6, wave=1), blush=2, acc="sweat", flags=F_TREMBLE, va=(0, 80))
N("flirty", alias="wink", L=dict(w=26, h=23, lid=.3, cheek=.1, iris=.62, wet=.8, by=-1, arch=1.8),
  R=dict(lid=.5, cheek=.32, by=-3.5, bo=-2),
  M=dict(w=8, l=2, r=4.4, o=1), blush=1, tilt=2, va=(60, 50))
N("affection", alias="love", L=dict(w=27, h=25, lid=.1, cheek=.14, iris=.82, wet=1, by=-1, bi=-2.2, arch=2),
  M=dict(w=7, l=2.8, r=2.8), blush=2, acc="heart", va=(80, 20))
N("melt", alias="bliss", L=dict(w=28, h=24), M=dict(w=7, l=3, r=3, wave=.6), glyph="arch", blush=2, va=(80, -20))
N("hurt", alias="sad", L=dict(w=25, h=26, lid=.14, slope=-.55, dy=2, iris=.6, wet=1, by=0, bi=-5.5, bo=1, arch=1),
  M=dict(w=6, o=1, l=-2, r=-2, wave=1.2), va=(-70, 10))
N("teary", alias="sad", L=dict(w=26, h=26, lid=.14, slope=-.5, dy=1, iris=.62, wet=1, by=0, bi=-4.5, arch=1.2),
  M=dict(w=6, l=-1.6, r=-1.6, wave=1), acc="tear", va=(-60, -10))
N("lonely", alias="sad", L=dict(w=25, h=25, lid=.2, slope=-.35, dy=2, iris=.58, wet=.8, by=1, bi=-3, arch=.8),
  M=dict(w=5, l=-1.2, r=-1.2), flags=F_LOOK_DOWN, va=(-50, -50))
N("tired", alias="sleepy", L=dict(w=26, h=23, lid=.48, lidB=.12, dy=3, iris=.58, wet=.3, by=2, bi=-1, arch=.8),
  M=dict(w=6, l=-.6, r=-.6), va=(-30, -70))
N("exhausted", alias="sleepy", L=dict(w=26, h=22, lid=.76, lidB=.1, dy=4, iris=.55, wet=.2, by=3, bi=-2, arch=.5),
  M=dict(w=7, o=3, mu=1, l=-1, r=-1), va=(-50, -95))
N("sigh", alias="bliss", L=dict(w=26, h=22, lid=.62, dy=3, iris=.58, wet=.4, by=0, bi=-2, arch=1.4),
  M=dict(w=6, o=4, mu=2, l=0, r=0), acc="puff", va=(-10, -50))
N("sneeze", alias="dizzy", L=dict(w=26, h=24, by=3, bi=2, arch=0),
  M=dict(w=9, o=8.5, mu=3, l=1, r=1, teeth=.6), glyph="chevron", flags=F_TREMBLE, va=(-10, 70))
N("determined", alias="serious", L=dict(w=26, h=22, lid=.2, slope=.5, iris=.5, wet=.2, by=1, bi=4, arch=.2),
  M=dict(w=7, l=-.4, r=-.4), va=(20, 70))
N("concentrate", alias="focus", L=dict(w=26, h=22, lid=.14, lidB=.1, slope=.25, iris=.5, wet=.2, by=1, bi=2, arch=.5),
  M=dict(w=4.5, o=1.8, l=0, r=0, tongue=.9, x=2.5), flags=F_LOOK_DOWN, va=(10, 50))
N("awe", alias="wow", L=dict(w=30, h=30, lid=0, iris=.74, wet=1, by=-5, bi=-2, arch=2.8),
  M=dict(w=5, o=4, mu=2, l=0, r=0), acc="sparkle", flags=F_LOOK_UP, va=(80, 60))
N("gloomy", alias="sad", L=dict(w=26, h=24, lid=.26, slope=-.3, dy=2, iris=.58, wet=.4, by=1, bi=-2, arch=.5),
  M=dict(w=7, l=-2.6, r=-2.6), va=(-60, -50))
N("playful", alias="blep", L=dict(w=26, h=23, iris=.64, wet=.8, by=-1.5, arch=2),
  R=dict(lid=.62, cheek=.75, by=1, bi=0.5, bo=0, arch=.5),
  M=dict(w=8, o=2.4, l=3.2, r=3.2, tongue=1, x=2), blush=1, tilt=-2, va=(80, 70))
N("grumble", alias="angry", L=dict(w=26, h=22, lid=.3, slope=.3, dy=2, iris=.55, wet=.1, by=2, bi=2.5, arch=.2),
  M=dict(w=6, l=-2, r=-2, wave=.4), va=(-40, 10))
N("listening", alias="neutral", L=dict(w=26, h=26, lid=.02, iris=.6, wet=.6, by=-1.5, bi=0, arch=1.8),
  R=dict(by=-2.5), M=dict(w=5, l=.5, r=.5), tilt=3, va=(20, 20))

# ---------------------------------------------------------------------
#  the 17 classic mouth shapes in human form (the host can still pick one)
# ---------------------------------------------------------------------
MOUTHS = ["none", "smile", "tiny", "grin", "laugh", "frown", "pout", "flat", "omega",
          "kiss", "wail", "o", "snore", "yawn", "smirk", "wavy", "tongue"]
HM_PRESET = {
    "none":   mouth(w=2, l=0, r=0),
    "smile":  mouth(w=7, l=2.6, r=2.6),
    "tiny":   mouth(w=3.5, l=1.2, r=1.2),
    "grin":   mouth(w=9, o=3, l=3.6, r=3.6, teeth=.6),
    "laugh":  mouth(w=11, o=9, l=4.2, r=4.2, teeth=1, tongue=.7),
    "frown":  mouth(w=7, l=-2.6, r=-2.6),
    "pout":   mouth(w=4.5, l=-2.8, r=-2.8),
    "flat":   mouth(w=6, l=0, r=0),
    "omega":  mouth(w=6, l=1.5, r=1.5, wave=.5),
    "kiss":   mouth(w=2.6, o=2.6, mu=1.3),
    "wail":   mouth(w=10, o=8, mu=1, l=-3, r=-3, teeth=.2),
    "o":      mouth(w=4, o=7, mu=3.5, l=0, r=0),
    "snore":  mouth(w=4, o=2.2, mu=1),
    "yawn":   mouth(w=7.5, o=10, mu=5),
    "smirk":  mouth(w=8, l=.8, r=4.2),
    "wavy":   mouth(w=8, l=-.5, r=-.5, wave=1.5),
    "tongue": mouth(w=7, o=2, l=2.8, r=2.8, tongue=1),
}
