#!/usr/bin/env python3
"""Tests of the workshop tools (tools/) and of the generated files.

  python3 test/test_tools.py
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, 'tools')
sys.path.insert(0, TOOLS)


class TestToolsCompile(unittest.TestCase):
    def test_all_scripts_compile(self):
        scripts = sorted(f for f in os.listdir(TOOLS) if f.endswith('.py'))
        self.assertTrue(scripts, 'no script found in tools/')
        for name in scripts:
            with self.subTest(script=name):
                with open(os.path.join(TOOLS, name), encoding='utf-8') as fh:
                    src = fh.read()
                try:
                    compile(src, name, 'exec')
                except SyntaxError as e:
                    self.fail(f'{name} does not compile: {e}')

    def test_executable_scripts_declare_a_shebang(self):
        for name in sorted(f for f in os.listdir(TOOLS) if f.endswith('.py')):
            path = os.path.join(TOOLS, name)
            if not os.access(path, os.X_OK):
                continue
            with open(path) as fh:
                self.assertTrue(fh.readline().startswith('#!'),
                                f'{name} is executable but has no shebang')


class TestMusic(unittest.TestCase):
    """V2's music (tools/music/songs.py): src/music_data.h is made from the songs as they are now. The compiler checks
    the rest as it goes: every bar adds up, the four voices of a song end together, a song for each of music.h's
    tracks."""

    def test_music_data_is_up_to_date(self):
        r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'music', 'songs.py'), '--check'],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


class TestSoundtrackPage(unittest.TestCase):
    """The soundtrack page (web/music/) lists the game's songs in src/music.h's order, under the names the game gives
    them (src/music_data.h), each zone with its two, and has its player (tools/build_music_page.sh)"""

    def test_the_songs_are_the_games(self):
        with open(os.path.join(ROOT, 'src', 'music_data.h'), encoding='utf-8') as f:
            games = re.findall(r'^  \{ "((?:[^"\\]|\\.)*)", [0-9.]+f,', f.read(), re.M)
        with open(os.path.join(ROOT, 'web', 'music', 'index.html'), encoding='utf-8') as f:
            page = f.read()
        block = re.search(r'const TRACKS = \[(.*?)\n\];', page, re.S).group(1)
        names = [n.replace("\\'", "'") for n in re.findall(r"^  \['((?:[^'\\]|\\.)*)', ", block, re.M)]
        self.assertEqual(len(games), 36)  # (with the holidays' two, and Berry Defend's)
        self.assertEqual(names, games, 'web/music/index.html: TRACKS must follow src/music_data.h')
        zones = re.findall(r"^  \['(\w+)', (\d+), (\d+), ", page, re.M)
        self.assertEqual([z[0] for z in zones], ['Forest', 'Beach', 'Cave', 'Mansion', 'Field'])
        for name, explore, battle in zones:
            self.assertEqual(games[int(explore)], name)
            self.assertEqual(games[int(battle)], name + ' Battle')
        for f in ('music.wasm', 'music-worklet.js', 'brand/catch151-soundtrack.svg'):
            self.assertTrue(os.path.exists(os.path.join(ROOT, 'web', 'music', f)), f)


class TestEffectTables(unittest.TestCase):
    """Every sound effect (audio.h's Sfx) has its row in each table keyed by it: its notes (sfx_notes.h), the web's
    buzz (webgame/shell.html BUZZ) and a Windows controller's rumble (windows/main.cpp kBuzz). A row missing puts the
    rest a step out: Reel Fishing's bite would buzz like its hook."""

    def test_one_row_per_effect(self):
        def read(*p):
            with open(os.path.join(ROOT, *p), encoding='utf-8') as f:
                return f.read()
        enum = read('src', 'audio.h')
        enum = enum[enum.index('enum Sfx'):enum.index('SFX_COUNT')]
        n = len(re.findall(r'^\s*(SFX_[A-Z0-9_]+)', enum, re.M))
        notes = read('src', 'sfx_notes.h')
        notes = notes[notes.index('SFX[SFX_COUNT] = {'):]
        notes = notes[:notes.index('};')]
        self.assertEqual(len(re.findall(r'\{N_[A-Z0-9_]+,', notes)), n, 'sfx_notes.h SFX')
        buzz = read('webgame', 'shell.html')
        buzz = buzz[buzz.index('const BUZZ = [') + len('const BUZZ = ['):]
        depth, items, cur = 0, 0, ''
        for ch in buzz:
            if ch == '[':
                depth += 1
            elif ch == ']':
                if depth == 0:
                    break
                depth -= 1
            if ch == ',' and depth == 0:
                items += 1
                cur = ''
            else:
                cur += ch
        items += 1 if cur.strip() else 0
        self.assertEqual(items, n, 'shell.html BUZZ')
        rumble = read('windows', 'main.cpp')
        rumble = rumble[rumble.index('static const Buzz kBuzz[] = {'):]
        rumble = rumble[:rumble.index('\n};')]
        self.assertEqual(len(re.findall(r'\{\d+, \{[\d, ]*\}, 0x?[0-9A-Fa-f]*\}', rumble)), n, 'windows kBuzz')


class TestTimeZones(unittest.TestCase):
    """The Knomi's time zones (timezones.h): every POSIX rule gives the same UTC offset as the real zone
    (the system's tz database), hour by hour for three years, summer time included."""

    @classmethod
    def setUpClass(cls):
        with open(os.path.join(ROOT, 'src', 'timezones.h'), encoding='utf-8') as fh:
            src = fh.read()
        cls.rows = re.findall(r'\{ "([^"]+)", "([^"]+)", "([^"]+)" \}', src)
        cls.default = int(re.search(r'#define TIME_ZONE_DEFAULT (\d+)', src).group(1))

    def test_the_list(self):
        self.assertGreaterEqual(len(self.rows), 40)
        self.assertEqual(self.rows[self.default][0], 'New York')  # every Knomi before the picker
        cities = [r[0] for r in self.rows]
        self.assertEqual(len(cities), len(set(cities)), 'a city is saved by its name')
        for city, _, posix in self.rows:
            self.assertLess(len(city), 24, city)  # the saved name's buffer
            self.assertNotIn('<', posix, f'{city}: plain abbreviations only')

    def test_rules_match_the_real_zones(self):
        try:
            from zoneinfo import ZoneInfo
            import time
            time.tzset
        except (ImportError, AttributeError):
            self.skipTest('needs zoneinfo and time.tzset')
        from datetime import datetime, timezone
        import time
        start = int(datetime(2027, 1, 1, tzinfo=timezone.utc).timestamp())
        end = int(datetime(2030, 1, 1, tzinfo=timezone.utc).timestamp())
        old = os.environ.get('TZ')
        try:
            for city, iana, posix in self.rows:
                try:
                    zone = ZoneInfo(iana)
                except Exception:
                    self.skipTest(f'no tz database entry for {iana}')
                os.environ['TZ'] = posix
                time.tzset()
                for t in range(start, end, 3600):
                    rule = time.localtime(t).tm_gmtoff
                    real = int(datetime.fromtimestamp(t, zone).utcoffset().total_seconds())
                    if rule != real:
                        self.fail(f'{city}: {posix} gives {rule}s at '
                                  f'{datetime.fromtimestamp(t, timezone.utc)} UTC, {iana} {real}s')
        finally:
            if old is None:
                os.environ.pop('TZ', None)
            else:
                os.environ['TZ'] = old
            time.tzset()


class TestDexData(unittest.TestCase):
    """Invariants of the Pokedex data source."""

    @classmethod
    def setUpClass(cls):
        from dex_data import DEX, TYPE_ACCENTS, CLASSIC, RARE, LEGENDARY, SLUGS
        from dex_stats import BASE_STATS
        from dex_names import LOCAL_NAMES
        cls.DEX, cls.ACCENTS, cls.CLASSIC = DEX, TYPE_ACCENTS, CLASSIC
        cls.RARE, cls.LEGENDARY, cls.SLUGS = RARE, LEGENDARY, SLUGS
        cls.STATS, cls.NAMES = BASE_STATS, LOCAL_NAMES
        cls.byNum = {row[0]: row for row in DEX}

    def test_all_151_species_present_without_gaps_or_duplicates(self):
        nums = [row[0] for row in self.DEX]
        self.assertEqual(len(nums), 151)
        self.assertEqual(sorted(nums), list(range(1, 152)))

    def test_slugs_are_unique_and_lowercase(self):
        slugs = [row[1] for row in self.DEX]
        self.assertEqual(len(set(slugs)), len(slugs), 'duplicate slugs')
        for s in slugs:
            self.assertEqual(s, s.lower(), f'slug with uppercase: {s}')
            self.assertTrue(s.isascii(), f'non-ASCII slug: {s}')

    def test_display_names_are_uppercase_ascii(self):
        # the firmware's GFX font has no accents or lowercase letters
        for num, slug, display, *_ in self.DEX:
            self.assertTrue(display.isascii(), f'{num} {display} is not ASCII')
            self.assertEqual(display, display.upper(), f'{num} {display} has lowercase letters')
            self.assertLessEqual(len(display), 12, f'{num} {display} does not fit on screen')

    def test_evolutions_point_to_real_species(self):
        for num, slug, display, kind, evo, lvl in self.DEX:
            if evo:
                self.assertIn(evo, self.byNum, f'{display} evolves into {evo}, which does not exist')
                self.assertNotEqual(evo, num, f'{display} evolves into itself')
                self.assertGreater(lvl, 0, f'{display} evolves without a level')
            else:
                self.assertEqual(lvl, 0, f'{display} is a final form but has level {lvl}')

    def test_no_evolution_chain_loops(self):
        for num in self.byNum:
            seen, cur = set(), num
            while cur and self.byNum[cur][4]:
                self.assertNotIn(cur, seen, f'evolution loop from {num}')
                seen.add(cur)
                cur = self.byNum[cur][4]
                self.assertLessEqual(len(seen), 5, f'chain too long from {num}')

    def test_all_types_have_a_color(self):
        for num, slug, display, kind, *_ in self.DEX:
            self.assertIn(kind, self.ACCENTS, f'{display}: type "{kind}" has no color')

    def test_colors_are_6_digit_hex(self):
        for kind, col in self.ACCENTS.items():
            self.assertRegex(col, r'^#[0-9a-fA-F]{6}$', f'odd color for {kind}: {col}')

    def test_rarities_point_to_base_forms(self):
        evolved = {row[4] for row in self.DEX if row[4]}
        for num in sorted(self.RARE | self.LEGENDARY):
            self.assertIn(num, self.byNum, f'rarity for a nonexistent species: {num}')
            self.assertNotIn(num, evolved,
                             f'{self.byNum[num][2]} only comes from evolution: rarity is useless for it')
        self.assertFalse(self.RARE & self.LEGENDARY, 'a species cannot be both rare and legendary')

    def test_classic_starters_exist(self):
        evolved = {row[4] for row in self.DEX if row[4]}
        for num in self.CLASSIC:
            self.assertIn(num, self.byNum, f'nonexistent starter: {num}')
            self.assertNotIn(num, evolved, f'{self.byNum[num][2]} cannot be a starter')

    def test_base_stats_exist_for_all_151(self):
        for num in self.byNum:
            self.assertIn(num, self.STATS, f'missing stats for {self.byNum[num][2]}')
            hp, atk, dfn, spe = self.STATS[num]
            for v in (hp, atk, dfn, spe):
                self.assertTrue(0 < v <= 255, f'stat out of range for {self.byNum[num][2]}: {v}')

    def test_translated_names_match_their_source(self):
        # The Latin ones are drawn with the CP437 font (one byte per character, no
        # lowercase in names); Japanese and Korean use a U8g2 font and are in
        # UTF-8, so they are neither ASCII nor have uppercase letters to
        # check.
        LATIN, CJK = ('fr', 'de'), ('ja', 'ko')
        for num, langs in self.NAMES.items():
            self.assertIn(num, self.byNum, f'translated name for a nonexistent species: {num}')
            for lang, name in langs.items():
                self.assertIn(lang, LATIN + CJK, f'unexpected language: {lang}')
                self.assertTrue(name, f'{num} {lang} is empty')
                if lang in LATIN:
                    self.assertTrue(name.isascii(), f'{num} {lang} is not ASCII: {name}')
                    self.assertEqual(name, name.upper(), f'{num} {lang} has lowercase letters: {name}')
                    self.assertLessEqual(len(name), 12, f'{num} {lang} does not fit on screen: {name}')
                else:
                    # the useful limit is CHARACTERS, not bytes: in UTF-8 each kana or hangul syllable takes 3
                    self.assertLessEqual(len(name), 8, f'{num} {lang} does not fit on screen: {name}')


class TestGeneratedFiles(unittest.TestCase):
    """dex.h is generated: if it does not match its generator, someone edited it by hand."""

    def test_gen_dex_reproduces_dex_h(self):
        tmp = tempfile.mkdtemp(prefix='pokeknomigochi-gen-')
        try:
            shutil.copytree(TOOLS, os.path.join(tmp, 'tools'))
            os.makedirs(os.path.join(tmp, 'src'))
            r = subprocess.run([sys.executable, os.path.join(tmp, 'tools', 'gen_dex.py')],
                               capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, f'gen_dex.py failed:\n{r.stderr}')
            generated = os.path.join(tmp, 'src', 'dex.h')
            self.assertTrue(os.path.exists(generated), 'gen_dex.py did not write dex.h')
            with open(generated) as a, open(os.path.join(ROOT, 'src', 'dex.h')) as b:
                self.assertEqual(a.read(), b.read(),
                                 'dex.h does not match what tools/gen_dex.py generates '
                                 '(regenerate it instead of editing it by hand)')
            with open(os.path.join(tmp, 'docs', 'EVOLUTION.md'), encoding='utf-8') as a, \
                    open(os.path.join(ROOT, 'docs', 'EVOLUTION.md'), encoding='utf-8') as b:
                self.assertEqual(a.read(), b.read(),
                                 'docs/EVOLUTION.md does not match what tools/gen_dex.py generates')
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_brand_assets_reproduce_the_games_logo(self):
        """the About page's logo (src/brand_logo.h) and the web page's (webgame/assets/logo.svg) are what
        tools/brand_assets.py draws (no Pillow needed for these two)"""
        import brand_assets
        with open(brand_assets.HEADER) as fh:
            self.assertEqual(fh.read(), brand_assets.header(brand_assets.logo_large()),
                             'src/brand_logo.h does not match tools/brand_assets.py (run it instead of editing it)')
        with open(brand_assets.WEB_LOGO) as fh:
            self.assertEqual(fh.read(), brand_assets.logo().svg(),
                             'webgame/assets/logo.svg does not match tools/brand_assets.py (run it)')
        w, h = brand_assets.logo().norm().size()  # the page shows it at 2x: whole pixels, crisp
        with open(os.path.join(ROOT, 'webgame', 'shell.html'), encoding='utf-8') as fh:
            page = fh.read()
        self.assertIn('<img id="logo" src="logo.svg" width="%d" height="%d"' % (2 * w, 2 * h), page)
        self.assertIn('width: %dpx; height: %dpx; image-rendering: pixelated' % (2 * w, 2 * h), page)

    def test_generated_files_say_they_are_generated(self):
        for name in ('dex.h', 'species.h'):
            with open(os.path.join(ROOT, 'src', name)) as fh:
                head = fh.read(400)
            self.assertIn('GENERATED', head, f'{name} should say it is generated')


class TestDexPage(unittest.TestCase):
    """The Catch 151 Dex page (tools/make_sprite_gallery.py) shows tools/dex.json: the game's own tables and battle
    rules as `make -C host dex` writes them (the host tests check it against the compiled game). Here: it agrees with
    the sources those tables are generated from (dex_data.py, dex_stats.py, dex_moves.py through gen_moves.py,
    dex_facts.py, zones.h), so a change there that wasn't carried to the page shows up without building the host."""

    @classmethod
    def setUpClass(cls):
        with open(os.path.join(TOOLS, 'dex.json'), encoding='utf-8') as f:
            cls.dex = json.load(f)

    def test_each_pokemon(self):
        from dex_data import DEX, TYPE_ACCENTS
        from dex_facts import FACTS
        from dex_stats import BASE_STATS
        self.assertEqual([t.lower() for t in self.dex['types']], list(TYPE_ACCENTS))
        self.assertEqual(sorted(self.dex['mons'], key=int), [str(n) for n in range(1, 152)])
        for num, _, name, typ, evo, lvl in DEX:
            m = self.dex['mons'][str(num)]
            self.assertEqual(self.dex['types'][m['type']].lower(), typ, name)
            self.assertEqual(m['fact'], FACTS[num], f'{name}: its fact (make -C host dex)')
            self.assertEqual(tuple(m['stats']), BASE_STATS[num], name)
            want = [[b, lvl] for b in (134, 135, 136)] if num == 133 else [[evo, lvl]] if evo else []
            self.assertEqual(m['evo'], want, name)
            self.assertIn(m['rarity'], (0, 1, 2, 3), name)

    def test_moves_as_the_game_counts_them(self):
        import gen_moves
        from dex_data import DEX
        from dex_moves import MOVES
        types = [t.lower() for t in self.dex['types']]
        self.assertEqual(self.dex['moves'][0], ['STRUGGLE', 0, 50])
        sets = gen_moves.full_learnsets()
        for num, _, name, *_ in DEX:
            got = [(lvl, self.dex['moves'][mid]) for lvl, mid in self.dex['mons'][str(num)]['learn']]
            want = []
            for lvl, mid in sets[num]:
                mname, mtype, power, acc = MOVES[mid]
                want.append((lvl, [gen_moves.GEN1_NAMES.get(mname, mname.upper()), types.index(mtype),
                                   gen_moves.effective_power(mname, power, acc)]))
            self.assertEqual(got, want, f'{name}: its moves (make -C host dex)')
            battle = self.dex['mons'][str(num)]['battle']
            if num == 132:  # Ditto: its foe's moves
                self.assertEqual(battle, [], name)
                continue
            # the battle buttons: from level 1, each change at a higher level, only moves it has learned by then
            self.assertEqual(battle[0][0], 1, name)
            self.assertEqual([b[0] for b in battle], sorted({b[0] for b in battle}), name)
            for b in battle:
                known = {mid for lvl, mid in self.dex['mons'][str(num)]['learn'] if lvl <= b[0]} | {0}
                self.assertTrue(set(b[1:]) <= known and 1 <= len(b[1:]) <= 2, f'{name}: {b}')

    def test_type_chart(self):
        chart, t = self.dex['chart'], {n.lower(): i for i, n in enumerate(self.dex['types'])}
        self.assertEqual(len(chart), len(t))
        for row in chart:
            self.assertRegex(row, f'^[0124]{{{len(t)}}}$')
        x2 = lambda a, d: int(chart[t[a]][t[d]])  # noqa: E731
        self.assertEqual(x2('water', 'fire'), 4)
        self.assertEqual(x2('electric', 'ground'), 0)
        self.assertEqual(x2('normal', 'ghost'), 0)
        self.assertEqual(x2('ghost', 'psychic'), 0)  # (Red and Blue's)
        self.assertEqual(x2('fire', 'water'), 1)

    def test_training(self):
        # (what each game gives is checked against the pet itself in test/test_pet.cpp)
        t = self.dex['training']
        self.assertEqual(t['max'], 100)
        self.assertEqual(t['levelCap'], 100)
        self.assertEqual(len(t['genes']), 4)
        self.assertEqual(t['genes'], sorted(t['genes']))
        self.assertEqual([g[0] for g in t['games']], ['Berry Drop', 'Rock Hopper', 'PikaSurf', 'Dungeon Crawler'])
        for name, unit, per, gain in t['games']:
            self.assertTrue(unit and per > 0 and gain > 0, name)

    def test_where_they_are_caught(self):
        # a Search finds each in its zone (zones.h's ZONE_OF), each zone's legend apart (ZONE_LEGEND), and
        # the four starters (starter_v2.h) are the game's own
        def src(name):
            with open(os.path.join(ROOT, 'src', name), encoding='utf-8') as f:
                return f.read()
        zones = src('zones.h')
        table = re.search(r'ZONE_OF\[DEX_COUNT\] = \{(.*?)\};', zones, re.S).group(1)
        zone_of = [int(v) for v in re.findall(r'\b(\d+),', re.sub(r'//.*', '', table))]
        self.assertEqual(len(zone_of), 151)
        z = self.dex['zones']
        self.assertEqual([self.dex['mons'][str(n)]['zone'] for n in range(1, 152)], zone_of)
        legends = re.search(r'ZONE_LEGEND\[ZONE_COUNT\] = \{([^}]*)\}', zones).group(1)
        self.assertEqual(z['legends'], [int(v) for v in legends.split(',')])
        self.assertEqual(sorted(z['legends']), sorted(int(n) for n, m in self.dex['mons'].items() if m['rarity'] == 3))
        self.assertEqual(z['legendPermil'], int(re.search(r'#define ZONE_LEGEND_PERMIL (\d+)', zones).group(1)))
        starters = re.search(r'V2_STARTERS\[4\] = \{([^}]*)\}', src('starter_v2.h')).group(1)
        self.assertEqual(z['starters'], [int(v) for v in starters.split(',')])
        names = ', '.join(f'"{n}"' for n in z['names'])  # the game's English for them, in Z_* order
        self.assertIn(names, src('i18n.cpp'))

    def test_page_takes_it(self):
        with open(os.path.join(TOOLS, 'sprite_gallery.html'), encoding='utf-8') as f:
            page = f.read()
        for hole in ('/*DATA*/[]', '/*GAME*/{}'):
            self.assertEqual(page.count(hole), 1, f'sprite_gallery.html: where the data goes, {hole}')
        with open(os.path.join(TOOLS, 'make_sprite_gallery.py'), encoding='utf-8') as f:
            maker = f.read()
        self.assertIn("'dex.json'", maker)
        # its logo and icons: each one the page asks for is one the build copies (read, not imported: it needs
        # Pillow), and is in tools/assets/brand
        import ast
        copied = ast.literal_eval(re.search(r'^BRAND_FILES = (\[.*\])$', maker, re.M).group(1))
        asked = set(re.findall(r'"brand/([^"]+)"', page))
        self.assertEqual(asked, set(copied))
        for name in asked:
            self.assertTrue(os.path.exists(os.path.join(TOOLS, 'assets', 'brand', name)), name)
        # the logo at exactly 2x its pixels (a redraw that changes its size has to change the page too)
        with open(os.path.join(TOOLS, 'assets', 'brand', 'catch151-dex.svg'), encoding='utf-8') as f:
            w, h = map(int, re.search(r'<svg[^>]* width="(\d+)" height="(\d+)"', f.read()).groups())
        shown = re.search(r'<img src="brand/catch151-dex.svg" width="(\d+)" height="(\d+)"', page).groups()
        self.assertEqual(tuple(map(int, shown)), (2 * w, 2 * h), 'sprite_gallery.html: the logo at 2x')


class TestSpritePacks(unittest.TestCase):
    """The sprite packs (tools/sdcard/mons, tools/pack_pmd.py): the counted actions (0-11), then V2's walks in the
    tail ("TPKX", 12-17), then the back views ("TPKY", 18-20: yours in a battle, from behind). Each loader stops at
    an action number it doesn't know, so each section holds only its own: 1.51 reads the counted ones, 2.0.5 the
    tail too (its last action is 17), and a Knomi that goes back to either after a failed update must still load
    every pack. Nearly every Pokemon has its back views (SpriteCollab's sheets have eight directions)."""

    MONS = os.path.join(TOOLS, 'sdcard', 'mons')

    @staticmethod
    def sections(buf):
        import struct
        nacts = buf[4]
        (palcount,) = struct.unpack_from('<H', buf, 5)
        p = 7 + palcount * 2
        out = []
        for magic in (None, b'TPKX', b'TPKY'):
            if magic is not None:
                if buf[p:p + 4] != magic:
                    out.append(None)
                    continue
                nacts = buf[p + 4]
                p += 5
            ids = []
            for _ in range(nacts):
                aid, w, h, nf = buf[p:p + 4]
                ids.append(aid)
                p += 4 + nf * 2 + w * h * nf
            out.append(ids)
        return out, p, len(buf)

    def test_each_section_holds_its_own_actions(self):
        names = sorted(n for n in os.listdir(self.MONS) if re.fullmatch(r'ps?\d{3}\.bin', n))  # (not thumbs.bin)
        self.assertEqual(len(names), 302)
        backs = 0
        for n in names:
            with open(os.path.join(self.MONS, n), 'rb') as fh:
                buf = fh.read()
            with self.subTest(pack=n):
                self.assertEqual(buf[:4], b'TPK2')
                (counted, tail, back), end, size = self.sections(buf)
                self.assertEqual(end, size, 'something after the back views')
                self.assertTrue(counted and all(a <= 11 for a in counted), counted)
                self.assertTrue(tail and all(12 <= a <= 17 for a in tail), tail)  # 2.0.5 stops at 18 and up
                if back is not None:
                    self.assertTrue(all(18 <= a <= 20 for a in back), back)
                    backs += len(back) == 3
        self.assertGreaterEqual(backs, 280, f'only {backs} packs have all three back views')


class TestSignedUpdates(unittest.TestCase):
    """The boards' Wi-Fi update channels (src/ota.h, "Signed updates"): each update.json signed by the key the boards
    carry (src/update_key.h), and naming the firmware and sprites that are beside it. A board takes nothing from one that
    isn't, so a release published without it would never install"""

    SPKI_HEAD = bytes.fromhex('3059301306072a8648ce3d020106082a8648ce3d030107034200')

    def public_key_der(self):
        with open(os.path.join(ROOT, 'src', 'update_key.h')) as fh:
            line = next(l for l in fh if 'UPDATE_PUBLIC_KEY[' in l)
        point = bytes(int(h, 16) for h in re.findall(r'0x([0-9a-f]{2})', line))
        self.assertEqual(len(point), 65)
        self.assertEqual(point[0], 4)
        return self.SPKI_HEAD + point

    def test_the_boards_key_header_is_the_p256_one(self):
        with open(os.path.join(ROOT, 'src', 'ota.h')) as fh:
            src = fh.read()
        head = re.search(r'OTA_SPKI_HEAD\[26\] = \{([^}]*)\}', src).group(1)
        self.assertEqual(bytes(int(h, 16) for h in re.findall(r'0x([0-9a-f]{2})', head)), self.SPKI_HEAD)

    def check_channel(self, folder):
        if not shutil.which('openssl'):
            self.skipTest('no openssl')
        path = os.path.join(ROOT, 'web', 'knomi', folder, 'update.json')
        with open(path, 'rb') as fh:
            body = fh.read()
        meta = json.loads(body)
        for kind in ('firmware', 'sprites'):
            with open(os.path.join(os.path.dirname(path), 'firmware', kind + '.bin'), 'rb') as fh:
                data = fh.read()
            self.assertEqual(meta[kind + '_size'], len(data), f'{folder or "knomi"}: {kind}.bin is not the one named')
            self.assertEqual(meta[kind + '_sha256'], hashlib.sha256(data).hexdigest(), f'{folder or "knomi"}: {kind}.bin')
        with open(path + '.sig') as fh:
            sig = bytes.fromhex(fh.read().strip())
        with tempfile.TemporaryDirectory() as d:
            key, sigf, bodyf = (os.path.join(d, n) for n in ('pub.der', 'sig', 'body'))
            for p, data in ((key, self.public_key_der()), (sigf, sig), (bodyf, body)):
                with open(p, 'wb') as fh:  # (closed, so all of it is there for openssl)
                    fh.write(data)
            pem = os.path.join(d, 'pub.pem')
            subprocess.run(['openssl', 'ec', '-pubin', '-inform', 'DER', '-in', key, '-out', pem], check=True,
                           capture_output=True)
            r = subprocess.run(['openssl', 'dgst', '-sha256', '-verify', pem, '-signature', sigf, bodyf],
                               capture_output=True)
            self.assertEqual(r.returncode, 0, f'{folder or "knomi"}: update.json.sig does not check out')

    def test_the_knomis_channel_is_signed(self):
        self.check_channel('')

    def test_the_xls_channel_is_signed(self):
        with open(os.path.join(ROOT, 'web', 'knomi', 'xl', 'update.json')) as fh:
            meta = json.load(fh)
        self.assertEqual(meta.get('board'), 'xl')
        self.check_channel('xl')


class TestSketchSanity(unittest.TestCase):
    """Cheap checks on the .ino that do not need compiling it."""

    @classmethod
    def setUpClass(cls):
        with open(os.path.join(ROOT, 'Catch151.ino')) as fh:
            cls.ino = fh.read()

    def test_sketch_has_no_non_ascii_characters_in_screen_literals(self):
        # comments may contain whatever they like; literals may not:
        # the GFX font is ASCII and an accent comes out as garbage
        for lineno, line in enumerate(self.ino.splitlines(), 1):
            code = line.split('//')[0]
            for chunk in code.split('"')[1::2]:
                self.assertTrue(chunk.isascii(),
                                f'Catch151.ino:{lineno}: non-ASCII literal: {chunk!r}')

    def test_braces_are_balanced(self):
        self.assertEqual(self.ino.count('{'), self.ino.count('}'),
                         'unbalanced braces in Catch151.ino')



class TestHowToPlayCards(unittest.TestCase):
    """Each game's how-to-play card fits: wrapped as drawWrapped() does it in the sketch (at the
    spaces, a number kept with the next word, lines up to CARD_TEXT_W wide), no language needs more
    than eight lines in the panel between the game's name and the Ready, GO! button, and the button's words fit it. The classic font is 12 px a
    character at size 2; the CJK one (unifont, at 1x there) 8 px for ASCII and 16 for the rest."""

    IDS = ('S_HOW_BERRY', 'S_HOW_BERRY_KEYS', 'S_HOW_WHO', 'S_HOW_RUN', 'S_HOW_DN', 'S_HOW_DN_KEYS',
           'S_HOW_SURF', 'S_HOW_SURF_KEYS', 'S_HOW_VB', 'S_HOW_VB_KEYS', 'S_HOW_SD', 'S_HOW_DUEL', 'S_HOW_DUEL_KEYS',
           'S_HOW_FISH', 'S_HOW_FISH_KEYS', 'S_HOW_MATCH', 'S_HOW_MATCH_KEYS', 'S_HOW_SNAP', 'S_HOW_SNAP_KEYS',
           'S_HOW_RUSH', 'S_HOW_RUSH_KEYS')
    MAX_LINES = 8  # the panel's 176 px at CARD_LINE_H

    @classmethod
    def setUpClass(cls):
        import test_i18n_formats as fmt

        def read(name):
            with open(os.path.join(ROOT, name if name.endswith('.ino') else os.path.join('src', name)), encoding='utf-8') as fh:
                return fh.read()

        cls.LANGS = fmt.LANGS
        body = re.search(r'enum\s+StrId[^{]*\{(.*?)\}', read('i18n.h'), re.S).group(1)
        ids = re.findall(r'\b(S_[A-Z0-9_]+)\b', body)
        rows = fmt.extract_table(read('i18n.cpp'), 'STRINGS', len(cls.LANGS))
        cls.LIT = {sid: [row[k] for row in rows] for k, sid in enumerate(ids)}
        ino = read('Catch151.ino')
        cls.MAX_W = int(re.search(r'#define\s+CARD_TEXT_W\s+(\d+)', read('menus_v2.h')).group(1))
        cls.BTN_W = int(re.search(r'#define\s+CARD_BTN_W\s+(\d+)', ino).group(1))

    @staticmethod
    def chars(literal):
        """The characters of a C literal: an octal escape is one CP437 character."""
        body, out, i = literal[1:-1], [], 0
        while i < len(body):
            if body[i] == '\\':
                m = re.match(r'[0-7]{1,3}', body[i + 1:])
                out.append('?' if m else body[i + 1])
                i += 1 + (len(m.group(0)) if m else 1)
            else:
                out.append(body[i])
                i += 1
        return ''.join(out)

    def width(self, text, cjk):
        if not cjk:
            return 12 * len(text)
        return sum(8 if ord(c) < 0x80 else 16 for c in text)

    def lines(self, text, cjk):
        words = text.split()
        glued = []  # a number keeps to the word after it
        while words:
            w = words.pop(0)
            if w.isdigit() and words:
                w += ' ' + words.pop(0)
            glued.append(w)
        n, line = 0, ''
        for w in glued:
            test = (line + ' ' + w) if line else w
            if line and self.width(test, cjk) > self.MAX_W:
                n, line = n + 1, w
            else:
                line = test
        return n + (1 if line else 0)

    def test_the_yards_board_fits(self):
        """The yard's green board (renderYard()): the line without a name always fits under the rim, and with a short
        name (MEW) the named one does too, in every language."""
        ino = open(os.path.join(ROOT, 'Catch151.ino'), encoding='utf-8').read()
        top = int(re.search(r'#define\s+YARD_BOARD_TEXT_MAX\s+(\d+)', ino).group(1))
        for li, lang in enumerate(self.LANGS):
            cjk = lang in ('JA', 'KO')
            plain = self.chars(self.LIT['S_YARD_ENERGIZED'][li])
            named = self.chars(self.LIT['S_YARD_ENERGIZED_FMT'][li]).replace('%s', 'MEW')
            self.assertLessEqual(self.width(plain, cjk), top, f'{lang}: {plain}')
            self.assertLessEqual(self.width(named, cjk), top, f'{lang}: {named}')

    def test_the_button_words_fit(self):
        for li, lang in enumerate(self.LANGS):
            text = self.chars(self.LIT['S_READY_GO'][li])
            cjk = lang in ('JA', 'KO')
            w = self.width(text, cjk) * 2 if cjk else len(text) * 18  # CJK at 2x, the classic font at size 3
            self.assertLessEqual(w, self.BTN_W - 16, f'{lang}: {text}')

    def test_every_card_fits(self):
        for sid in self.IDS:
            self.assertIn(sid, self.LIT)
            for li, lang in enumerate(self.LANGS):
                text = self.chars(self.LIT[sid][li])
                n = self.lines(text, lang in ('JA', 'KO'))
                self.assertLessEqual(n, self.MAX_LINES, f'{sid} {lang}: {n} lines: {text}')

    def test_every_medal_card_fits(self):
        # a medal's card: how to earn it in up to six lines of 336 px under its name and status
        import test_i18n_formats as fmt
        with open(os.path.join(ROOT, 'src', 'i18n.cpp'), encoding='utf-8') as fh:
            rows = fmt.extract_table(fh.read(), 'MED_HOW', len(self.LANGS))
        saved = self.MAX_W
        try:
            self.MAX_W = 336
            self.assertEqual(len(rows), len(self.LANGS))
            for li, row in enumerate(rows):  # a row per language, a medal per column
                lang = self.LANGS[li]
                self.assertEqual(len(row), 28)  # (with Knomi Tower's badge, the high score's cartridge, Evo Line)
                for m, lit in enumerate(row):
                    text = self.chars(lit)
                    n = self.lines(text, lang in ('JA', 'KO'))
                    self.assertLessEqual(n, 6, f'medal {m} {lang}: {n} lines: {text}')
        finally:
            self.MAX_W = saved

    def test_no_card_names_a_device(self):
        # the Knomi's cards and the computers' differ in the controls they list, never by naming one
        for sid in self.IDS:
            for li, lang in enumerate(self.LANGS):
                for word in ('knomi', 'mac', 'windows', 'web'):
                    self.assertNotRegex(self.LIT[sid][li].lower(), r'\b' + word + r'\b', f'{sid} {lang}')


class TestTextBuffers(unittest.TestCase):
    """Every snprintf(buf, sizeof(buf), T(S_x), ...) fits in its buffer in ALL languages.

    The buffers were sized when every string was one byte per character. In
    UTF-8 a kana or a hangul syllable takes 3, and snprintf truncates
    silently: sometimes digits are lost ("きろく 2" instead of "きろく 219")
    and sometimes it cuts in the middle of a character, which the font can no
    longer draw. Neither the compiler nor the screen warns about it, so it is
    checked here with the worst case of each argument according to its type:

      %u / %d  -> 5 digits (all arguments are 16 bits or less)
      %lu      -> 10 digits
      %s       -> whatever ARGS_S declares; an undeclared %s makes the
                  test fail, so that whoever adds one thinks about how much it can take
    """

    ARGS_S = {  # what can arrive for each %s, in order
        'S_NAME_FMT': ('star', 'name_or_nick'),
        'S_RELEASE_FMT': ('name',),
        'S_INFO_FMT': ('berry',),
        'S_FAREWELL_BTN': ('name_or_nick',),
        'S_RUNAWAY_BTN': ('name_or_nick',),
        'S_BTL_WILD': ('name',),
        'S_BTL_LOST': ('name',),
        'S_BTL_LEARNED': ('name',),
        'S_ITS_FMT': ('name',),
        'S_CAUGHT_FMT': ('name',),
        'S_FLED_FMT': ('name',),
        'S_FOE_RAN_FMT': ('name',),  # a wild battle nobody can win: the wild one's name as it runs off
        'S_YARD_ENERGIZED_FMT': ('name_or_nick',),  # the yard's board: yours, recharging there
        'S_VISIT_BYE_FMT': ('name',),
        'S_BUDDY_HERE_FMT': ('name_or_nick',),
        'S_BUDDY_LEFT_FMT': ('name_or_nick',),
        'S_TRADE_GOT_FMT': ('name',),
        'S_UPD_TO_FMT': ('version',),
        'S_BUDDY_INV_PLAY_FMT': ('name_or_nick',),
        'S_SD_THEY_GOT_FMT': ('name_or_nick',),
        'S_SD_LOSE_FMT': ('name_or_nick',),
        'S_GOT_AWAY_FMT': ('name',),
        'S_BROKE_FREE_FMT': ('name',),  # V2: out of a Poke Ball, more to throw
        'S_VB_THEY_SCORE_FMT': ('name_or_nick',),
        'S_SHINY_WILD_FMT': ('name',),
        'S_VISIT_CANDY_FMT': ('name',),
        'S_DUEL_WAIT_FMT': ('name_or_nick',),
        'S_DUEL_CRASHED_FMT': ('name_or_nick',),
        'S_RD_PAST_FMT': ('name',),  # Berry Defend: RATTATA GOT PAST!
    }
    DIGITS = {'u': 5, 'd': 5, 'lu': 10}
    SPEC = re.compile(r'%0?\d*(lu|u|d|s)')

    @classmethod
    def setUpClass(cls):
        import test_i18n_formats as fmt
        from dex_data import DEX
        from dex_names import LOCAL_NAMES

        def read(name):
            with open(os.path.join(ROOT, name if name.endswith('.ino') else os.path.join('src', name)), encoding='utf-8') as fh:
                return fh.read()

        cls.LANGS = fmt.LANGS
        body = re.search(r'enum\s+StrId[^{]*\{(.*?)\}', read('i18n.h'), re.S).group(1)
        ids = re.findall(r'\b(S_[A-Z0-9_]+)\b', body)
        rows = fmt.extract_table(read('i18n.cpp'), 'STRINGS', len(cls.LANGS))
        cls.LIT = {sid: [row[k] for row in rows] for k, sid in enumerate(ids)}
        cls.ino = read('Catch151.ino').splitlines()
        cls.NICK = int(re.search(r'char\s+nick\[(\d+)\]', read('pet.h')).group(1)) - 1
        base = max(len(row[2].encode()) for row in DEX)
        cls.NAME = {}
        for lang in cls.LANGS:
            own = [n[lang.lower()] for n in LOCAL_NAMES.values() if lang.lower() in n]
            cls.NAME[lang] = max([base] + [len(n.encode('utf-8')) for n in own])

    @staticmethod
    def bytes_literal(literal):
        """Bytes a C literal takes in memory, written as in the source."""
        body = literal[1:-1].encode('utf-8')
        n = i = 0
        while i < len(body):
            if body[i] == 0x5C:  # backslash: \ooo octal, or \n \" \\ ...
                j = i + 1
                while j < len(body) and j < i + 4 and 0x30 <= body[j] <= 0x37:
                    j += 1
                i = j if j > i + 1 else i + 2
            else:
                i += 1
            n += 1
        return n

    def worst_case(self, sid, li):
        lang, lit = self.LANGS[li], self.LIT[sid][li]
        total = self.bytes_literal(lit) + 1  # + terminator
        pending = list(self.ARGS_S.get(sid, ()))
        for m in self.SPEC.finditer(lit):
            total -= len(m.group(0))
            if m.group(1) != 's':
                total += self.DIGITS[m.group(1)]
                continue
            self.assertTrue(pending, f'{sid}: has an undeclared %s in ARGS_S')
            arg = pending.pop(0)
            if arg == 'star':
                total += 1
            elif arg == 'name':
                total += self.NAME[lang]
            elif arg == 'name_or_nick':
                total += max(self.NAME[lang], self.NICK)
            elif arg == 'version':
                total += 15  # otaNewVersion(): newVer[16]
            elif arg == 'berry':
                total += max(self.bytes_literal(self.LIT[b][li]) for b in
                             ('S_BERRY_UNK', 'S_BERRY_RED', 'S_BERRY_BLUE', 'S_BERRY_GREEN'))
        return total

    def test_every_formatted_text_fits_in_its_buffer_in_all_languages(self):
        call = re.compile(r'snprintf\((\w+),\s*sizeof\(\1\),\s*T\((S_[A-Z0-9_]+)\)')
        checked = 0
        for n, line in enumerate(self.ino, 1):
            m = call.search(line.split('//')[0])
            if not m:
                continue
            var, sid = m.groups()
            size = next((int(d.group(1)) for k in range(n - 2, -1, -1)
                         for d in [re.search(r'\bchar\s+' + var + r'\s*\[(\d+)\]', self.ino[k])]
                         if d), None)
            self.assertIsNotNone(size, f'Catch151.ino:{n}: cannot find the declaration of {var}')
            checked += 1
            for li, lang in enumerate(self.LANGS):
                with self.subTest(line=n, id=sid, language=lang):
                    worst = self.worst_case(sid, li)
                    self.assertLessEqual(
                        worst, size,
                        f'Catch151.ino:{n}: {var}[{size}] with {sid} in {lang} needs {worst} bytes')
        self.assertGreater(checked, 10, 'the snprintf pattern no longer finds the calls')

if __name__ == '__main__':
    unittest.main(verbosity=2)
