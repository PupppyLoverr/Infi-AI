# nexiloopOS: zero-idle-RAM lazy aliases for AI coding agents & crash diagnosis.
export PATH="$HOME/.local/bin:$PATH"
ai()       { nexiloop-ai "$@"; }
diagnose() { nexiloop-diagnose "$@"; }
for _nl_ag in claude codex grok opencode aider; do
  if ! command -v "$_nl_ag" >/dev/null 2>&1; then
    eval "$_nl_ag() { nexiloop-ai $_nl_ag "\$@"; }"
  fi
done
unset _nl_ag
