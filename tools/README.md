# tools

`update_stats.py` is the single source of truth for the line counts and
source sizes quoted in `README.md` and on the journey page (`docs/index.html`).
It reads the real files, regenerates the station table, the page stats and
the comparison chart, and fails with a diff hint when anything has drifted.

```sh
python3 tools/update_stats.py          # rewrite README + docs numbers
python3 tools/update_stats.py --check  # fail if they are stale (used in CI)
```

Compiled sizes (binaries, Java class files) are recorded in the script
because they depend on a toolchain build; update them there after
rebuilding a station.
