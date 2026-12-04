# Cupertino Settings (vendored)

- Upstream: https://github.com/orafaelfragoso/cupertino
- Pinned commit: `aae05f61` (shallow clone, 2026-12-02)
- Licence: GPL-3.0-or-later (see LICENSE)
- What is here: `cupertino-settings` and its 25 in-workspace path dependencies (the closure computed with
  `cargo metadata`), `data/theme`, `data/assets`, `data/icons`, `data/build-commit`, `Cargo.lock` and the
  toolchain pin (1.100.0). Nothing else of Cupertino (server, shell, Files) is vendored.
- Local changes: none to the sources. On nexiloop the app runs as a plain xdg-shell client on
  cutefish-compositor; `nexiloop-settingsd` serves `org.cupertino.Session1` / `org.cupertino.NotificationCenter1`
  and maps the `~/.config/cupertino/*.conf` files onto Cutefish's services (os/nexiloop/settingsd).
- Update: re-clone upstream at the new commit and re-run the copy in ci/vendor-cupertino.sh.

## Local changes

- `cupertino-apps`: the Chromium launcher cache compares each file's size as well as its change time, so a
  rewrite within the file system's time granularity is seen (the test `a_changed_launcher_is_inspected_again`
  failed on such file systems).
