#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 tests/build_host_v62.py
cc -I. -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
   tests/fastreader_host_v62.c epub_core.c -o reader_san_v62
cc -I. -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
   tests/epub_test_driver.c epub_core.c -o epub_san_v62
python3 tests/regression_v62.py
./reader_san_v62 tests/multichapter.epub x chaptertest
