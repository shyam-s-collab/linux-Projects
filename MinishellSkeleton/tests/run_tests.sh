#!/bin/sh
set -eu

OUT="tests/output.txt"
ACTUAL="tests/actual.txt"

./msh > "$OUT" <<'EOF'
pwd
echo hello
false
echo $?
true
echo $?
printf one
PS1=test>
echo changed
echo alpha beta gamma | wc -w
exit
EOF

sed 's/.*msh> //g; s/.*test> //g' "$OUT" | sed '/^$/d' > "$ACTUAL"

grep -q "hello" "$ACTUAL"
grep -q "^1$" "$ACTUAL"
grep -q "^0$" "$ACTUAL"
grep -q "one" "$ACTUAL"
grep -q "changed" "$ACTUAL"
grep -q "^3$" "$ACTUAL"

echo "All tests passed"
