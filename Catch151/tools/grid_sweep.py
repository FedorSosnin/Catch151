#!/usr/bin/env python3
# The pixel grid sweep: every screen shot on a test copy (own save, own buddy port, no relay), then each shot checked
# for detail finer than the 2 px grid (an aligned 2x2 block whose four pixels differ), inside the round screen.
# usage: python3 -I tools/grid_sweep.py [only-substring]   (from Catch151, after building build/host_shot: host/README.md)
#   -> build/grid-sweep/report.txt (off-grid cells a shot, worst first) and marked/<screen>-<shot>.png (them in red)
# Each run is a test copy: its own save, its own buddy port, no relay. Needs Pillow.
import os, sys, subprocess, concurrent.futures as cf
from PIL import Image
C = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SW = os.path.join(C, 'build', 'grid-sweep')
BASE = 'SER HOLIDAY {hol}\nSER TIME {time}\nSER SPEC {spec}\nSER LVL {lvl}\nSER NEEDS 90 60 35 15\nWAIT 4000\n'
HOLD = 'DOWN 233 240\nWAIT 800\nUP 233 240\nWAIT 400\n'
RING = {'stats': (233, 92), 'medals': (378, 206), 'settings': (366, 335), 'sound': (100, 335), 'dex': (88, 206)}
NEXT = 'SWIPE 360 230 110 230\nWAIT 900\n'
def ring(k): return HOLD + 'TAP %d %d\nWAIT 1200\n' % RING[k]
def game(g, bot='', extra=''):
    return 'SER PLAY %d\nWAIT 1800\nSHOT i.ppm\nTAP 233 333\nWAIT 1500\n%sWAIT 2500\nSHOT p1.ppm\nWAIT 5000\nSHOT p2.ppm\n%s' % (g, ('SER %s\n' % bot) if bot else '', extra)
