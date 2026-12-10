#include <iostream>
#include <string>
#include "unit_tests.h"


int main(int argc, char** argv) {
    const std::string which = (argc > 1) ? argv[1] : "all";
    const bool run_color = (which == "all" || which == "color");
    const bool run_dct = (which == "all" || which == "dct");

    if (!run_color && !run_dct) {
        std::cerr << "Usage: unit_tests [all|color|dct]\n";
        return 2;
    }

    if (run_color) unit_tests::run_color_transform_tests();
    if (run_dct) unit_tests::run_forward_dct_tests();

    std::cout << "\nTotal: " << (unit_tests::passed + unit_tests::failed)
              << ", passed: " << unit_tests::passed
              << ", failed: " << unit_tests::failed << '\n';
    return unit_tests::failed == 0 ? 0 : 1;
}