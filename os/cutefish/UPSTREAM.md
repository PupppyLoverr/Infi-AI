# Cutefish upstream imports

Each directory here is a `git subtree` import (squashed) of a Cutefish repository
(github.com/cutefishos). The pin is the upstream commit named in the import commit
(`git log --grep="os/cutefish/<dir>: import"`); our changes are ordinary commits on top, kept
small so they can go back upstream. Refresh one with
`git subtree pull --prefix os/cutefish/<dir> https://github.com/cutefishos/<repo> master --squash`.
Licences: the subtree's own `LICENSE` (BSD-3-Clause for the Cutefish apps and libraries; GPL-3.0
for icons; MIT for terminal; the compositor adds APSL-2.0, Chromium and Sommelier texts). See
`docs/LICENCE-AUDIT.md`.

| Directory | Upstream | Pinned commit | Imported | Licence file |
|---|---|---|---|---|
| calculator | https://github.com/cutefishos/calculator | `a9e2b182a56f` | 2026-12-02 (`7dba6fa38`) | LICENSE |
| calendar | https://github.com/cutefishos/calendar | `06ea29d7ba11` | 2026-12-02 (`c98310e6e`) | LICENSE |
| clock | https://github.com/cutefishos/clock | `b7344db54bd3` | 2026-12-02 (`a07cb0817`) | LICENSE |
| compositor | https://github.com/cutefishos/cutefish-compositor | `13e23ea86126` | 2026-12-02 (`5f81f6102`) | LICENSE LICENSE.apsl LICENSE.chromium LICENSE.sommelier |
| computer-use | https://github.com/cutefishos/cutefish-computer-use | `785bf14844d4` | 2026-12-02 (`ab8685d75`) | LICENSE |
| core | https://github.com/cutefishos/cutefish-core | `77e849021064` | 2026-12-02 (`a1083a690`) | LICENSE |
| disk-utility | https://github.com/cutefishos/disk-utility | `8ee56769aaab` | 2026-12-02 (`627d1fb9b`) | LICENSE |
| dm | https://github.com/cutefishos/cutefish-dm | `36abaf4a7e44` | 2026-12-02 (`83e46eeaa`) | LICENSE |
| filemanager | https://github.com/cutefishos/filemanager | `ba47a020a02a` | 2026-12-02 (`840912895`) | LICENSE |
| framework | https://github.com/cutefishos/cutefish-framework | `c738f9b2bc5d` | 2026-12-02 (`5696d09a3`) | LICENSE |
| icons | https://github.com/cutefishos/icons | `79e92537a2c6` | 2026-12-02 (`10518b09c`) | LICENSE |
| installer | https://github.com/cutefishos/cutefish-installer | `0e0d182be4f3` | 2026-12-02 (`40b9518eb`) | LICENSE |
| packaging | https://github.com/cutefishos/packaging | `98b06e6680b5` | 2026-12-02 (`605e21d0a`) | per package (debian/copyright) |
| plymouth-theme | https://github.com/cutefishos/plymouth-theme | `d7f6543ae2bf` | 2026-12-02 (`bd8173e6d`) | per package (debian/copyright) |
| preview | https://github.com/cutefishos/preview | `49734177b4d1` | 2026-12-02 (`58a8444de`) | LICENSE |
| settings | https://github.com/cutefishos/settings | `e0ce505035b0` | 2026-12-02 (`43cd9bd5f`) | LICENSE |
| system-monitor | https://github.com/cutefishos/system-monitor | `c7a537fee1c9` | 2026-12-02 (`65cd520e4`) | LICENSE |
| terminal | https://github.com/cutefishos/terminal | `58a2ab6c6b2a` | 2026-12-02 (`dc5883f8d`) | LICENSE |
| text-editor | https://github.com/cutefishos/text-editor | `82f8b81b1bd2` | 2026-12-02 (`e6d93b8ae`) | LICENSE |
| toolkit | https://github.com/cutefishos/cutefish-toolkit | `8c0cd5434f50` | 2026-12-02 (`a924ea713`) | LICENSE |
| video-player | https://github.com/cutefishos/video-player | `b31015e3083f` | 2026-12-02 (`e12637ef7`) | LICENSE |
| xdg-desktop-portal-cutefish | https://github.com/cutefishos/xdg-desktop-portal-cutefish | `ae7c5f93b1ac` | 2026-12-02 (`b1ad54974`) | LICENSE |

Not imported: `cutefish-webkit` (WPE WebKit, about 500 MB of source, LGPL-2.1/BSD-2-Clause). Its
package comes from Cutefish's APT repository (`download.cutefish.org/debian trixie-nightly`); the
upstream commit to build from, if we ever build it, is pinned in `os/nexiloop/pins/cutefish-webkit`.

The `nexiloop-debian-cutefish` branch carries a newer compositor import (`bebbcf1`); this tree keeps
its own pins (consolidation plan, conflicts table). Resyncing is out of scope for the consolidation.
