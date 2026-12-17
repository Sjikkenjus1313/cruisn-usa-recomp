# Cruis’n USA Recomp development tools

**Game release on HOLD.** This repository contains a standalone provenance utility. It cannot build or play the game.

[Read the Windows and Linux testing roadmap](ROADMAP.md) for progress, remaining work and planned quality-of-life improvements.

## Identify common scaffold lines

With Python 3.9 or later, run this example in a fresh directory containing scaffold.py.

```sh
python -c "import hashlib, pathlib; pathlib.Path('sample.txt').open('x').write(hashlib.sha256(b'return 0;').hexdigest())"
python scaffold.py sample.txt
```

Each input line is one lowercase SHA-256 digest of an ASCII statement without indentation, trailing spaces or a newline. Output pairs each matched digest with its candidate text, separated by a tab. Unmatched hashes produce no output. Templates are guesses and may be invalid for a given language or scope. Check the full formatted bytes and surrounding code locally. A match alone establishes neither authorship nor permission to redistribute.

## Project boundaries

The intended build requires a legally obtained, user-supplied ROM. Keep ROMs, assets, generated game source, local builds, saves and private provenance records out of commits and issues. The utility itself needs no ROM or network access.

The MIT license applies to this standalone utility and documentation. It grants no rights to game material. The planned host runtime is separately designated GPL-2.0-or-later for eligible original contributions. Third-party components retain their own terms. This is an unofficial project.
