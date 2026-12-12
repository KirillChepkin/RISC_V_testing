#include <riscv_vector.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

static constexpr std::size_t N = 64;

static const uint32_t zig_zag_indices[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

vint32m8_t zig_zag_mem(
    vint32m1_t row0,
    vint32m1_t row1,
    vint32m1_t row2,
    vint32m1_t row3,
    vint32m1_t row4,
    vint32m1_t row5,
    vint32m1_t row6,
    vint32m1_t row7
) {
    size_t vl = 64;
    // vint32m8_t result =  __riscv_vset_v_i32m1_i32m8(row0, row1, row2, row3, row4, row5, row6, row7);
    vint32m8_t result = __riscv_vundefined_i32m8();
    result = __riscv_vset_v_i32m1_i32m8(result, 0, row0);
    result = __riscv_vset_v_i32m1_i32m8(result, 1, row1);
    result = __riscv_vset_v_i32m1_i32m8(result, 2, row2);
    result = __riscv_vset_v_i32m1_i32m8(result, 3, row3);
    result = __riscv_vset_v_i32m1_i32m8(result, 4, row4);
    result = __riscv_vset_v_i32m1_i32m8(result, 5, row5);
    result = __riscv_vset_v_i32m1_i32m8(result, 6, row6);
    result = __riscv_vset_v_i32m1_i32m8(result, 7, row7);
    vuint32m8_t indices = __riscv_vle32_v_u32m8(zig_zag_indices, vl);
    result = __riscv_vrgather_vv_i32m8(result, indices, vl);
    return result;
}

vint32m8_t quantize_block(
    vint32m8_t block,
    vint32m8_t constants
) {
    size_t vl = 64;
    return __riscv_vdiv_vv_i32m8(block, constants, vl);
}

int main() {
    using Block = std::array<int32_t, N>;

    // Generate predictable DCT coefficients and quantisation divisors.
    Block input{};
    Block divisors{};

    for (std::size_t i = 0; i < N; ++i) {
        input[i] = static_cast<int32_t>((i * 37 + 19) % 501) - 250;
        divisors[i] = static_cast<int32_t>(i % 15 + 1);
    }

    // Load eight rows into m1 registers.
    constexpr size_t row_vl = 8;

    const vint32m1_t r0 = __riscv_vle32_v_i32m1(input.data() +  0, row_vl);
    const vint32m1_t r1 = __riscv_vle32_v_i32m1(input.data() +  8, row_vl);
    const vint32m1_t r2 = __riscv_vle32_v_i32m1(input.data() + 16, row_vl);
    const vint32m1_t r3 = __riscv_vle32_v_i32m1(input.data() + 24, row_vl);
    const vint32m1_t r4 = __riscv_vle32_v_i32m1(input.data() + 32, row_vl);
    const vint32m1_t r5 = __riscv_vle32_v_i32m1(input.data() + 40, row_vl);
    const vint32m1_t r6 = __riscv_vle32_v_i32m1(input.data() + 48, row_vl);
    const vint32m1_t r7 = __riscv_vle32_v_i32m1(input.data() + 56, row_vl);

    const size_t vl = __riscv_vsetvl_e32m8(N);
    if (vl != N) {
        std::printf("ERROR: e32m8 cannot process 64 elements\n");
        return 1;
    }

    // Test zig-zag rearrangement.
    vint32m8_t zigzag = zig_zag_mem(r0, r1, r2, r3, r4, r5, r6, r7);

    Block actual_zigzag{};
    __riscv_vse32_v_i32m8(actual_zigzag.data(), zigzag, vl);

    Block expected_zigzag{};
    for (std::size_t i = 0; i < N; ++i) {
        expected_zigzag[i] = input[zig_zag_indices[i]];
    }

    bool zigzag_ok = true;

    for (std::size_t i = 0; i < N; ++i) {
        if (actual_zigzag[i] != expected_zigzag[i]) {
            std::printf(
                "Zigzag mismatch at %zu: expected %d, got %d\n",
                i, expected_zigzag[i], actual_zigzag[i]);
            zigzag_ok = false;
        }
    }

    // Test quantisation independently, using natural-order coefficients.
    const vint32m8_t input_vector =
        __riscv_vle32_v_i32m8(input.data(), vl);

    const vint32m8_t divisor_vector =
        __riscv_vle32_v_i32m8(divisors.data(), vl);

    const vint32m8_t quantized =
        quantize_block(input_vector, divisor_vector);

    Block actual_quantized{};
    __riscv_vse32_v_i32m8(actual_quantized.data(), quantized, vl);

    Block expected_quantized{};

    for (std::size_t i = 0; i < N; ++i) {
        expected_quantized[i] = input[i] / divisors[i];
    }

    bool quantization_ok = true;

    for (std::size_t i = 0; i < N; ++i) {
        if (actual_quantized[i] != expected_quantized[i]) {
            std::printf(
                "Quantization mismatch at %zu: expected %d, got %d\n",
                i, expected_quantized[i], actual_quantized[i]);
            quantization_ok = false;
        }
    }

    std::printf("\nZigzag:       %s\n", zigzag_ok ? "PASS" : "FAIL");
    std::printf("Quantization: %s\n", quantization_ok ? "PASS" : "FAIL");

    return zigzag_ok && quantization_ok ? 0 : 1;
}