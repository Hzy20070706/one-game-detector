#!/bin/bash
# 核心测试：准确性用 -O2 跑，内存检查另开一份；两份同时跑
cd "$(dirname "$0")/.."; mkdir -p build/n build/a; for c in third_party/miniz/miniz*.c; do o=build/n/$(basename $c).o; [ -f $o ] || gcc -O2 -c $c -o $o; done
for s in src/core/*.cpp tests/core_test.cpp; do for m in n a; do o=build/$m/$(basename $s).o; if [ ! -f $o ] || [ -n "$(find $s src/core/*.h -newer $o | head -1)" ]; then [ $m = n ] && F="-O2" || F="-O1 -fsanitize=address,undefined"; echo "g++ -std=c++20 $F -c $s -o $o"; fi; done; done | xargs -P 4 -I{} sh -c '{}' || { echo 编译失败; exit 1; }
g++ build/n/*.o -o build/core_test & g++ -fsanitize=address,undefined build/a/*.o build/n/miniz*.o -o build/core_asan & wait
./build/core_test ${1:-} & (timeout 110 env ASAN_OPTIONS=verify_asan_link_order=0 ./build/core_asan quick > build/asan.txt 2>&1; echo "内存检查退出码 $?"; grep -E "ERROR|runtime error" build/asan.txt | head -5) & wait
