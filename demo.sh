cmake --build --preset riscv -j
ctest --test-dir build/riscv
sh tests/performance/run_perf_tests.sh