#!/bin/sh
# Sends a notice to the desk bot's screen.
#
#   notify-bot.sh done "Tarea terminada"
#   notify-bot.sh attention "Claude te necesita"
#
# The bot's address comes from $DESKBOT_HOST, or from the first line of
# ~/.config/deskbot/host, or defaults to deskbot.local.
#
# It never fails and never waits more than two seconds, so it is safe to call
# from hooks: a bot that is switched off must not slow anything down.

kind="${1:-done}"
text="${2:-Listo}"

host="$DESKBOT_HOST"
if [ -z "$host" ] && [ -r "$HOME/.config/deskbot/host" ]; then
  host=$(head -n 1 "$HOME/.config/deskbot/host")
fi
host="${host:-deskbot.local}"

curl --silent --max-time 2 --output /dev/null \
  --data-urlencode "kind=$kind" \
  --data-urlencode "text=$text" \
  "http://$host/notify" || true
