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

`embed_logic.py` keeps the browser 2048 rules in a single source file,
`web/core.js`. It copies that file verbatim between markers in
`web/index.html` and `docs/index.html` (both pages stay self-contained
single HTML files); `--check` fails in CI if either page drifts. Run the
logic tests with `node --test tests/js/*.test.js`.

`make_og.py` rebuilds `docs/shots/og.png` (1200x630, the social-card
image referenced by `og:image`) from `docs/shots/web.png`.
