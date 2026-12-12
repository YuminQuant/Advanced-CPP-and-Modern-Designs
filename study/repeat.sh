#!/bin/sh
# Run in a fresh copy of the extracted study. CSVs are replaced.
set -eu
src=$(cd "${1:?Specify the engine checkout}" && pwd)
test "$(git -C "$src" rev-parse HEAD)" = 5d012b7a21cc266cb0b4c63c71aeadc4953e22ed
cmake -S "$src" -B "$src/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11
cmake --build "$src/build" -j2
(cd convergence && python3 run.py "$src")
(cd path && sh run.sh "$src")
(cd variance && sh run.sh "$src")
for name in schemes stages; do
  (cd "$name"
   g++ -std=c++11 -O3 -DNDEBUG -I"$src/Final_Project_P4" "$name.cpp" "$src/build/libmc_pricing.a" -pthread -o study
   ./study > "$name.csv")
done
(cd schemes && python3 fit.py)
(cd stages && python3 summary.py)
(cd perf && python3 run.py "$src" && python3 memory.py "$src")
python3 figures.py
