#!/usr/bin/env python3
"""Sound forge: synthesises placeholder sound effects into assets/sounds/ and writes sounds.txt.

    python3 tools/sound_forge.py         (or ./build.sh sounds)

Every sound here is a stand-in made from noise, tones and filters. Swap any of them for a real recording
by editing assets/sounds/sounds.txt (the forge won't overwrite a sounds.txt you've edited unless you pass
--force; the .wav files it makes are always rewritten).
"""
import os, sys, wave
import numpy as np
from scipy import signal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets', 'sounds')
SR = 22050
R = np.random.default_rng(7)

# ------------------------------------------------------------------ building blocks
def t_(d): return np.arange(int(d * SR)) / SR
def noise(d): return R.uniform(-1, 1, int(d * SR))
def env_exp(d, k): return np.exp(-t_(d) * k)
def env_ad(d, a, k):                      # attack then exponential decay
    t = t_(d); e = np.minimum(t / max(a, 1e-4), 1.0); return e * np.exp(-np.maximum(t - a, 0) * k)
def bp(x, lo, hi, order=2): b, a = signal.butter(order, [lo / (SR / 2), min(hi / (SR / 2), 0.99)], 'band'); return signal.lfilter(b, a, x)
def lp(x, f, order=2): b, a = signal.butter(order, min(f / (SR / 2), 0.99), 'low'); return signal.lfilter(b, a, x)
def hp(x, f, order=2): b, a = signal.butter(order, f / (SR / 2), 'high'); return signal.lfilter(b, a, x)
def sine(f, d, f2=None):
    t = t_(d); f2 = f if f2 is None else f2; ph = 2 * np.pi * np.cumsum(np.linspace(f, f2, len(t))) / SR; return np.sin(ph)
def saw(f, d, jitter=0.0):
    t = t_(d); fr = f * (1 + jitter * lp(R.standard_normal(len(t)), 8)); ph = np.cumsum(fr) / SR; return 2 * (ph % 1) - 1
def pad(x, d): n = int(d * SR); return np.concatenate([x, np.zeros(max(0, n - len(x)))])[:max(n, len(x))]
def mix(*xs):
    n = max(len(x) for x in xs); o = np.zeros(n)
    for x in xs: o[:len(x)] += x
    return o
def at(x, start, total):                  # place x at start seconds in a buffer total seconds long
    o = np.zeros(int(total * SR)); i = int(start * SR); j = min(len(o), i + len(x)); o[i:j] += x[:j - i]; return o
def reverb(x, size=0.35, wet=0.25):
    ir = R.standard_normal(int(size * SR)) * np.exp(-t_(size) * (6 / size)); ir = lp(ir, 3500); ir /= np.abs(ir).sum() / 8
    return x * (1 - wet) + signal.fftconvolve(x, ir)[:len(x)] * wet
def norm(x, peak=0.9): m = np.abs(x).max(); return x if m < 1e-9 else x / m * peak
def write(name, x, peak=0.9):
    x = norm(x, peak); x = np.concatenate([x, np.zeros(int(0.01 * SR))])
    with wave.open(os.path.join(OUT, name), 'w') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype(np.int16).tobytes())
    return name

# ------------------------------------------------------------------ the sounds
def gunshot(bright, length, thump):
    d = length; crack = hp(noise(d), 1500 if bright else 900) * env_exp(d, 60)
    body = bp(noise(d), 200, 2500) * env_exp(d, 14)
    boom = sine(thump, d, thump * 0.4) * env_exp(d, 18)
    tail = lp(noise(d), 1200) * env_ad(d, 0.03, 4) * 0.35
    return reverb(mix(crack * 1.2, body, boom * 1.1, tail), 0.5, 0.3)

def click(f=3000, d=0.025): return bp(noise(d), f * 0.6, f * 1.4) * env_exp(d, 220)

def reload():
    d = 0.9
    return mix(at(click(2400), 0.05, d), at(bp(noise(0.18), 800, 3000) * env_ad(0.18, 0.04, 14) * 0.5, 0.25, d),
               at(click(3200) * 1.3, 0.55, d), at(click(1800), 0.62, d))

