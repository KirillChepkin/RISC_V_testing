cmake --build --preset riscv -j
ctest --test-dir build/riscv
sh run_perf_tests.sh