# nL Intelligence

`nl-intelligenced` is the service behind the notch's **nL Intelligence** page. It ships in the
optional `nexiloop-intelligence` package and is **off by default**. While it is off, nothing runs
and the notch looks the same as without it.

## What it does

- **Answers, local first.** It picks a harness in this order:
  - a model on this computer: Ollama, LM Studio, a llama.cpp server, or downloaded `.gguf` files;
  - otherwise, a command-line agent you installed: Claude Code, Codex, opencode, aider, goose, or
    one you add as `custom.<id>.command` in `intelligence.conf`.

  The notch picker sets the harness, model, context (limited to what fits in memory) and effort.
  It says when your next message will go to a different harness ("hand-off").
- **Canvases (`nl.canvas.v1`).** Answers can include a canvas, which is checked against a fixed
  catalogue: unknown node types, unknown fields and unregistered capabilities are rejected.
  - A model's canvas is always marked **AI**. Only utility canvases are marked **LIVE**.
  - Canvases can be saved with versions, rolled back, pinned as a launcher app, or exported as JSON.
- **Utility canvases that need no model:**
  - diagnostics, storage, git, appearance, and the process/audio cockpit;
  - canvases for files dropped on the page: CSV, logs, PDFs, images and folders.
- **Capability broker.** Actions come in three tiers:

  | Tier | What it covers |
  | --- | --- |
  | Read-only | Reading state. |
  | Reversible | Changes recorded with an undo; **Undo Task** reverses them. |
  | Confirm | Terminate a process, move files to Trash, delegate to an agent. |

  - A **Confirm** action is approved only by a click in the notch.
  - A model may call read-only capabilities only. Anything it asks to change must come back to you
    as a button.
  - Nothing runs a shell. Paths are restricted to your home folder, and credential folders are
    excluded.
  - Every action is audited.
- **Memory** is stored in SQLite (WAL) under `~/.local/share/nexiloop/intelligence`.
- **Push-to-talk:** optional. It uses `pw-record` and whisper.cpp to listen, and espeak-ng or piper
  to speak.

## Commands

`nl-intelligenced --help` lists them all. The ones Settings and the Setup Assistant use:

```
nl-intelligenced enable | disable
nl-intelligenced provision lite|balanced|voice|runtime|voice-runtime
nl-intelligenced remove PACK
nl-intelligenced select HARNESS [MODEL [EFFORT [CONTEXT]]]
nl-intelligenced voice on|off
nl-intelligenced memories | forget ID | canvases | delete-canvas ID | audit [N] | clear
nl-intelligenced selftest
```

Settings › nL Intelligence covers:

- the master switch;
- harness, effort and context;
- downloads, with progress;
- voice;
- memories, saved canvases and recent actions;
- clearing all data.

## Budgets and checks

- **Package size:** under 50 MB. CI gates this in `debs.yml`, which also runs the self-test with no
  network.
- **Memory:** 0 MB while off; 30 MB or less while idle. A loaded model is stopped after
  `unload_after_minutes` (5 by default) without use.
- **VM probe:** `nexiloop-probe` records:
  - process counts while off, after enabling, and after disabling;
  - idle PSS;
  - screenshots of the notch page, utility canvases, a dropped CSV and the Settings pane.

  `tools/ci/nxp-report.py` reports these against the budgets.
