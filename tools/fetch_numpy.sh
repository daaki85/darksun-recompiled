#!/bin/sh
# fetch_numpy.sh windows|linux FOLDER: NumPy 1.26.4 (BSD 3-clause), its maker's own build for Python 3.12, into FOLDER (a release's
# site-packages), without its tests, headers and typing files: tools/hd2d/ cuts the HD-2D view's areas with it.
# (Not a newer one: this also runs on glibc 2.17 and on the Wine the tests use.) Needs curl, sha256sum, python3.
set -e
OUT=$2
[ -n "$OUT" ] || { echo "usage: fetch_numpy.sh windows|linux FOLDER" >&2; exit 2; }
AT=https://files.pythonhosted.org/packages
case $1 in
  windows) URL=$AT/16/2e/86f24451c2d530c88daf997cb8d6ac622c1d40d19f5a031ed68a4b73a374/numpy-1.26.4-cp312-cp312-win_amd64.whl
           SHA256=08beddf13648eb95f8d867350f6a018a4be2e5ad54c8d8caed89ebca558b2818 ;;
  linux) URL=$AT/0f/50/de23fde84e45f5c4fda2488c759b69990fd4512387a8632860f3ac9cd225/numpy-1.26.4-cp312-cp312-manylinux_2_17_x86_64.manylinux2014_x86_64.whl
         SHA256=675d61ffbfa78604709862923189bad94014bef562cc35cf61d3a07bba02a7ed ;;
  *) echo "fetch_numpy.sh: windows or linux, not $1" >&2; exit 2 ;;
esac
if grep -q "$SHA256" "$OUT/numpy/SOURCE.txt" 2>/dev/null; then exit 0; fi
echo "NumPy 1.26.4"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
curl -sSfL -o "$T/numpy.whl" "$URL"
echo "$SHA256 *$T/numpy.whl" | sha256sum -c - >/dev/null || { echo "fetch_numpy.sh: the download is not ${URL##*/} (SHA-256 mismatch): nothing unpacked" >&2; exit 1; }
mkdir -p "$OUT"
rm -rf "$OUT/numpy" "$OUT/numpy.libs" "$OUT"/numpy-*.dist-info
python3 - "$T/numpy.whl" "$OUT" <<'PY'
import os, re, sys, zipfile
LEFT = re.compile(r"/tests/|/include/|/f2py/|/typing/|/_pyinstaller/|/_examples/|core/lib/|/bin/|\.data/|_umath_tests|_rational_tests|_operand_flag|_struct_ufunc|_simd\.|distutils/"
                  r"|conftest|\.(pyi|pxd|pyx|lib|a|pdb)$")
with zipfile.ZipFile(sys.argv[1]) as z:
    for i in z.infolist():
        if i.is_dir() or LEFT.search(i.filename): continue
        to = os.path.join(sys.argv[2], *i.filename.split("/")); os.makedirs(os.path.dirname(to), exist_ok=True)
        with open(to, "wb") as f: f.write(z.read(i))
PY
printf 'NumPy 1.26.4, its maker'"'"'s build (BSD 3-clause; the licences are in numpy-1.26.4.dist-info/licenses), without its tests, headers and typing files.\nFrom: %s\nSHA-256: %s\n' "$URL" "$SHA256" > "$OUT/numpy/SOURCE.txt"
