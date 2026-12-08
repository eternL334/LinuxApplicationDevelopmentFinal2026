#!/bin/sh
set -eu
export LC_ALL=C
prog=${ERGOPW:-./ergopw}

check_shape() {
    length=$1
    count=$2
    shift 2
    output=$("$prog" "$@")
    printf '%s\n' "$output" | awk -v n="$length" -v count="$count" '
        length($0) != n || /[^a-z]/ { bad = 1 }
        END { exit (bad || NR != count) }
    '
}

check_invalid() {
    status=0
    output=$("$prog" "$@" 2>/dev/null) || status=$?
    test "$status" -eq 2
    test -z "$output"
}

check_shape 22 1
check_shape 8 7 --length 8 --count=7
check_shape 128 2 -l128 -n2
check_shape 22 1 --caps
check_shape 8 3 --caps=none --comfort 0 -l8 -n3
check_shape 22 1 --caps=start --comfort=0.5
check_shape 22 1 --comfort 0.75 --caps=next
check_shape 128 2 --caps=both --comfort=2.00 -l128 -n2
"$prog" --help | grep -q -- '--length'
"$prog" -h | grep -q -- '--count'
"$prog" -h | grep -q -- '--caps'
"$prog" -h | grep -q -- '--comfort'
check_invalid --length 7
check_invalid -l 129
check_invalid -l
check_invalid --count 0
check_invalid -n -3
check_invalid -n 2x
check_invalid -n 9999999999999999999999999999999999999999
check_invalid --caps=
check_invalid --caps=all
check_invalid --caps start
check_invalid --comfort
for invalid in '' -1 +1 2.01 3 1.234 0,75 1e0 nan 1.2x; do
    check_invalid "--comfort=$invalid"
done
check_invalid --unknown
check_invalid extra
if command -v locale >/dev/null 2>&1; then
    ru_locale=$(locale -a | awk 'tolower($0) ~ /^ru_ru\.utf-?8$/ { print; exit }')
    if test -n "$ru_locale"; then
        (
            export LC_ALL="$ru_locale"
            check_shape 22 1 --caps --comfort=0.75
            check_invalid --comfort=0,75
        )
    fi
fi
if test -w /dev/full; then
    status=0
    "$prog" >/dev/full 2>/dev/null || status=$?
    test "$status" -eq 1
fi