def impact_wall():
    d = 0.25; return mix(hp(noise(d), 2000) * env_exp(d, 70), at(bp(noise(0.15), 300, 1500) * env_exp(0.15, 30) * 0.6, 0.01, d))

def impact_flesh():
    d = 0.22; return mix(lp(noise(d), 700) * env_exp(d, 25), sine(160, d, 70) * env_exp(d, 30) * 0.7)

def formant(x, f1, f2, f3=2500):
    return bp(x, f1 * 0.8, f1 * 1.2) * 1.0 + bp(x, f2 * 0.85, f2 * 1.15) * 0.6 + bp(x, f3 * 0.9, f3 * 1.1) * 0.2

def groan(base=95, d=1.3, vowel=(650, 1050), snarl=0.0, rise=0.0):
    t = t_(d); src = saw(base, d, 0.06) * (1 + rise * t / d)
    src = src + 0.35 * noise(d)                                  # breath
    v = formant(src, *vowel)
    if snarl: v = np.tanh(v * (1 + snarl * 6)) * 0.7 + hp(noise(d), 1500) * snarl * 0.3 * env_ad(d, 0.05, 3)
    e = env_ad(d, 0.12 * d, 1.8 / d) * (0.8 + 0.2 * np.sin(2 * np.pi * 5 * t))
    return reverb(v * e, 0.3, 0.2)

def die():
    d = 1.1; g = groan(80, d, (500, 900), 0.3) * np.linspace(1, 0.2, int(d * SR))
    gurgle = bp(noise(d), 200, 700) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 14 * t_(d)))) * env_exp(d, 3) * 0.6
    return mix(g, gurgle, at(impact_flesh(), 0.7, d))

STEP = {   # surface: (filter lo, hi, decay, low thump freq, extra)
    'hard':   (1500, 6000, 70, 120, None), 'tile': (2500, 8000, 90, 0, 'click'),
    'wood':   (300, 1800, 40, 180, 'ring'), 'carpet': (100, 700, 45, 90, None),
    'grass':  (600, 4000, 25, 0, 'rustle'), 'gravel': (1200, 7000, 30, 0, 'crunch'),
    'metal':  (800, 5000, 30, 0, 'clang'), 'glass': (3000, 9000, 60, 0, 'tinkle'),
}
def footstep(kind):
    lo, hi, k, thump, extra = STEP[kind]; d = 0.18
    x = bp(noise(d), lo, hi) * env_exp(d, k)
    if thump: x = mix(x, sine(thump, d, thump * 0.6) * env_exp(d, 40) * 0.5)
    if extra == 'ring': x = mix(x, (sine(420, d) + 0.5 * sine(910, d)) * env_exp(d, 35) * 0.25)
    if extra == 'rustle': x = x * (0.6 + 0.4 * np.abs(lp(R.standard_normal(len(x)), 60)))
    if extra == 'crunch' or extra == 'tinkle':
        n = 12 if extra == 'crunch' else 8
        for _ in range(n):
            s = R.uniform(0, 0.08); f = R.uniform(2000, 6000) if extra == 'crunch' else R.uniform(3500, 8000)
            x = mix(x, at(sine(f, 0.03) * env_exp(0.03, 150) * R.uniform(0.2, 0.5), s, d))
    if extra == 'clang': x = mix(x, (sine(310, d) + 0.6 * sine(740, d) + 0.4 * sine(1290, d)) * env_exp(d, 20) * 0.35)
    if extra == 'click': x = mix(x, click(4000) * 0.6)
    return x

def glass_smash():
    d = 1.4; x = hp(noise(0.08), 2000) * env_exp(0.08, 40); x = pad(x, d)
    for _ in range(70):
        s = R.exponential(0.18); f = R.uniform(2200, 7500); dur = R.uniform(0.03, 0.15)
        if s < d - dur: x = mix(x, at(sine(f, dur) * env_exp(dur, R.uniform(30, 90)) * R.uniform(0.1, 0.5), s, d))
    x = mix(x, hp(noise(d), 3000) * env_ad(d, 0.01, 5) * 0.25)
    return reverb(x, 0.4, 0.25)

