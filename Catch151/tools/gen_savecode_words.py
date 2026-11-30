#!/usr/bin/env python3
# The save codes' words (tools/savecode_words.txt: one a line, 4 capitals, sorted) into the two places that use them:
# the game's src/savecode_words.h (the code keyboard checks each word as it's typed) and the server's
# relay/src/words.js (it makes the codes and reads them). Run it after changing the list; the tests check both match.
# Changing the list never breaks a code already given: the server stores codes only as hashes of their letters, and
# a code is three words of the list it was made from. But a word taken out can't be typed any more, so only add.
import os, re, sys
here = os.path.dirname(os.path.abspath(__file__))
words = [w.strip() for w in open(os.path.join(here, 'savecode_words.txt')) if w.strip()]
bad = [w for w in words if not re.fullmatch(r'[A-Z]{4}', w)]
if bad or words != sorted(set(words)):
    sys.exit('savecode_words.txt: 4 capitals a line, sorted, no two alike' + (': ' + ' '.join(bad[:5]) if bad else ''))
root = os.path.dirname(here)
rows = [', '.join('"%s"' % w for w in words[i:i + 12]) for i in range(0, len(words), 12)]
with open(os.path.join(root, 'src', 'savecode_words.h'), 'w') as f:
    f.write('// The save codes\' words (made by tools/gen_savecode_words.py from tools/savecode_words.txt: edit those, not\n'
            '// this). A code is three of them (LAKE MOON FISH), typed on the code keyboard (menus_v2.h), which checks each\n'
            '// word as it\'s finished; the server (relay/src/words.js, the same list) makes the codes.\n'
            '#pragma once\n#include <string.h>\n\n'
            '#define SAVE_WORDS_N %d\n' % len(words) +
            'static const char SAVE_WORDS[SAVE_WORDS_N][5] = {\n' + ''.join('  %s,\n' % r for r in rows) + '};\n\n'
            '// is these 4 capitals one of the words? (the list is sorted: halving)\n'
            'static inline bool saveWordKnown(const char *w4) {\n'
            '  int lo = 0, hi = SAVE_WORDS_N - 1;\n'
            '  while (lo <= hi) {\n'
            '    int m = (lo + hi) / 2, c = strncmp(w4, SAVE_WORDS[m], 4);\n'
            '    if (!c) return true;\n'
            '    if (c < 0) hi = m - 1;\n'
            '    else lo = m + 1;\n'
            '  }\n'
            '  return false;\n'
            '}\n')
with open(os.path.join(root, 'relay', 'src', 'words.js'), 'w') as f:
    f.write('// The save codes\' words (made by tools/gen_savecode_words.py from tools/savecode_words.txt: edit those, not\n'
            '// this). A code is three of them; the game\'s src/savecode_words.h has the same list.\n'
            'export const WORDS = [\n' + ''.join('  %s,\n' % r.replace('"', "'") for r in rows) + '];\n')
print('%d words' % len(words))
