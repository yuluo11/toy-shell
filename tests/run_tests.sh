#!/bin/sh

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd) || exit 1
TOYSH=$ROOT_DIR/build/toysh

if [ ! -x "$TOYSH" ]; then
    printf '%s\n' 'build/toysh not found; run cmake -S . -B build && cmake --build build first.' >&2
    exit 1
fi

TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/toysh-tests.XXXXXX") || exit 1
trap 'rm -rf "$TMP_DIR"' 0 1 2 3 15

PASS_COUNT=0
FAIL_COUNT=0

pass_test() {
    PASS_COUNT=$((PASS_COUNT + 1))
    printf 'PASS: %s\n' "$1"
}

fail_test() {
    FAIL_COUNT=$((FAIL_COUNT + 1))
    printf 'FAIL: %s\n' "$1"
}

printf 'echo hello\nexit\n' | "$TOYSH" >"$TMP_DIR/echo.out" 2>&1
status=$?
if [ "$status" -eq 0 ] && grep -Fq 'hello' "$TMP_DIR/echo.out"; then
    pass_test 'echo hello'
else
    fail_test 'echo hello'
fi

printf 'echo hello | grep hello | wc -c\nexit\n' | "$TOYSH" >"$TMP_DIR/pipeline.out" 2>&1
status=$?
if [ "$status" -eq 0 ] && grep -Eq '[[:space:]]6([[:space:]]|$)' "$TMP_DIR/pipeline.out"; then
    pass_test 'multi-level pipeline wc -c'
else
    fail_test 'multi-level pipeline wc -c'
fi

redirect_file=$TMP_DIR/redirect.txt
redirect_expected=$TMP_DIR/redirect.expected
printf 'first\nsecond\n' >"$redirect_expected"
printf 'echo first > %s\necho second >> %s\ncat %s\nexit\n' \
    "$redirect_file" "$redirect_file" "$redirect_file" |
    "$TOYSH" >"$TMP_DIR/redirect.out" 2>&1
status=$?
if [ "$status" -eq 0 ] && diff -u "$redirect_expected" "$redirect_file" >/dev/null &&
    grep -Fq 'first' "$TMP_DIR/redirect.out" &&
    grep -Fq 'second' "$TMP_DIR/redirect.out"; then
    pass_test '> and >> followed by cat'
else
    fail_test '> and >> followed by cat'
fi

input_file=$TMP_DIR/input.txt
printf 'abc\nxyz\n' >"$input_file"
printf 'cat < %s\nexit\n' "$input_file" |
    "$TOYSH" >"$TMP_DIR/input.out" 2>&1
status=$?
if [ "$status" -eq 0 ] && grep -Fq 'abc' "$TMP_DIR/input.out" &&
    grep -Fq 'xyz' "$TMP_DIR/input.out"; then
    pass_test 'cat < input'
else
    fail_test 'cat < input'
fi

cd_dir=$TMP_DIR/cd-target
mkdir "$cd_dir"
cd_dir=$(CDPATH= cd -- "$cd_dir" && pwd) || exit 1
printf 'cd %s\npwd\ncd -\npwd\nexit\n' "$cd_dir" |
    "$TOYSH" >"$TMP_DIR/cd.out" 2>&1
status=$?
if [ "$status" -eq 0 ] && grep -Fq "$cd_dir" "$TMP_DIR/cd.out" &&
    grep -Fq "$ROOT_DIR" "$TMP_DIR/cd.out"; then
    pass_test 'cd and cd -'
else
    fail_test 'cd and cd -'
fi

printf 'cat <\nexit\n' | "$TOYSH" >"$TMP_DIR/syntax-redirection.out" 2>&1
status=$?
if [ "$status" -eq 2 ] &&
    grep -Fq 'expected a filename after redirection operator' "$TMP_DIR/syntax-redirection.out"; then
    pass_test 'syntax error: cat <'
else
    fail_test 'syntax error: cat <'
fi

printf 'echo hi |\nexit\n' | "$TOYSH" >"$TMP_DIR/syntax-pipeline.out" 2>&1
status=$?
if [ "$status" -eq 2 ] && grep -Fq 'missing command' "$TMP_DIR/syntax-pipeline.out"; then
    pass_test 'syntax error: echo hi |'
else
    fail_test 'syntax error: echo hi |'
fi

printf 'echo hi & 2\nexit\n' | "$TOYSH" >"$TMP_DIR/syntax-background.out" 2>&1
status=$?
if [ "$status" -eq 2 ] &&
    grep -Fq "'&' must appear at the end" "$TMP_DIR/syntax-background.out"; then
    pass_test 'syntax error: echo hi & 2'
else
    fail_test 'syntax error: echo hi & 2'
fi

printf '%s passed, %s failed\n' "$PASS_COUNT" "$FAIL_COUNT"
if [ "$FAIL_COUNT" -ne 0 ]; then
    exit 1
fi
