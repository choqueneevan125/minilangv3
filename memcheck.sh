#!/bin/bash
# Passe chaque test sous valgrind
bin=${1:-build/minilang-vg}
[ -x "$bin" ] || { echo "Binaire absent : $bin (lancer make memcheck)"; exit 1; }
export MINILANG_PATH="$PWD/build/modules"
fail=0; n=0
for f in tests/*.ml; do
    n=$((n+1))
    printf '5\n5\n5\n' | timeout 60 valgrind -q --error-exitcode=99 --leak-check=full \
        --show-leak-kinds=all --errors-for-leak-kinds=all "$bin" "$f" >/dev/null 2>/tmp/vg.$$
    rc=$?
    if [ $rc -eq 99 ] || [ $rc -ge 124 ] || { [ $rc -ne 0 ] && ! grep -qE 'zero|zéro|invalide|profonde|natif|attendu|multidimensionnels' /tmp/vg.$$; }; then
        echo "ECHEC ($rc) $f"; head -15 /tmp/vg.$$; fail=$((fail+1))
    fi
done
rm -f /tmp/vg.$$
echo "$n tests, $fail en échec"
[ $fail -eq 0 ]
