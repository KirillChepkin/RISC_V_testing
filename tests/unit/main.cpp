#include <iostream>
#include <string>
#include "unit_tests.h"

int main(int argc, char** argv) {
    const std::string which = (argc > 1) ? argv[1] : "all";
    const bool run_color = (which == "all" || which == "color");
    const bool run_dct = (which == "all" || which == "dct");
    const bool run_quant = (which == "all" || which == "quant");
    const bool run_dct_regs = (which == "all" || which == "dct_regs");

    if (!run_color && !run_dct && !run_quant && !run_dct_regs) {
        std::cerr << "Usage: unit_tests [all|color|dct|quant|dct_regs]\n";
        return 2;
    }

    if (run_color) unit_tests::run_color_transform_tests();
    if (run_dct) unit_tests::run_forward_dct_tests();
    if (run_quant) unit_tests::run_quant_table_tests();
    if (run_dct_regs) unit_tests::run_register_only_dct_tests();

    return unit_tests::summary();
}