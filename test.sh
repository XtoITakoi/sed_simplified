set -eu

program=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
file="$tmp/input.txt"

check() {
    printf '%b' "$2" > "$file"
    printf '%b' "$3" > "$tmp/expected"
    "$program" "$file" "$1"
    diff -u "$tmp/expected" "$file"
}

check 's/[0-9]+/N/' 'id=12 x=3\n' 'id=N x=N\n'
check '/^DEBUG/d' 'DEBUG 1\n\nkeep DEBUG\nDEBUG 2' '\nkeep DEBUG\n'
check 's/^/> /' 'abc\n\nlast' '> abc\n> \n> last'
check 's/$/!/' 'abc\n\nlast' 'abc!\n!\nlast!'
check 's/x*/-/' 'xxa\nabc\n\n' '-a-\n-a-b-c-\n-\n'
check 's/a*/-/' 'ab' '-b-'
check 's/a/aa/' 'aba' 'aabaa'
check 's/aa/X/' 'aaa' 'Xa'
check 's/old//' 'old keep old\n' ' keep \n'
check 's/no/yes/' 'abc' 'abc'
check '/^$/d' '\nabc\n\n' 'abc\n'
check 's/^/>/' '' ''
check '/x/d' '' ''
check 's/[0-9]/&\1/' '7' '&\\1'
check 's/./x/' 'ab\r\n' 'xxx\n'

printf 'keep unchanged\n' > "$file"
cp "$file" "$tmp/expected"

expect_error() {
    status=0
    "$@" > "$tmp/stdout" 2> "$tmp/stderr" || status=$?
    test "$status" -eq 1
    test -s "$tmp/stderr"
    diff -u "$tmp/expected" "$file"
}

expect_error "$program" "$file" 's//x/'
expect_error "$program" "$file" '//d'
expect_error "$program" "$file" 's/[/x/'
expect_error "$program" "$file" 's/a/b/g'
expect_error "$program" "$file" '/a/p'
expect_error "$program" "$file"
expect_error "$program" "$tmp/missing" '/a/d'

large=$(awk 'BEGIN { for (i = 0; i < 16384; ++i) printf "x" }')
(
    trap '' XFSZ
    ulimit -f 1
    expect_error "$program" "$file" "s/keep/$large/"
)
set -- "$tmp"/.sed_simplified.*
test ! -e "$1"

awk 'BEGIN { for (i = 0; i < 100000; ++i) printf "a"; printf "42" }' > "$file"
sed -E 's/[0-9]+/N/g' "$file" > "$tmp/expected"
"$program" "$file" 's/[0-9]+/N/'
diff -u "$tmp/expected" "$file"
printf 'Все проверки пройдены\n'
