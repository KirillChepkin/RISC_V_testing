#include "unit_tests.h"

int main() {
    unit_tests::run_block_color_transform_tests();
    return unit_tests::summary();
}
