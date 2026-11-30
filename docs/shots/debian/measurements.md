## nexiloopOS Debian 13 + Cutefish — Step 0 / CI Measurements

| Profile | Compositor+Stack Idle PSS | 10-App Session PSS | SquashFS / Root | Boot Wait | OpenCode |
|---|---|---|---|---|---|
| `llvmpipe` | 480 MB (budget ≤ 200 MB: **OVER (+280 MB)**) | 531 MB (budget ≤ 1024 MB: **PASS**) | 1375 MB squashfs / 78 MB root | 90 s | `1.19.6` |
| `virgl` | *(no probe lines captured)* | — | — | — | — |
