cmake --build --preset riscv -j
ctest --test-dir build/riscv -R '^(?!.*vwaddu).*$|^(?!.*ct_dct).*$'
sh tests/performance/run_perf_tests.sh