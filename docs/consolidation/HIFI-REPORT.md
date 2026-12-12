# Hi-Fi browser: verification report

Plan: `docs/HIFI-AND-NOTCH-PLAN.md`. Source: `os/nexiloop/hifi`. Package script: `ci/pack-hifi.sh`.

## Follow-up: shared toolkit software rendering

On the same five local pages in the unaccelerated 1920×1080 KVM guest,
total process-tree PSS changed from 789.5 to 755.7 MB all awake, and
396.2 to 358.7 MB with four asleep (benchmark units). Hi-Fi's own process
fell from about 140 to 52 MB in the latter case. The remaining web and network
processes keep this above 100 MB. Do not compare these numbers directly to
the T4 run below. Running Spotlight's `--ask QUESTION -- URL` invocation
with a local URL as both arguments took five tabs to six and showed one
prompt in the Agent panel; no model was configured in that guest.
The networked guest also loaded example.org and rendered www.debian.org
over HTTPS. This supersedes the offline-only limitation of the original runs.

## Earlier runs

Everything below was measured in the 1920x1080 KVM test VM (Debian 13, Cutefish compositor,
software rendering, no GPU), with Hi-Fi built in the warm `nl-builder-webkit:trixie` image.

## Result against the two budgets

| Budget | Measured | Result |
|---|---:|---|
| Hi-Fi's own package under 50 MB | 1,028 KB installed, 384 KB packed (zstd) | Met |
| Under 100 MB RAM with 5 tabs | 377 MB with four tabs asleep; 776 MB with all five live | **Not met** |

The shared engine, `cutefish-webkit` 2.54.2 (about 127 MB installed), is a system library and is
not part of Hi-Fi's package.

## Memory (PSS, all Hi-Fi processes summed)

| State | PSS |
|---|---:|
| One blank tab | about 304 MB |
| Five tabs, all live | 776 MB |
| Five tabs, four asleep | 377 MB |
| The same after waking one sleeping tab (another goes to sleep) | 373 MB |

Where it goes, from `hifi-browser stats` in the same VM: the `hifi` UI process about 145 MB,
each live web process about 155 to 185 MB, each network process about 27 to 30 MB. A Space
with separate logins has a web and network process of its own.

Tab sleeping works and roughly halves the five-tab figure, but one live WebKit page plus the
UI process is already about 300 MB here. The 100 MB target is not reachable with this engine
in this environment. The VM renders in software (llvmpipe), which inflates both the UI and web
processes; a GPU machine has not been measured, so no lower figure is claimed.

## Tests

- `ctest` in `os/nexiloop/hifi`: 4 of 4 suites pass; `hifi_core_test` 86 checks pass.
- `os/nexiloop` Rust workspace: 36 pass. `cupertino-defaults`: 135 pass. `cupertino-settings` checks clean.
- The compositor builds with the Hi-Fi notch widget. Its unit tests were not rerun in this build directory.

## Checked live in the VM

| Behaviour | Result |
|---|---|
| Sidebar: Spaces, tabs, sleeping tabs marked `zz`, footer with tab count and memory | Works |
| Session restore after restart | Works |
| Background tabs sleep; clicking a sleeping tab wakes it | Works |
| `hifi-browser new/open/snapshot/click/type/tabs/log/undo/stats/watch/pending/approve/deny` | Works |
| Agent Space does not take focus or change the user's Space | Works |
| Agents are refused the user's Space | Works |
| Separate logins: the agent Space gets a different cookie from Personal | Works |
| Payment and delete clicks stop for approval, with the target marked on the page | Works |
| Approve and Deny from the Hi-Fi panel and from the notch widget | Works |
| A non-web address (`file:///etc/passwd`) stops for approval; Deny refuses it | Works |
| Panel agent task ("buy the glass kettle") runs steps, stops at Pay now, finishes after Approve | Works (with a scripted stand-in for the `llm` command) |
| Activity log; Undo restores typed text and goes back after a navigation | Works |
| A click that did not move the page is not offered Undo | Works |
| Settings: theme, accent, density persist to `~/.config/nexiloop/hifi.conf` and apply at once | Works |
| Notch: Hi-Fi widget with tabs, asleep count, memory, Spaces, approval card; "Approve?" in the idle notch | Works |

## Not checked live

- Import from Firefox and Chromium (covered by unit tests only; neither browser is in the VM).
- The panel agent with a real model; the VM has no model or harness installed.
- Real websites; the VM has no outside network, pages were served locally.
- Icons-only tab layout, grain, the AI off switch, pinned tabs, creating a user Space by hand.
- Memory on a machine with a GPU.

## Known limits

- Chrome extensions are not supported (WebKit cannot run them).
- Undo covers typed text and navigation. What a site did on its side after a click cannot be taken back.

## Zephium-look redesign and memory pass