S = {
 # home
 'home': 'SHOT a.ppm\n',
 'home_holiday': ('SHOT a.ppm\n', dict(hol=1)),
 'home_night': ('SHOT a.ppm\n', dict(time=1796342400)),
 'home_party': 'SER FAKEBUDDY 133 28 EEVEE\nSER FAKEBUDDY 7 24\nWAIT 9000\nSHOT a.ppm\n',
 'home_crowd': 'SER FAKEBUDDY 133 28 EEVEE\nSER FAKEBUDDY 7 24\nSER FAKEBUDDY 1 20\nSER FAKEBUDDY 4 20\nWAIT 9000\nSHOT a.ppm\n',
 'home_sleep': 'TAP 306 392\nWAIT 3000\nSHOT a.ppm\n',
 'home_walk': 'SER WALK\nWAIT 3000\nSHOT a.ppm\n',
 'home_bag': 'TAP 232 408\nWAIT 1500\nSHOT a.ppm\n',
 'home_beach': ('SHOT a.ppm\n', dict(spec=130)),
 'home_cave': ('SHOT a.ppm\n', dict(spec=95)),
 'home_mansion': ('SHOT a.ppm\n', dict(spec=150)),
 'home_field': ('SHOT a.ppm\n', dict(spec=6)),
 'ring': HOLD + 'SHOT a.ppm\n',
 # the ring's pages
 'stats': ring('stats') + 'SHOT a.ppm\n' + NEXT + 'SHOT b.ppm\n' + NEXT + 'SHOT c.ppm\n' + NEXT + 'SHOT d.ppm\n',
 'medals': ring('medals') + 'SHOT a.ppm\nTAP 110 180\nWAIT 1200\nSHOT b.ppm\n',
 'settings': ring('settings') + 'SHOT a.ppm\nTAP 436 228\nWAIT 1200\nSHOT b.ppm\nTAP 436 228\nWAIT 1200\nSHOT c.ppm\n',
 'sound': ring('sound') + 'SHOT a.ppm\n',
 'dex': ring('dex') + 'SHOT a.ppm\n' + NEXT + 'SHOT b.ppm\nTAP 150 200\nWAIT 1500\nSHOT c.ppm\n',
 'trophies': 'SER TROPHIES\nWAIT 2500\nSHOT a.ppm\n',
 'lv100': 'SER LVOPEN\nWAIT 2500\nSHOT a.ppm\n',
 'keyboard': 'SER KEYBOARD\nWAIT 2000\nSHOT a.ppm\n',
 'gamertag': 'SER GAMERTAG\nWAIT 2000\nSHOT a.ppm\n',
 'cloud': 'SER CLOUD\nWAIT 2500\nSHOT a.ppm\n',
 'board': 'SER BOARDTEST\nWAIT 3000\nSHOT a.ppm\n',
 'board_rush': 'SER BOARDTEST\nWAIT 500\nSER LBPAGE 9\nWAIT 2500\nSHOT a.ppm\n',  # (Berry Defend's: each one's wave)
 'startup': 'SER STARTUP\nWAIT 1500\nSHOT a.ppm\nWAIT 3000\nSHOT b.ppm\nWAIT 4000\nSHOT c.ppm\n',
 'party_boost': 'SER FAKEBUDDY 133 28 EEVEE\nWAIT 6000\nSER PARTY\nWAIT 2000\nSHOT a.ppm\n',  # (the yard behind the balloons)
 'yard_five': 'SER FAKEBUDDY 133 28 EEVEE\nSER FAKEBUDDY 7 24\nSER FAKEBUDDY 1 20\nSER FAKEBUDDY 4 20\nSER VISIT 62\nWAIT 9000\nSHOT a.ppm\nTAP 352 206\nWAIT 2500\nSHOT b.ppm\nWAIT 3000\nSHOT c.ppm\n',
 'yard_beach': ('SER FAKEBUDDY 143 30 SNOR\nWAIT 6000\nSER PARTY\nWAIT 4000\nSHOT a.ppm\n', dict(spec=130)),
 'yard_cave': ('SER FAKEBUDDY 143 30 SNOR\nWAIT 6000\nSER PARTY\nWAIT 4000\nSHOT a.ppm\n', dict(spec=95)),
 'yard_mansion': ('SER FAKEBUDDY 143 30 SNOR\nWAIT 6000\nSER PARTY\nWAIT 4000\nSHOT a.ppm\n', dict(spec=150)),
 'yard_field': ('SER FAKEBUDDY 143 30 SNOR\nWAIT 6000\nSER PARTY\nWAIT 4000\nSHOT a.ppm\n', dict(spec=6)),
 'trade': 'SER FAKEBUDDY 133 28 EEVEE\nWAIT 6000\nSER TRADETEST\nWAIT 2500\nSHOT a.ppm\n',
 'buddy': 'SER FAKEBUDDY 133 28 EEVEE\nWAIT 6000\nTAP 98 210\nWAIT 1500\nSHOT a.ppm\n' + NEXT + 'SHOT b.ppm\n',
 'visit': 'SER VISIT\nWAIT 5000\nSHOT a.ppm\n',
 # battles
 'battle': 'SER WILD 1\nWAIT 6000\nSHOT a.ppm\nTAP 233 366\nWAIT 1400\nSHOT b.ppm\nWAIT 1500\nSHOT c.ppm\n',
 'battle_big': ('SER WILD 95\nWAIT 6000\nSHOT a.ppm\n', dict(spec=130, lvl=40)),
 'battle_win': 'SER WILD 4\nWAIT 6000\nSER BTLWIN\nWAIT 2500\nSHOT a.ppm\nWAIT 3000\nSHOT b.ppm\n',
 'tower': 'SER TOWER\nWAIT 2500\nSHOT a.ppm\nTAP 233 372\nWAIT 4000\nSHOT b.ppm\n',
 # travel
 'zones': 'SER ZONES\nWAIT 2500\nSHOT a.ppm\n' + NEXT + 'SHOT b.ppm\n' + NEXT + 'SHOT c.ppm\n' + NEXT + 'SHOT d.ppm\n' + NEXT + 'SHOT e.ppm\n' + NEXT + 'SHOT f.ppm\n',
 'games': 'SER GAMES\nWAIT 2500\nSHOT a.ppm\n' + NEXT + 'SHOT b.ppm\n' + NEXT + 'SHOT c.ppm\n',
}
BOTS = ['', 'QUIZRIGHT', 'RUNBOT', '', '', 'FISHBOT', 'PINBOT', 'BMBOT', 'PSBOT', 'RDBOT']
for g in range(10): S['game%d' % g] = game(g, BOTS[g])
S['game2_end'] = 'SER PLAY 2\nWAIT 1800\nTAP 233 333\nWAIT 14000\nSHOT a.ppm\n'
def script(name):
    v = S[name]
    body, opt = (v if isinstance(v, tuple) else (v, {}))
    o = dict(hol=0, time=1796302800, spec=25, lvl=12); o.update(opt)
    return BASE.format(**o) + body
