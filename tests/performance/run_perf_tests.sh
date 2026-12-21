cd ../..
cmake --build --preset riscv -j
echo "performance test results:"
ctest --test-dir build/riscv -R 'ct_dct|vwaddu' -V | grep -E 'cycles:u|Start'