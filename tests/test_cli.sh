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
"$prog" --help | grep -q -- '--length'
"$prog" -h | grep -q -- '--count'
check_invalid --length 7
check_invalid -l 129
check_invalid -l
check_invalid --count 0
check_invalid -n -3
check_invalid -n 2x
check_invalid -n 9999999999999999999999999999999999999999
check_invalid --unknown
check_invalid extra
if test -w /dev/full; then
    status=0
    "$prog" >/dev/full 2>/dev/null || status=$?
    test "$status" -eq 1
fi
