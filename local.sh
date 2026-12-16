set -eu
cd "$(dirname "$0")"
make -f Makefile.local -j "${JOBS:-5}"
cp build/obj/release/{npp,libnpp_embed.a} build/
python3 -m compileall -q studio
for test in ide lab workspace storage insights; do python3 studio/test_$test.py; done
python3 studio/test_lsp_live.py build/npp
