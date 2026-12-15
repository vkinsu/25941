#!/bin/sh
# Одно окно: сервер в фоне, два клиента читают файлы с числами и буквами.
cd "$(dirname "$0")" || exit 1
mode=${1:-parallel}
# FAST_NO_DELAY_MODE
fast_mode=0
if [ "$mode" = fast ]; then mode=parallel; fast_mode=1; fi
count=${2:-100}
case "$mode" in parallel|sequential|both) ;; *)
    printf '%s\n' 'Usage: sh demo.sh [parallel|sequential|both|fast] [COUNT]' >&2; exit 1;;
esac
case "$count" in ''|*[!0-9]*) printf '%s\n' 'COUNT must be a positive integer' >&2; exit 1;; esac
[ "$count" -gt 0 ] || exit 1
if [ ! -x ./server ] || [ ! -x ./client ]; then
    printf '%s\n' "Build first: make LIBS='-lsocket -lnsl -lrt' (SunOS)" >&2
    exit 1
fi
if [ ! -f ./view.awk ]; then
    printf '%s\n' 'Missing view.awk: copy it together with demo.sh.' >&2
    exit 1
fi
awk_command=awk
if [ -x /usr/xpg4/bin/awk ]; then
    awk_command=/usr/xpg4/bin/awk
elif command -v nawk >/dev/null 2>&1; then
    awk_command=nawk
fi
if [ "$fast_mode" -eq 1 ]; then
pause_ms=0
start_delay_ms=0
fi
work="/tmp/task32-messages-$$"
(umask 077 && mkdir "$work") || exit 1
server_pid= tee_pid= view_pid= numbers_pid= letters_pid=
cleanup() {
    status=$?
    trap - 0 1 2 15
    for pid in "$numbers_pid" "$letters_pid"; do
        [ -z "$pid" ] || kill -TERM "$pid" 2>/dev/null || :
    done
    if [ -n "$server_pid" ]; then
        kill -TERM "$server_pid" 2>/dev/null || :
        wait "$server_pid" 2>/dev/null || :
    fi
    [ -z "$tee_pid" ] || wait "$tee_pid" 2>/dev/null || :
    [ -z "$view_pid" ] || wait "$view_pid" 2>/dev/null || :
    rm -rf "$work"
    exit "$status"
}
trap cleanup 0
trap 'exit 129' 1
trap 'exit 130' 2
trap 'exit 143' 15
"$awk_command" -v n="$count" 'BEGIN { for (i = 1; i <= n; ++i) { for (j=0; j<200; ++j) printf "%d", (i+j-1)%10; print "" } }' > "$work/numbers.txt"
"$awk_command" -v n="$count" 'BEGIN {
    letters = "abcdefghijklmnopqrstuvwxyz"
    for (i = 1; i <= n; ++i) { for (j=0; j<200; ++j) printf "%s", substr(letters, (i+j-1)%26+1, 1); print "" }
}' > "$work/letters.txt"
mkfifo "$work/output" "$work/view" || exit 1
raw_log="$PWD/journal.log"
: > "$raw_log" || exit 1
"$awk_command" -v pause_ms="${pause_ms:-50}" -f ./view.awk < "$work/view" &
view_pid=$!
tee "$raw_log" < "$work/output" > "$work/view" &
tee_pid=$!
./server "$work/fd" > "$work/output" 2>&1 &
server_pid=$!
attempts=0
until grep LISTEN "$raw_log" >/dev/null 2>&1; do
    kill -0 "$server_pid" 2>/dev/null || exit 1
    attempts=$((attempts + 1))
    [ "$attempts" -lt 6 ] || exit 1
    sleep 1
done
# Метки запуска проходят через тот же tee и остаются в журнале.
printf '\n%s\n' "=== RUN mode=$mode messages_per_client=$count ===" > "$work/output"
send_sequential() {
    printf '\n%s\n' "=== SEQUENTIAL: $count numbers, then $count letters ===" > "$work/output"
    ./client "$work/fd" Client1 "$work/numbers.txt" "${pause_ms:-50}" "${start_delay_ms:-200}" 64 || return 1
    ./client "$work/fd" Client2 "$work/letters.txt" "${pause_ms:-50}" "${start_delay_ms:-200}" 64 || return 1
}
send_parallel() {
    printf '\n%s\n' "=== PARALLEL: $count numbers and $count letters ===" > "$work/output"
    ./client "$work/fd" Client1 "$work/numbers.txt" "${pause_ms:-50}" "${start_delay_ms:-200}" 64 &
    numbers_pid=$!
    ./client "$work/fd" Client2 "$work/letters.txt" "${pause_ms:-50}" "${start_delay_ms:-200}" 64 &
    letters_pid=$!
    wait "$numbers_pid" || return 1
    numbers_pid=
    wait "$letters_pid" || return 1
    letters_pid=
}
case "$mode" in
    sequential) send_sequential || exit 1;;
    parallel) send_parallel || exit 1;;
    both) send_sequential && send_parallel || exit 1;;
esac
# Сервер дочитывает байты и выводит EOF каждого соединения перед остановкой.
expected=2
[ "$mode" != both ] || expected=4
attempts=0
while :; do
    received=$(grep -c ' | EOF ' "$raw_log" 2>/dev/null || :)
    [ "${received:-0}" -ge "$expected" ] && break
    kill -0 "$server_pid" 2>/dev/null || exit 1
    attempts=$((attempts + 1))
    [ "$attempts" -lt 6 ] || exit 1
    sleep 1
done
kill -TERM "$server_pid" || exit 1
wait "$server_pid" || exit 1
server_pid=
wait "$tee_pid" || exit 1
tee_pid=
wait "$view_pid" || exit 1
view_pid=
printf "\n%s\n" "Журнал операций: $raw_log"

# DEMO_TIME_SUMMARY
case "${PWD##*/}" in
    task31*) version='31 — poll';;
    task32*) version='32 — SIGIO';;
esac

"$awk_command" -F '[|]' -v version="$version" -v expected="$expected" '
function ms(text, a) {
    gsub(/ /, "", text)
    split(text, a, ":")
    return (a[1]*3600 + a[2]*60 + a[3])*1000
}
NF == 8 {
    event=$5
    gsub(/ /, "", event)

    if (event == "CONNECT" && !started) {
        first=ms($1)
        started=1
    }
    if (event == "EOF") {
        last=ms($1)
        bytes += $7
        finished++
    }
    if (event == "ERROR" || event == "MALFORMED")
        failed=1
}
END {
    if (!started || finished != expected || failed) {
        print "Передача завершилась не полностью — проверь журнал."
        exit 1
    }
    elapsed=last-first
    if (elapsed < -43200000)
        elapsed += 86400000
    if (elapsed < 0) {
        print "Системные часы изменились — повтори запуск."
        exit 1
    }

    printf "\nВерсия: %s\n", version
    printf "Получено: %.0f байт\n", bytes
    printf "Полная передача и обработка: %.0f мс\n", elapsed
}' "$raw_log"
