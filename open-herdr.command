#!/bin/sh
set -eu
cd "$(dirname "$0")"
lab="$(pwd -P)"
herdr="$HOME/.local/bin/herdr-app"

spaces="$("$herdr" ls)" || {
    printf '%s\n' 'Open Herdr, then run this launcher again.' >&2
    exit 1
}
if printf '%s\n' "$spaces" | /usr/bin/grep -Fq 'Smart Backpack Lab'; then
    printf '%s\n' 'Select Smart Backpack Lab in Herdr.'
    exit 0
fi

made="$("$herdr" do space.new --name 'Smart Backpack Lab' --folder "$lab" --tab 'Firmware' \
    --argv '["/bin/zsh","-lc","nvim src/main.cpp; exec /bin/zsh -i"]')"
editor="$(printf '%s' "$made" | /usr/bin/python3 -c 'import json,sys; print(json.load(sys.stdin).get("pane") or "")' 2>/dev/null || true)"
"$herdr" do pane.split --direction right --argv '["/opt/homebrew/bin/codex","--sandbox","read-only"]'
if [ -n "$editor" ]; then
    "$herdr" do pane.split --pane "$editor" --direction down >/dev/null
fi
"$herdr" do tab.new --name Guide --mod course --focus false \
    --props "{\"root\":\"$lab\",\"sections\":[{\"label\":\"Learning guide\",\"file\":\"LEARNING_GUIDE.md\"},{\"label\":\"README\",\"file\":\"README.md\"},{\"label\":\"Tutor rules\",\"file\":\"AGENTS.md\"}]}" >/dev/null
"$herdr" ls
