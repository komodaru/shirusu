# One-shot native Windows x86 terminal puzzle validation

Launcher only, for the pinned MIT Sokoban at
https://github.com/SitaraLiang/Sokoban/tree/03b8891db62cc95e217c3a982df1f8a5d694f563 .
The game sources, rules and map are unchanged, except the terminal definitions
in fixture/lib/base.h and the new adapter fixture/entry.c for a fixed
80x24 terminal, deterministic input, bounded display writes and decimal map
headers. The 86-byte input clears stage 1 and quits at stage 2; it is not a
save-file test. The game itself opens level.txt; moves.txt is the adapter.

The packaged fixture is the same PE already used by the Sake comparison.
Review all its source, or recreate every byte with LLVM 19.1.7:

    LLVM_BIN=/path/to/llvm-19.1.7/bin bash fixture/rebuild.sh /tmp/rebuilt-sokoban

The command independently checks the public PE SHA-256; the Windows run checks
it again before launching. Source inputs are MIT plus minimal declarations for
the imported OS ABI. The native job does not install a separate C toolchain.

Run the script only on native Windows with the existing built x86 CLI+agent.
It runs an unrecorded control, then the same fixture from a clean directory
with only CreateFileA/W, ReadFile, WriteFile and CloseHandle captured. It checks
unchanged exit and stdout, with byte-for-byte WriteFile reconstruction only
when the capture is globally ordered, intact and one complete write stream
matches the control. It associates reads with already observed open handles
and harvests their payload in execution order. A CreateFileW path identifies
level.txt directly; CreateFileA only exposes a pointer, so a single file
handle whose complete observed contents equal the known level fixture is a
separate, explicitly labeled identification by content. Missed/ambiguous
opens or reads are not inferred. Raw collector output, paths, PIDs, handles,
buffers and the trace are never printed or uploaded by this pilot. Only known
fixture names/hashes, aggregate counts, exit codes, loss/integrity indicators,
Windows build, and hashes or sizes of the captured test stdout/file are public.