def light_pop():
    d = 0.6; pop = sine(220, 0.08, 90) * env_exp(0.08, 40); x = pad(mix(pop, hp(noise(0.05), 3000) * env_exp(0.05, 60)), d)
    for _ in range(14):
        s = 0.05 + R.exponential(0.12); f = R.uniform(3000, 8000)
        if s < 0.5: x = mix(x, at(sine(f, 0.05) * env_exp(0.05, 80) * 0.25, s, d))
    return x

def creak(d=0.7, f0=230, f1=420):
    t = t_(d); f = f0 + (f1 - f0) * (0.5 + 0.5 * np.sin(2 * np.pi * 1.3 * t)) + 30 * lp(R.standard_normal(len(t)), 20)
    ph = np.cumsum(f) / SR; x = 2 * (ph % 1) - 1
    grain = (lp(R.standard_normal(len(t)), 40) > 0.3).astype(float) * 0.6 + 0.4
    return bp(x * grain, 300, 2500) * env_ad(d, 0.08, 2.5)

def thud(f=90, d=0.35, k=14, bright=600): return mix(sine(f, d, f * 0.6) * env_exp(d, k), lp(noise(d), bright) * env_exp(d, k * 1.8) * 0.7)

def door_close(): return mix(thud(110, 0.35, 16, 900), at(click(1800) * 0.7, 0.02, 0.35))
def door_slam(): return reverb(mix(thud(80, 0.6, 9, 1200) * 1.3, at(bp(noise(0.3), 1500, 5000) * env_exp(0.3, 25) * 0.4, 0.01, 0.6)), 0.4, 0.3)
def door_bash(): return reverb(mix(thud(70, 0.5, 10, 700) * 1.4, at(bp(noise(0.2), 600, 2500) * env_exp(0.2, 30) * 0.5, 0.0, 0.5)), 0.3, 0.25)
def door_break():
    d = 1.0; x = door_bash(); x = pad(x, d)
    for _ in range(25):
        s = R.uniform(0.02, 0.5); x = mix(x, at(bp(noise(0.06), 800, 4000) * env_exp(0.06, 60) * R.uniform(0.2, 0.6), s, d))
    return x
def door_slide(): d = 0.8; return bp(noise(d), 120, 900) * env_ad(d, 0.1, 3) * (0.7 + 0.3 * np.sin(2 * np.pi * 9 * t_(d)))
def door_auto(): d = 0.9; return mix(bp(noise(d), 400, 2500) * env_ad(d, 0.2, 3) * 0.6, sine(180, d) * env_ad(d, 0.1, 3) * 0.15)
def door_locked():
    d = 0.4; return mix(*[at(click(R.uniform(1800, 3200)) * R.uniform(0.6, 1), s, d) for s in (0.0, 0.07, 0.15, 0.21)])
def door_unlock(): d = 0.4; return mix(at(click(2600), 0, d), at(click(2000) * 1.3, 0.12, d), at(thud(300, 0.15, 30, 2000) * 0.5, 0.13, d))
def garage_roll():
    d = 2.6; t = t_(d); rattle = bp(noise(d), 300, 3000) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 16 * t)))
    return reverb(mix(rattle * env_ad(d, 0.3, 0.6) * 0.7, sine(60, d) * env_ad(d, 0.3, 0.8) * 0.2), 0.5, 0.3)
def garage_upover(): d = 1.8; return reverb(mix(creak(1.3, 300, 700) * 0.8, at(thud(70, 0.5, 8, 1500), 1.25, d), at(bp(noise(0.4), 1000, 4000) * env_exp(0.4, 8) * 0.3, 0.2, d)), 0.5, 0.3)
def crowbar(): d = 0.6; return mix(creak(0.5, 500, 900) * 0.8, at(click(2200) * 0.8, 0.45, d))

def explosion():
    d = 3.0; t = t_(d)
    boom = lp(noise(d), 300, 4) * env_ad(d, 0.01, 1.6) * 3
    sub = sine(55, d, 28) * env_ad(d, 0.005, 2.2) * 1.2
    crack = hp(noise(0.2), 800) * env_exp(0.2, 18)
    debris = pad(np.zeros(1), d)
    for _ in range(30):
        s = R.uniform(0.2, 2.0); debris = mix(debris, at(bp(noise(0.05), 600, 4000) * env_exp(0.05, 50) * R.uniform(0.05, 0.2), s, d))
    return reverb(mix(boom, sub, crack, debris), 0.9, 0.35)

