---
name: hi-fi-agent
description: Drive the Hi-Fi web browser on this computer from the command line - open an agent space, read the page as a snapshot of numbered elements, click, fill, wait and capture screenshots. Use when a task needs a real browser (signing in, forms, sites that need JavaScript).
---

# Driving Hi-Fi

Hi-Fi gives each agent a **space** of its own: its own tabs and, by default, its own profile
(cookies and storage), so the user's sessions are never touched. The user sees the space in
Hi-Fi's sidebar and in the notch, and can take over or stop it at any time.

Every command prints JSON with `"ok": true` or `"ok": false` and an `"error"`.

## Start

```bash
hi-fi agent new --name "Flights" https://example.com     # -> {"ok":true,"space":"agent3"}
```

`--profile shared` uses the user's own logins (Hi-Fi asks the user first). To use one site's
login only: `hi-fi agent login agent3 example.com` (also asked).

## Look, then act

```bash
hi-fi agent snapshot agent3          # the page as numbered elements: e1 link "Sign in", e2 textbox "Email" ...
hi-fi agent click agent3 e1          # by ref from the latest snapshot
hi-fi agent click agent3 "Sign in"   # or by visible text
hi-fi agent fill agent3 e2 "me@example.com"
hi-fi agent select agent3 e5 "Economy"
hi-fi agent press agent3 Enter
hi-fi agent scroll agent3 down
hi-fi agent wait agent3 load                 # also: wait agent3 text "Results", wait agent3 ref e9, wait agent3 ms 500
hi-fi agent capture agent3 --out /tmp/page.png
hi-fi agent read agent3                      # the page's text
hi-fi agent open agent3 https://example.com/other
hi-fi agent back agent3 / forward / reload
```

Take a new snapshot after anything that changes the page: refs belong to one snapshot.

## Tell the user what you are doing

```bash
hi-fi agent task agent3 "Find a return flight under $400" --steps 6
hi-fi agent step agent3 2 "Comparing dates"
hi-fi agent done agent3 "Found 3 options"      # or: hi-fi agent failed agent3 "Site is down"
```

## Approvals

Hi-Fi stops and asks the user before a step that pays, deletes, sends a message, submits
personal details, or clicks something that is unclear. The command then waits for the answer
and returns `"approved": true` (possibly with values the user edited, in `"values"`) or
`"ok": false, "error": "declined"`. Do not try to get around a refusal; ask the user instead.

If the user takes over (`"error": "user has control"`), wait: `hi-fi agent wait agent3 handback`.

## Spaces the agent may not use

Spaces the user owns, and private windows, refuse every command. `hi-fi agent spaces` lists the
spaces you can use.

## Finish

```bash
hi-fi agent close agent3     # closes the space; its audit log stays (hi-fi agent log agent3)
```

## From D-Bus

The same requests work on the session bus, for programs that do not run a shell. The service is
`org.nexiloop.HiFi`, object `/HiFi`, interface `org.nexiloop.HiFi`; the bus starts Hi-Fi in the
background if it is not running.

| Method | In | Out | What it does |
| --- | --- | --- | --- |
| `Agent` | `s` request | `s` reply | One JSON request, exactly as `hi-fi agent` sends it, e.g. `{"cmd":"snapshot","space":"agent3"}`. The reply comes when the step is done (an approval waits for the user). |
| `Spaces` | | `s` json | The agent spaces and their state (`idle`, `running`, `user`, `paused`, `done`, `failed`). |
| `Takeover` / `Handback` / `Stop` | `s` space | `b` done | What the notch's buttons do: the user takes control, gives it back, or stops the agent. |
| `Open` | `s` url | | Opens a tab in the user's window (words are searched). |
| `NewWindow` | `b` private | | A new window; a private one is never visible to agents. |
| `Show` | | | Brings Hi-Fi forward. |
| `Ask` | `s` question | | Asks Hi-Fi's assistant, when the user has turned AI on. |

The `AgentsChanged` signal fires whenever a space starts, changes state or closes. The same list is
written to `$XDG_RUNTIME_DIR/hi-fi/agents.json`, which the notch reads for its live activity.

```bash
busctl --user call org.nexiloop.HiFi /HiFi org.nexiloop.HiFi Agent s '{"cmd":"spaces"}'
```
