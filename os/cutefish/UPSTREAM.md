# Cutefish upstream imports

Snapshots of Cutefish repositories (github.com/cutefishos), copied without
their git metadata. Each is pinned below; `tools/cutefish-sync.sh <repo>`
refreshes one to upstream's newest commit and updates its pin. Our changes are
ordinary commits on top, kept small so they can go back upstream.

| Directory | Upstream | Pinned commit | Commit date | Licence |
|---|---|---|---|---|
| packaging | https://github.com/cutefishos/packaging | d69937893119e4f6fbfb31ab9e38c25ce43cca45 | 2026-11-24T00:19:15+08:00 | per package, see debian/*/debian/copyright |

`packaging/.github` is kept for reference only; GitHub runs workflows from
the repository's root `.github` directory alone.
| calculator | https://github.com/cutefishos/calculator | a9e2b182a56f2eaa7a18460a19f24b46304fa451 | 2026-11-29T22:37:01+08:00 | LICENSE |
| calendar | https://github.com/cutefishos/calendar | 06ea29d7ba11701e0092c9ae272f3b4a3424881f | 2026-11-29T22:37:01+08:00 | LICENSE |
| clock | https://github.com/cutefishos/clock | b7344db54bd386ef144e27862a0cb3e6588559b6 | 2026-11-29T22:37:01+08:00 | LICENSE |
| compositor | https://github.com/cutefishos/cutefish-compositor | bebbcf1fc4fad126b50fac08bfd965fd8fd67a25 | 2026-11-30T01:15:24+08:00 | LICENSE |
| computer-use | https://github.com/cutefishos/cutefish-computer-use | 785bf14844d4e9e7b816f6a8bd29949a0b3b3e7b | 2026-11-14T12:33:22+08:00 | LICENSE |
| core | https://github.com/cutefishos/cutefish-core | b3103fef2d8597c10db2f1cc7bc7b604e3fc9e2c | 2026-11-29T22:37:01+08:00 | LICENSE |
| dm | https://github.com/cutefishos/cutefish-dm | 36abaf4a7e44430b0c3306330d7f80baa55bc052 | 2026-11-29T22:37:01+08:00 | LICENSE |
| framework | https://github.com/cutefishos/cutefish-framework | c738f9b2bc5d6e58b0ff0d79b7269daa32602aeb | 2026-11-29T23:19:02+08:00 | LICENSE |
| installer | https://github.com/cutefishos/cutefish-installer | 509b8ef2ebab336eaa9a2d3422963e503a34a90b | 2026-11-29T22:37:01+08:00 | LICENSE |
| toolkit | https://github.com/cutefishos/cutefish-toolkit | 9cb9896e52a341bf4fc88d34be290fb4eac83e7f | 2026-11-29T22:37:01+08:00 | LICENSE |
| disk-utility | https://github.com/cutefishos/disk-utility | 8ee56769aaabef8173c092f20455f9cda97c1c04 | 2026-11-29T22:37:01+08:00 | LICENSE |
| filemanager | https://github.com/cutefishos/filemanager | 36a6b30be32f70dcd80f187231af46cb29bf3dfc | 2026-11-29T23:19:02+08:00 | LICENSE |
| icons | https://github.com/cutefishos/icons | 79e92537a2c67d7023db9fd9395b36f09de18218 | 2026-11-20T20:59:37+08:00 | LICENSE |
| plymouth-theme | https://github.com/cutefishos/plymouth-theme | d7f6543ae2bf5f7b83678472e053a85ee4063516 | 2026-11-14T21:42:11+08:00 | see sources |
| preview | https://github.com/cutefishos/preview | 49734177b4d1a48f4beec2bfc8093670596224ce | 2026-11-29T22:37:01+08:00 | LICENSE |
| qt-plugins | https://github.com/cutefishos/qt-plugins | 8d79992d37764b6e487b7e7a16c83eab6f4b69ee | 2026-11-01T20:50:43+08:00 | LICENSE |
| settings | https://github.com/cutefishos/settings | e0ce505035b0f88676ea6c92812e417317f80202 | 2026-11-29T23:24:09+08:00 | LICENSE |
| system-monitor | https://github.com/cutefishos/system-monitor | c7a537fee1c9919cbc7e58bddde178e628aad6b2 | 2026-11-29T22:37:01+08:00 | LICENSE |
| terminal | https://github.com/cutefishos/terminal | ce7eeabaf05918e7e25246ce17729858184c913b | 2026-11-29T22:37:01+08:00 | LICENSE |
| text-editor | https://github.com/cutefishos/text-editor | 82f8b81b1bd22fccd59b78ffc0f299b8e5200378 | 2026-11-29T22:37:01+08:00 | LICENSE |
| video-player | https://github.com/cutefishos/video-player | b31015e3083f56a001e932ecda0aa68f51ec0478 | 2026-11-29T22:37:01+08:00 | LICENSE |
| wallpapers | https://github.com/cutefishos/wallpapers | d0e37fb7e9a6498b0d5f31c51a7df3facbae15c9 | 2026-11-13T12:23:20+08:00 | LICENSE |
| xdg-desktop-portal-cutefish | https://github.com/cutefishos/xdg-desktop-portal-cutefish | 19765bcce46880e36a8cfb6b7bdcc6bd09076b59 | 2026-11-04T19:51:11+08:00 | LICENSE |

Not imported: `cutefish-webkit` (WPE WebKit, ~500 MB of source). Its package
is built from upstream at the commit pinned in `os/nexiloop/pins/cutefish-webkit`,
or taken from Cutefish's APT repository until we change it.

Note: directory names above match this branch's `os/cutefish/` layout (22 imported subtrees; `qt-plugins` and `wallpapers` are sourced from Cutefish APT / `os/nexiloop/branding`).