def barrel_hit(): d = 0.5; return mix(click(3000) * 0.8, (sine(380, d) + 0.6 * sine(830, d) + 0.3 * sine(1460, d)) * env_exp(d, 12) * 0.5)
def fire_ignite(): d = 0.9; return mix(lp(noise(d), 1500) * env_ad(d, 0.15, 3), bp(noise(d), 200, 800) * env_ad(d, 0.05, 4) * 0.6)
def fire_crackle():
    d = 0.6; x = lp(noise(d), 800) * 0.15
    for _ in range(10):
        s = R.uniform(0, 0.55); x = mix(x, at(hp(noise(0.012), 1500) * R.uniform(0.3, 1.0), s, d))
    return x
def whoosh(d=0.25, lo=300, hi=2500): return bp(noise(d), lo, hi) * env_ad(d, d * 0.4, 8 / d)
def land(): return mix(thud(90, 0.25, 20, 500), whoosh(0.12, 400, 2000) * 0.3)
def vault(): d = 0.6; return mix(whoosh(0.35, 300, 2000), at(bp(noise(0.25), 800, 3000) * env_exp(0.25, 12) * 0.4, 0.1, d), at(land(), 0.33, d))
def pickup_key():
    d = 0.5; return mix(*[at(sine(f, 0.12) * env_exp(0.12, 25) * 0.4, s, d) for f, s in ((2600, 0), (3400, 0.06), (4100, 0.11))])
def pickup_heavy(): d = 0.4; return mix(barrel_hit() * 0.6, at(thud(140, 0.2, 25, 800) * 0.5, 0.05, d))
def torch_click(): return mix(click(3500), at(click(2500) * 0.7, 0.05, 0.1))

def distant_siren():
    d = 6.0; t = t_(d); f = 700 + 220 * np.sin(2 * np.pi * 0.45 * t); ph = np.cumsum(f) / SR
    x = np.sin(2 * np.pi * ph) + 0.3 * np.sin(4 * np.pi * ph)
    x = lp(x, 1200) * env_ad(d, 1.5, 0.5)
    return reverb(x, 1.2, 0.6) * 0.5
def distant_dog():
    d = 3.0; x = np.zeros(int(d * SR))
    for s in (0.2, 0.55, 1.6, 1.9, 2.25):
        b = formant(saw(R.uniform(380, 460), 0.18, 0.05) + noise(0.18) * 0.4, 700, 1300) * env_ad(0.18, 0.02, 12)
        x = mix(x, at(b, s, d))
    return reverb(lp(x, 1500), 1.0, 0.6) * 0.5
def ambience(d=24.0):
    t = t_(d); wind = lp(noise(d), 500, 3) * (0.5 + 0.35 * np.sin(2 * np.pi * t / 7.3) + 0.15 * np.sin(2 * np.pi * t / 2.9))
    hum = (sine(50, d) + 0.5 * sine(100, d)) * 0.03
    x = wind + hum
    f = int(1.5 * SR); x[:f] *= np.linspace(0, 1, f); x[-f:] *= np.linspace(1, 0, f)            # loop crossfade
    x[:f] += x[-f:][::-1] * 0                                                                   # (kept simple: fade in/out)
    return x

