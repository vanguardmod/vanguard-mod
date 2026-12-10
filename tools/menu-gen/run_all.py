#!/usr/bin/env python3
"""Run every menu generator of the redesigned in-game menus.

    python3 tools/menu-gen/run_all.py           write the .menu files into etmain/ui
    python3 tools/menu-gen/run_all.py --check   generate into a temp folder and
                                                compare with etmain/ui (exit 1 on drift)

Why --check: the generated pages are committed (the game reads etmain/ui),
and a hand edit of a generated page would be lost at the next run. CI or a
reviewer runs --check to see that generator and pages agree. See README.md.
"""
import filecmp
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
UI = os.path.normpath(os.path.join(HERE, '..', '..', 'etmain', 'ui'))
# order matters only for gen_dialogs (it edits quit.menu after writing it)
GENERATORS = ['gen_vote.py', 'gen_info.py', 'gen_changelog.py', 'gen_dialogs.py', 'gen_optroot.py', 'gen_options.py']


def run(out):
    env = dict(os.environ, VG_MENUGEN_OUT=out)
    for g in GENERATORS:
        r = subprocess.run([sys.executable, os.path.join(HERE, g)], cwd=HERE, env=env, capture_output=True, text=True)
        if r.returncode:
            sys.stderr.write('%s failed:\n%s' % (g, r.stderr))
            sys.exit(2)


def main():
    if '--check' not in sys.argv[1:]:
        run(UI)
        print('menu-gen: pages written to %s' % UI)
        return
    with tempfile.TemporaryDirectory() as tmp:
        run(tmp)
        bad = []
        names = sorted(os.listdir(tmp))
        for n in names:
            ref = os.path.join(UI, n)
            if not os.path.exists(ref) or not filecmp.cmp(os.path.join(tmp, n), ref, shallow=False):
                bad.append(n)
        for n in bad:
            print('FAIL: etmain/ui/%s differs from its generator (run tools/menu-gen/run_all.py and commit, '
                  'or move the hand edit into the generator)' % n)
        if bad:
            sys.exit(1)
        print('ok: %d generated pages match etmain/ui' % len(names))


if __name__ == '__main__':
    main()
