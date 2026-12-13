# step.sh: what the build scripts share (build_all.sh, build_mod.sh, rebuild.sh, converge.sh and
# converge_mod.sh's relift), read with `. tools/step.sh` from the repository's folder; not run by itself.
#
# step FILTER COMMAND...: a step, its output cut down by FILTER ("tail -1", "head -1", "cut -c1-60").
# A step that fails stops the script with all it printed: a plain `COMMAND | tail -1` has tail's exit
# status, and the build went on to "built" with the program of an earlier build.
step() {
  filter=$1; shift
  out=$("$@") || { printf '%s\n' "$out"; echo "${0##*/}: \"$*\" failed" >&2; exit 1; }
  [ -z "$out" ] || printf '%s\n' "$out" | $filter
}
# compile DIR: `cmake --build DIR`, with nothing said unless it fails: then its errors (its last lines
# when it names none) and the script stops. (`cmake --build DIR 2>&1 | grep -E "error|FAILED" || true`
# never failed.)
compile() {
  out=$(cmake --build "$1" 2>&1) || { printf '%s\n' "$out" | grep -E "error|FAILED" || printf '%s\n' "$out" | tail -5; echo "${0##*/}: the compile failed" >&2; exit 1; }
}
