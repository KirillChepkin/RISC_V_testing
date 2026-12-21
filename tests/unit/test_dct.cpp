
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <random>

#include <riscv_vector.h>

#include "jpge_internal_modules.h"
#include "jpge_register_only_forward_dct.h"

// Обычная RVV-реализация DCT.
namespace rvv_jpge {
    void DCT2D(int32_t* p);
}

constexpr int BLOCK_SIZE = 64;
constexpr int NUM_BLOCKS = 1000;

using Block = std::array<int32_t, BLOCK_SIZE>;

struct TestResult {
    int mismatches = 0;
    int64_t max_diff = 0;
};

TestResult compare_blocks(
    const Block& expected,
    const Block& actual,
    const char* implementation
) {
    TestResult result;

    for (int i = 0; i < BLOCK_SIZE; ++i) {
        const int64_t diff =
            std::abs(static_cast<int64_t>(expected[i]) - actual[i]);

        if (diff != 0) {
            ++result.mismatches;
            result.max_diff = std::max(result.max_diff, diff);

            if (result.mismatches <= 5) {
                std::cout << implementation
                          << ": coefficient [" << i / 8
                          << "][" << i % 8 << "]"
                          << ", expected = " << expected[i]
                          << ", actual = " << actual[i]
                          << '\n';
            }
        }
    }

    return result;
}

void run_register_only_dct(const Block& input, Block& output) {
    vint32m1_t s0 = __riscv_vle32_v_i32m1(input.data() + 0, 8);
    vint32m1_t s1 = __riscv_vle32_v_i32m1(input.data() + 8, 8);
    vint32m1_t s2 = __riscv_vle32_v_i32m1(input.data() + 16, 8);
    vint32m1_t s3 = __riscv_vle32_v_i32m1(input.data() + 24, 8);
    vint32m1_t s4 = __riscv_vle32_v_i32m1(input.data() + 32, 8);
    vint32m1_t s5 = __riscv_vle32_v_i32m1(input.data() + 40, 8);
    vint32m1_t s6 = __riscv_vle32_v_i32m1(input.data() + 48, 8);
    vint32m1_t s7 = __riscv_vle32_v_i32m1(input.data() + 56, 8);

    rvv_jpge::DCT2D(s0, s1, s2, s3, s4, s5, s6, s7);

    __riscv_vse32_v_i32m1(output.data() + 0, s0, 8);
    __riscv_vse32_v_i32m1(output.data() + 8, s1, 8);
    __riscv_vse32_v_i32m1(output.data() + 16, s2, 8);
    __riscv_vse32_v_i32m1(output.data() + 24, s3, 8);
    __riscv_vse32_v_i32m1(output.data() + 32, s4, 8);
    __riscv_vse32_v_i32m1(output.data() + 40, s5, 8);
    __riscv_vse32_v_i32m1(output.data() + 48, s6, 8);
    __riscv_vse32_v_i32m1(output.data() + 56, s7, 8);
}

int main() {
    std::mt19937 rng(42);
    std::uniform_int_distribution<int32_t> dist(-128, 127);

    TestResult old_result;
    TestResult register_result;

    for (int test = 0; test < NUM_BLOCKS; ++test) {
        Block input;
        Block scalar;
        Block vector;
        Block register_only;

        for (int i = 0; i < BLOCK_SIZE; ++i) {
            input[i] = dist(rng);
        }

        scalar = input;
        vector = input;

        // Scalar reference.
        jpge::DCT2D(scalar.data());

        // Обычная RVV-реализация.
        rvv_jpge::DCT2D(vector.data());

        // Register-only реализация.
        run_register_only_dct(input, register_only);

        if (test == 0) {
            std::cout << "First block:\n";
        }

        const TestResult old_block =
            compare_blocks(scalar, vector, "Vector DCT");

        const TestResult register_block =
            compare_blocks(scalar, register_only, "Register-only DCT");

        old_result.mismatches += old_block.mismatches;
        old_result.max_diff =
            std::max(old_result.max_diff, old_block.max_diff);

        register_result.mismatches += register_block.mismatches;
        register_result.max_diff =
            std::max(register_result.max_diff, register_block.max_diff);
    }

    std::cout << "\n===== DCT TEST RESULTS =====\n";
    std::cout << "Blocks tested: " << NUM_BLOCKS << '\n';

    std::cout << "\nVector DCT:\n";
    std::cout << "Mismatches: " << old_result.mismatches << '\n';
    std::cout << "Max difference: " << old_result.max_diff << '\n';

    std::cout << "\nRegister-only DCT:\n";
    std::cout << "Mismatches: " << register_result.mismatches << '\n';
    std::cout << "Max difference: " << register_result.max_diff << '\n';

    if (old_result.mismatches == 0 &&
        register_result.mismatches == 0) {
        std::cout << "\nPASS: all DCT implementations match.\n";
        return 0;
    }

    std::cout << "\nFAIL: DCT implementations differ.\n";
    return 1;
}
