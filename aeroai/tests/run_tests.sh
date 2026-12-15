#!/bin/sh
# Regression tests: MCQ answer letters + calculation values. Usage: sh tests/run_tests.sh
cd "$(dirname "$0")/.." && make -s host >/dev/null || exit 1
fail=0; total=0
check_mcq(){ # file expected-letters
  got=$(./aeroai_host "tests/$1" | grep -E "^ANSWER: \(" | sed 's/ANSWER: (\(.\)).*/\1/' | tr -d '\n')
  i=1; for e in $(echo "$2" | sed 's/./& /g'); do
    g=$(echo "$got" | cut -c$i); total=$((total+1))
    [ "$g" = "$e" ] || { echo "FAIL $1 MCQ#$i expected $e got $g"; fail=$((fail+1)); }
    i=$((i+1)); done; }
check_val(){ # file pattern
  total=$((total+1))
  ./aeroai_host "tests/$1" | grep -qF -- "$2" || { echo "FAIL $1 missing: $2"; fail=$((fail+1)); }; }
check_mcq questions.txt BBCABABA
check_mcq hard.txt ABCABAACAABBCBAA
check_mcq blind.txt BABAAACAABCBBAAACAAB
check_mcq blind2.txt BAABBAAAAAAAAACAAAAA
for v in "L (lift) = 1.764e+04 N" "Di (induced drag) = 389.9 N" "Re (Reynolds number) = 4.108e+06" \
  "Vstall (stall speed) = 28.77 m/s" "V (freestream velocity) = 33.2 m/s" "V2 (velocity at 2) = 20 m/s" \
  "cl (section lift coefficient) = 0.6664" "(L/D)max (max lift-to-drag ratio) = 14.91" \
  "CL (wing lift coefficient) = 0.4605" "delta (boundary layer thickness) = 0.008546 m" \
  "Cf (skin friction coefficient) = 0.001135" "L' (lift per unit span) = 1225 N/m" \
  "a_w (wing lift slope) = 4.383 /rad" "R (glide range) = 4.5e+04 m" "Cp (pressure coefficient) = -0.3741" \
  "alpha_i (induced angle) = 2.084 deg" "V2 (velocity at 2) = 44.54 m/s"; do check_val questions.txt "$v"; done
for v in "CL (wing lift coefficient) = 1.052" "M (Mach number) = 0.312" "Cf (skin friction coefficient) = 0.004644" \
  "V* (speed for (L/D)max) = 65.59 m/s" "(L/D)max (max lift-to-drag ratio) = 15.58" "V (freestream velocity) = 28.29 m/s" \
  "Gamma (circulation) = 16.33 m^2/s" "Cp (pressure coefficient) = 0" "CL (wing lift coefficient) = 0.4803" \
  "Vstall (stall speed) = 26.45 m/s" "Ve (equivalent airspeed) = 66.31 m/s" "alpha (angle of attack) = 5.295 deg"; do check_val hard.txt "$v"; done
echo "$((total-fail))/$total passed"
[ $fail -eq 0 ]