def shoot(args):
    i, name = args
    d = os.path.join(SW, 'shots', name)
    subprocess.run(['rm', '-rf', d]); os.makedirs(os.path.join(d, 'save'))
    pre = 'WAIT 1500\nTAP 100 280\nWAIT 800\nTAP 169 386\nWAIT 1500\nSER NOSAVE\nSER AWAKE\n'
    open(os.path.join(d, 'run.txt'), 'w').write(pre + script(name))
    env = dict(os.environ, POKEMACGOCHI_BUDDY_PORT=str(51000 + i * 3), POKEMACGOCHI_RELAY='0', POKEMACGOCHI_SAVE_DIR=os.path.join(d, 'save'))
    with open(os.path.join(d, 'log.txt'), 'w') as lg:
        subprocess.run(['timeout', '300', os.path.join(C, 'build/host_shot'), os.path.join(C, 'tools/sdcard'), os.path.join(d, 'save'), os.path.join(d, 'run.txt')], cwd=d, env=env, stdout=lg, stderr=subprocess.STDOUT)
    return name
def check(path):
    im = Image.open(path).convert('RGB'); px = im.load(); W, H = im.size
    out = im.copy(); po = out.load(); bad = 0
    for y in range(0, H - 1, 2):
        for x in range(0, W - 1, 2):
            if (x + 1 - 233) ** 2 + (y + 1 - 233) ** 2 > 230 ** 2: continue
            a = px[x, y]
            if px[x + 1, y] != a or px[x, y + 1] != a or px[x + 1, y + 1] != a:
                bad += 1
                for j in range(2):
                    for i2 in range(2): po[x + i2, y + j] = (255, 0, 0)
    return bad, out
if __name__ == '__main__':
    only = sys.argv[1] if len(sys.argv) > 1 else ''
    names = [n for n in S if only in n]
    with cf.ThreadPoolExecutor(12) as ex: list(ex.map(shoot, enumerate(names)))
    os.makedirs(os.path.join(SW, 'marked'), exist_ok=True)
    rep = []
    for n in names:
        d = os.path.join(SW, 'shots', n)
        for f in sorted(x for x in os.listdir(d) if x.endswith('.ppm')):
            bad, out = check(os.path.join(d, f))
            out.save(os.path.join(SW, 'marked', '%s-%s.png' % (n, f[:-4])))
            rep.append((bad, '%s/%s' % (n, f[:-4])))
    rep.sort(reverse=True)
    txt = '\n'.join('%6d  %s' % r for r in rep)
    open(os.path.join(SW, 'report%s.txt' % ('-' + only if only else '')), 'w').write(txt + '\n')
    print(txt)
    print('shots', len(rep), 'clean', sum(1 for r in rep if r[0] == 0))
