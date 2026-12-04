# Consolidation Ledger

Tracks every migrated, adapted, reimplemented, excluded, or retired item on `consolidation/nexiloop-debian-cutefish`.

| Phase | Source | SHA | Item / Path | Action | Reason | Verification |
|---|---|---|---|---|---|---|
| 0 | A (`grok-master-rewrite`) | `f8e74b32` | Entire base tree including 9-file notch/island, lock, compositor, apps, compat | Base | Deepest modular notch, shell, WPE Ask, 16 Cupertino panes, Reef/Darling/Wine, Agent Desktop | Verified frozen SHA |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` | Copied | Authoritative Debian/Cutefish masterplan (blob `989b62ad`) | Blob verified |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `references/{cupertino,user-attachments,xnu/desktop.jpg}`, `docs/ref/glass-{dark,light}-ref.jpg` | Copied | Complete visual reference set | Files checked in |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `os/cutefish/UPSTREAM.md`, `tools/cutefish-sync.sh` | Adapted | Reconciled directory names to Grok's 22 `os/cutefish/*` subtrees | Directory listing verified |
| 0 | I (`capy-rewrite`) | `e685b441` | `docs/DROPPY-NOTCH.md` | Copied | Reference spec only; Grok's exact notch untouched | File checked in |
| 0 | B (`devin-nexiloopOS-rewrite`) | `55ab037c` | `THIRD_PARTY.md` Debian/Cutefish/Cupertino/compat/protocol notices | Merged | Complete license & copyright attribution | Merged into `THIRD_PARTY.md` |
| 0 | E (`cursor/nexiloop-cua-isolated-e70f`) | `344a3717` | Entire branch | Excluded | Exact commit & tree alias of D | Tree hash verified |
| 0 | G (`antigravity/nexiloop-debian-cutefish-rewrite`) | `ab1e6b6a` | Entire branch | Excluded (covered via J) | Identical production source to J | Tree diff verified |
