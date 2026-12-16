#!/usr/bin/env bash
# Usage: LLVM_BIN=/path/to/llvm-19.1.7/bin bash rebuild.sh <empty output dir>
set -euo pipefail
src="$(cd "$(dirname "$0")" && pwd)"
out="${1:?need an output directory}"
llvm="${LLVM_BIN:?need LLVM 19.1.7 bin directory}"
case "$("$llvm/clang" --version | sed -n '1p')" in *'19.1.7'*) ;; *) echo "Expected Clang 19.1.7" >&2; exit 1;; esac
mkdir -p "$out"
cd "$out"
"$llvm/llvm-dlltool" -m i386 -k -d "$src/abi/kernel32.def" -l kernel32.lib
"$llvm/llvm-dlltool" -m i386 -k -d "$src/abi/msvcrt.def" -l msvcrt.lib
c=("$llvm/clang" --target=i686-pc-windows-msvc -march=i686 -mno-sse -Os -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -nostdinc "-I$src/abi")
"${c[@]}" -Dmain=sokoban_main -c "$src/src/main.c" -o main.obj
for file in src/map.c src/operation.c entry.c; do "${c[@]}" -c "$src/$file" -o "$(basename "$file" .c).obj"; done
"$llvm/lld-link" /machine:x86 /subsystem:console /entry:entry /nodefaultlib /fixed:no /dynamicbase /Brepro /out:sokoban.exe main.obj map.obj operation.obj entry.obj kernel32.lib msvcrt.lib
echo '786243df4265aec8040976b357828977af66a8975a5bb0ab85d8fdae25e1653b  sokoban.exe' | sha256sum -c
