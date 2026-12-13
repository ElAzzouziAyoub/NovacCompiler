#!/bin/sh
set -eu

root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"

check_valid() {
    "$root/novac" "$1" > compile.log
    test -s out.s
    test -s cfg.dot
    grep -q 'jal  f_main' out.s
    grep -q 'digraph CFG' cfg.dot
    rm out.s cfg.dot
}

check_invalid() {
    if "$root/novac" "$1" > compile.log; then
        printf 'Compilation acceptée à tort (%s)\n' "$1" >&2
        exit 1
    else
        test "$?" -eq 1
    fi
    grep -q 'compilation arretee' compile.log
    test ! -e out.s
    test ! -e cfg.dot
}

check_valid "$root/tests/test.nc"
check_valid "$root/examples/demo.nc"
check_invalid "$root/tests/test_erreur.nc"
grep -q 'Erreur lexicale' compile.log
grep -q 'Erreur syntaxique' compile.log
grep -q 'Erreur semantique' compile.log

while IFS= read -r statement; do
    printf 'int main() { int i = 0; %s return 0; }\n' "$statement" > invalid.nc
    check_invalid invalid.nc
done <<'CASES'
while (true) { break; }
while (true) { continue; }
switch (i) { case 0: i = 1; }
for (i = 0; i < 3; i = i + 1) { }
do { i = 1; } while (false);
int a[3];
i = i[0];
i[0] = 1;
print "texte";
return;
float x;
CASES

printf 'void f() { return; } int main() { return 0; }\n' > invalid.nc
check_invalid invalid.nc

# Les deux x sont stockes separement avant et apres la declaration locale.
printf 'int x = 4; int main() { print x; int x = x + 1; print x; return 0; }\n' > shadow.nc
"$root/novac" shadow.nc > compile.log
test "$(grep -c 'la   t2, v_x' out.s)" -eq 2

mkdir blocked
mkdir blocked/out.s
if (cd blocked && "$root/novac" "$root/examples/demo.nc" > compile.log 2> error.log); then
    printf 'Échec d’écriture ignoré (out.s)\n' >&2
    exit 1
fi
grep -q 'out.s' blocked/error.log

printf 'Exemples valides, diagnostics et syntaxe retirée vérifiés.\n'