Hi-Fi keeps its native chrome and takes Zephium's layout: frame-coloured sidebar with the window
controls, a Browse | Agent switch, the address field, the Space selector and tab rows; the page is
a rounded card; the new tab page is drawn natively. No Zephium code or assets were copied.

Measured in the Debian 13 VM (software rendering, no GPU), five local test pages, PSS:

| State | Before | Now |
|---|---:|---:|
| One blank tab | 304 MB | 129–133 MB (a blank tab starts no web process; WebKit starts with the first page) |
| One page | not measured | 405 MB |
| Five pages, all awake | 776 MB | 1,075 MB (700 MB with Memory Saver on) |
| Five pages, four asleep | 377 MB | 436 MB (607 MB with Memory Saver on) |

The "before" five-page figures were taken with an earlier build and are not reproduced by this one;
the under-100 MB five-tab target is **not met**. Per process: each page's web process is about
155–177 MB, Hi-Fi itself about 170 MB once a page is shown, the network process about 30 MB.

Memory Saver (`memory_saver` in hifi.conf, Settings > Memory, off by default) puts the tabs of one
store in a single web process. It saves about 375 MB with five tabs awake, but a sleeping tab then
gives little back, so with tab sleeping on it is the worse choice.

Package: 1,056 KB installed, 396 KB packed. Unit tests: 4/4. Screenshots: r10-page, r11-asleep,
r12-newtab, r13-agent. Not checked live: dark theme and compact sidebar after the redesign, the
Memory Saver toggle from the Settings panel (measured through the config path), real websites.

### With a GPU

Same build, same five local pages, same VM image, with the guest's OpenGL passed through (virgl) to
an NVIDIA T4 on the host instead of the software renderer. PSS:

| State | Software rendering | GPU |
|---|---:|---:|
| One blank tab | 129–133 MB | 91 MB |
| One page | 405 MB | 289 MB |
| Five pages, all awake | 1,075 MB | 688 MB |
| Five pages, four asleep | 436 MB | 300 MB |

With four tabs asleep: Hi-Fi about 107 MB, the one live page's web process about 159 MB, the network
process about 32 MB. The under-100 MB five-tab target is not met on a GPU either. This is a VM with
a passed-through GL stack, not a bare-metal desktop; pages are still handed to Hi-Fi as shared-memory
frames.

### Where the memory goes (GPU VM, 5 pages, four asleep: 292 MB)

Measured from `/proc/<pid>/smaps` per mapping. The five test pages are about 1 KB of HTML each, so
these figures are the engine's floor, not the cost of page content.

| Process | PSS | Made of |
|---|---:|---|
| Web process (the one awake page) | 155 MB | 57–70 MB engine code read from `libcutefish-webkit.so` (a 129 MB file; clean, file-backed, shared between page processes); 55 MB anonymous + 12 MB heap working memory, about 26 MB of it the JavaScript JIT; 13 MB graphics driver (Mesa + LLVM); 3 MB shared frame |
| Hi-Fi itself | 95 MB | about 38 MB graphics driver: Mesa + LLVM libraries and an 18 MB heap of driver allocations (62,000 small ones from `libgallium`); 12–15 MB from having the engine library loaded; 17–25 MB other anonymous memory; 3 MB shared frame |
| Network process | 32 MB | 10 MB engine code, 12 MB anonymous |

Reference points on the same VM: the Cutefish terminal, a plain window on the same toolkit, is
72 MB with a 22 MB heap; the file manager without a window is 30 MB. So about 70 MB of Hi-Fi's own
process is what any Cutefish window costs.

What was tried:

| Change | Effect | Status |
|---|---|---|
| Page pictures kept out of the heap (`M_MMAP_THRESHOLD`) and `malloc_trim` every 30 s | Hi-Fi 107 → 87–95 MB with four asleep; total 300 → 292 MB | In the build |
| `JSC_useJIT=0` (JavaScript interpreter only) | Web process 155 → 129 MB; four asleep 292 → 266 MB; five awake 679 → 597 MB | Measured, not applied: slows script-heavy sites |
| `WEBKIT_DISABLE_COMPOSITING_MODE`, Skia CPU rendering / thread counts, glibc malloc tuning, fewer GC threads | Within noise (±4 MB) | Dropped |
| `glReleaseShaderCompiler` after the first frame | No change | Dropped |
| One shared web process (Memory Saver) | Helps awake tabs, hurts sleeping ones (see above) | Setting, off by default |

Not tried: changing the toolkit so a window does not load the GL driver's shader compiler (about
38 MB in Hi-Fi and 13 MB per web process), and a trimmed build of the engine library.

Conclusion: one awake page costs at least 129 MB in its web process even with the JIT off, so
under 100 MB for a browser showing a page is not reachable on this engine. With every measured
saving applied the five-tab figure is about 266 MB.
