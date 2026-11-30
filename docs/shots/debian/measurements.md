## nexiloopOS Debian 13 + Cutefish — Step 0 / CI Measurements

| Profile | Compositor+Stack Idle PSS | 10-App Session PSS | SquashFS / Root | Boot Wait | OpenCode |
|---|---|---|---|---|---|
| `llvmpipe` | 459 MB (budget ≤ 200 MB: **OVER (+259 MB)**) | 1286 MB (budget ≤ 1024 MB: **OVER (+262 MB)**) | 1372 MB squashfs / 24 MB root | 7.1 s | `1.19.6` |
| `virgl` | *(no probe lines captured)* | — | — | — | — |
