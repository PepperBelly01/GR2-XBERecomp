#!/bin/sh
# Prints a function's disassembly from the recompiled code (the comments in generated\game), for GR2 or Summit Strike.
# Usage: tools/asm.sh gr2|ss ADDR            one function, e.g. tools/asm.sh ss 1D3F30
#        tools/asm.sh diff GR2ADDR SSADDR    the two side by side as a diff, addresses taken out
# Needs a build of each (GR2's in games\GhostRecon2\generated).
here=$(cd "$(dirname "$0")/.." && pwd)
gen() { case $1 in gr2) echo "$here/../GhostRecon2/generated/game";; *) echo "$here/generated/game";; esac; }
func() {
    a=$(printf '%08X' "0x$2")
    f=$(grep -l "X86_FUNC(__imp__sub_$a)" "$(gen "$1")"/x86_recomp.*.cpp | head -1)
    [ -z "$f" ] && { echo "sub_$a not found in $1's generated code" >&2; return 1; }
    awk -v s="X86_FUNC(__imp__sub_$a)" 'index($0, s) == 1 {on = 1; next} on && /^X86_(WEAK_)?FUNC/ {exit}
        on && /^\t\/\/ [0-9A-F]{8} / {sub(/^\t\/\/ /, ""); print}' "$f"
}
norm() { sed -E 's/^[0-9A-F]{8} //; s/0x[0-9A-F]{5,8}\b/ADDR/g; s/\b[0-9A-F]{6,8}h?\b/ADDR/g'; }
case $1 in
diff) func gr2 "$2" | norm > /tmp/asm_gr2.txt; func ss "$3" | norm > /tmp/asm_ss.txt
      diff /tmp/asm_gr2.txt /tmp/asm_ss.txt;;
*) func "$1" "$2";;
esac