# ------------------------------------------------------------------ build
def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []   # event, files, volume, wobble, voices, range
    def ev(name, files, vol=0.8, wob=0.05, voices=3, rng=500): rows.append((name, ','.join(files), vol, wob, voices, rng))
    v = lambda base, fn, n: [write('%s_%d.wav' % (base, i + 1), fn()) for i in range(n)]
    ev('rifle_shot', v('rifle', lambda: gunshot(True, 0.7, 110), 3), 0.9, 0.05, 6, 900)
    ev('pistol_shot', v('pistol', lambda: gunshot(False, 0.5, 140), 3), 0.8, 0.06, 5, 800)
    ev('reload', [write('reload.wav', reload())], 0.6, 0.03, 2, 300)
    ev('bullet_wall', v('hit_wall', impact_wall, 3), 0.45, 0.1, 4, 400)
    ev('bullet_flesh', v('hit_flesh', impact_flesh, 3), 0.55, 0.1, 4, 400)
    ev('zombie_groan', v('groan', lambda: groan(R.uniform(80, 110), R.uniform(1.0, 1.7), (R.uniform(550, 700), R.uniform(900, 1150))), 5), 0.55, 0.12, 4, 450)
    ev('zombie_idle', v('moan', lambda: groan(R.uniform(70, 90), R.uniform(1.5, 2.2), (500, 850)) * 0.7, 3), 0.35, 0.1, 3, 350)
    ev('zombie_alert', v('snarl', lambda: groan(R.uniform(120, 150), 0.7, (750, 1250), 0.6, 0.5), 3), 0.7, 0.1, 3, 500)
    ev('zombie_attack', v('bite', lambda: groan(140, 0.4, (800, 1400), 0.9, 0.3), 3), 0.7, 0.1, 3, 300)
    ev('zombie_die', v('zdie', die, 3), 0.6, 0.08, 3, 450)
    for s in STEP: ev('step_' + s, v('step_' + s, lambda s=s: footstep(s), 4), 0.35 if s != 'glass' else 0.4, 0.08, 4, 220)
    ev('glass_smash', v('glass', glass_smash, 2), 0.85, 0.06, 3, 700)
    ev('light_pop', [write('light_pop.wav', light_pop())], 0.6, 0.1, 2, 500)
    ev('door_open', v('creak', lambda: creak(R.uniform(0.5, 0.9), R.uniform(200, 260), R.uniform(380, 480)), 3), 0.45, 0.08, 3, 350)
    ev('door_close', [write('door_close.wav', door_close())], 0.55, 0.06, 3, 400)
    ev('door_slam', [write('door_slam.wav', door_slam())], 0.8, 0.05, 2, 600)
    ev('door_bang', [write('door_bang.wav', door_bash())], 0.6, 0.08, 2, 500)
    ev('door_bash', v('bash', door_bash, 2), 0.75, 0.08, 3, 600)
    ev('door_break', [write('door_break.wav', door_break())], 0.85, 0.05, 2, 700)
    ev('door_slide', [write('door_slide.wav', door_slide())], 0.45, 0.05, 2, 350)
    ev('door_auto', [write('door_auto.wav', door_auto())], 0.45, 0.04, 2, 350)
    ev('door_locked', [write('door_locked.wav', door_locked())], 0.6, 0.05, 2, 250)
    ev('door_unlock', [write('door_unlock.wav', door_unlock())], 0.6, 0.03, 2, 250)
    ev('garage_roll', [write('garage_roll.wav', garage_roll())], 0.75, 0.04, 2, 700)
    ev('garage_upover', [write('garage_upover.wav', garage_upover())], 0.75, 0.04, 2, 700)
    ev('crowbar', [write('crowbar.wav', crowbar())], 0.6, 0.08, 2, 400)
    ev('explosion', [write('explosion.wav', explosion())], 1.0, 0.06, 3, 1400)
    ev('barrel_hit', [write('barrel_hit.wav', barrel_hit())], 0.55, 0.08, 3, 450)
    ev('fire_ignite', [write('fire_ignite.wav', fire_ignite())], 0.6, 0.08, 2, 500)
    ev('fire_crackle', v('crackle', fire_crackle, 3), 0.35, 0.1, 3, 300)
    ev('jump', [write('jump.wav', whoosh())], 0.35, 0.08, 2, 250)
    ev('land', [write('land.wav', land())], 0.45, 0.08, 2, 250)
    ev('vault', [write('vault.wav', vault())], 0.55, 0.05, 2, 300)
    ev('pickup_key', [write('pickup_key.wav', pickup_key())], 0.6, 0.02, 1, 0)
    ev('pickup_crowbar', [write('pickup_crowbar.wav', pickup_heavy())], 0.6, 0.03, 1, 0)
    ev('torch_click', [write('torch_click.wav', torch_click())], 0.5, 0.05, 2, 150)
    ev('distant_siren', [write('distant_siren.wav', distant_siren())], 0.35, 0.06, 1, 0)
    ev('distant_dog', [write('distant_dog.wav', distant_dog())], 0.3, 0.1, 1, 0)
    write('ambience_night.wav', ambience(), 0.5)
    # combat and inventory (added after the rest so the earlier files come out the same)
    ev('shotgun_shot', v('shotgun', lambda: reverb(mix(gunshot(False, 0.8, 80) * 1.2, lp(noise(0.5), 2500) * env_exp(0.5, 7) * 0.6), 0.4, 0.2), 2), 1.0, 0.05, 4, 1000)
    ev('dry_fire', [write('dry_fire.wav', click(2800, 0.03))], 0.5, 0.05, 2, 150)
    ev('weapon_switch', [write('weapon_switch.wav', mix(click(1800), at(click(2400) * 0.7, 0.08, 0.15)))], 0.45, 0.05, 2, 150)
    ev('melee_swing', [write('melee_swing.wav', whoosh(0.2, 600, 3500))], 0.5, 0.1, 2, 200)
    ev('melee_hit', v('melee_hit', lambda: mix(thud(R.uniform(90, 130), 0.25, 18, 900), impact_flesh() * 0.6), 2), 0.7, 0.1, 3, 300)
    ev('player_hurt', v('hurt', lambda: groan(R.uniform(160, 200), 0.35, (700, 1300), 0.3, 0.2) * 0.8, 3), 0.7, 0.06, 2, 0)
    ev('armour_hit', [write('armour_hit.wav', mix(barrel_hit() * 0.5, thud(160, 0.15, 30, 1200) * 0.6))], 0.6, 0.08, 2, 0)
    ev('player_down', [write('player_down.wav', mix(groan(130, 0.9, (600, 1000), 0.2, -0.4), at(thud(80, 0.3, 14, 500), 0.3, 0.9)))], 0.8, 0.03, 1, 0)
    ev('player_revive', [write('player_revive.wav', mix(sine(440, 0.25) * env_exp(0.25, 10) * 0.3, at(sine(660, 0.3) * env_exp(0.3, 8) * 0.3, 0.12, 0.42)))], 0.6, 0.0, 1, 0)
    ev('player_die', [write('player_die.wav', die())], 0.8, 0.02, 1, 0)
    ev('medkit', [write('medkit.wav', mix(bp(noise(0.5), 1500, 6000) * env_ad(0.5, 0.2, 6) * 0.4, at(click(2000), 0.45, 0.6)))], 0.5, 0.03, 1, 0)
    ev('game_over', [write('game_over.wav', reverb(mix(sine(110, 2.0, 70) * env_exp(2.0, 1.5) * 0.6, sine(165, 2.0, 100) * env_exp(2.0, 1.8) * 0.4), 0.6, 0.4))], 0.7, 0.0, 1, 0)
    ev('pickup_ammo', [write('pickup_ammo.wav', mix(click(2200), at(click(1600) * 0.8, 0.06, 0.2), at(click(2600) * 0.6, 0.12, 0.2)))], 0.55, 0.05, 1, 0)
    ev('pickup_medkit', [write('pickup_medkit.wav', pickup_key())], 0.55, 0.03, 1, 0)
    ev('pickup_armour', [write('pickup_armour.wav', mix(thud(120, 0.3, 14, 700), at(bp(noise(0.3), 800, 3000) * env_exp(0.3, 12) * 0.4, 0.05, 0.35)))], 0.6, 0.03, 1, 0)
    ev('pickup_weapon', [write('pickup_weapon.wav', pickup_heavy())], 0.6, 0.03, 1, 0)
    path = os.path.join(OUT, 'sounds.txt')
    if os.path.exists(path) and '--force' not in sys.argv and '# made by tools/sound_forge.py' not in open(path).read(200):
        print('sounds.txt has been edited by hand: left alone (pass --force to overwrite)'); return
    with open(path, 'w') as f:
        f.write('# made by tools/sound_forge.py (placeholders). Edit freely: once you change this first line the forge leaves the file alone.\n')
        f.write('# event            file[,file...]                                   volume wobble voices range\n')
        for r in rows: f.write('%-18s %-50s %5.2f %5.2f %3d %5d\n' % r)
        f.write('# ambience_night.wav loops in the background (replace the file to change it)\n')
    print('sounds: %d events, %d files -> assets/sounds' % (len(rows), len([n for n in os.listdir(OUT) if n.endswith('.wav')])))

if __name__ == '__main__':
    main()
