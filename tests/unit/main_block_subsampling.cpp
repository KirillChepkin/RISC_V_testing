#include "unit_tests.h"

int main() {
    unit_tests::run_block_subsampling_tests();
    return unit_tests::summary();
}
