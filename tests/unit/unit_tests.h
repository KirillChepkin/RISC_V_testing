#ifndef UNIT_TESTS_H
#define UNIT_TESTS_H

#include <iostream>
#include <string>

namespace unit_tests {

inline int passed = 0;
inline int failed = 0;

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

void run_color_transform_tests();

void run_forward_dct_tests();

}

#endif