cd "$(dirname "$0")/.."; L=$(grep '^L=' build.sh | sed 's/^L="//;s/"$//')
x86_64-w64-mingw32-g++-posix -municode -O1 -std=c++20 -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 tests/win_test.cpp $(ls build/o/*.o | grep -v -e src_ui_ -e res.o) $L -o build/win_test.exe 2>&1 | grep -E "error|undefined" | head
