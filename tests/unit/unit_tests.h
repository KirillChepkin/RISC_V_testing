#ifndef UNIT_TESTS_H
#define UNIT_TESTS_H

#include <iostream>
#include <string>

namespace unit_tests {

inline int passed = 0;
inline int failed = 0;
inline int skipped = 0;

inline void report(const std::string& name, bool ok, const std::string& details = "") {
    if (ok) {
        ++passed;
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failed;
        std::cout << "[FAIL] " << name << '\n';
        if (!details.empty()) std::cout << details;
    }
}

inline void skip(const std::string& name, const std::string& reason) {
    ++skipped;
    std::cout << "[SKIP] " << name << ": " << reason << '\n';
}

inline int summary() {
    std::cout << "\nTotal: " << (passed + failed)
              << ", passed: " << passed
              << ", failed: " << failed
              << ", skipped: " << skipped << '\n';
    return failed == 0 ? 0 : 1;
}

void run_color_transform_tests();

void run_forward_dct_tests();

void run_quant_table_tests();

void run_register_only_dct_tests();

void run_block_color_transform_tests();

void run_block_subsampling_tests();

}

#endif