#include <cassert>
#include <array>
#include <cstdint>
#include <iostream>
#include <riscv_vector.h>
#include "jpge.h"

void test_H1V2() {
    std::array<uint8_t, 64> input1{};
    std::array<uint8_t, 64> input2{};
    std::array<uint8_t, 64> expected{};
    std::array<uint8_t, 64> actual{};

    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input1[y * 8 + x] = y * 20 + x;
            input2[y * 8 + x] = 150 + y * 10 + x;
        }
    }

    for (size_t y = 0; y < 4; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            expected[y * 8 + x] =
                (input1[2 * y * 8 + x] +
                 input1[(2 * y + 1) * 8 + x]) / 2;

            expected[(y + 4) * 8 + x] =
                (input2[2 * y * 8 + x] +
                 input2[(2 * y + 1) * 8 + x]) / 2;
        }
    }

    vuint8m2_t block1 = __riscv_vle8_v_u8m2(input1.data(), 64);
    vuint8m2_t block2 = __riscv_vle8_v_u8m2(input2.data(), 64);

    vuint8m2_t result;

    rvv_jpge::jpeg_compressor compressor;
    compressor.subsample_and_merge_H1V2(block1, block2, &result);

    __riscv_vse8_v_u8m2(actual.data(), result, 64);

    for (size_t i = 0; i < 64; ++i) {
        if (actual[i] != expected[i]) {
            std::cerr << "Mismatch at index " << i
                      << ": expected " << static_cast<int>(expected[i])
                      << ", got " << static_cast<int>(actual[i])
                      << '\n';
            assert(false);
        }
    }

    std::cout << "H1V2 test passed\n";
}

void test_H2V1() {
    std::array<uint8_t, 64> input1{};
    std::array<uint8_t, 64> input2{};
    std::array<uint8_t, 64> expected{};
    std::array<uint8_t, 64> actual{};

    // Разные значения для каждого блока.
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input1[y * 8 + x] = y * 20 + x;
            input2[y * 8 + x] = 150 + y * 10 + x;
        }
    }

    // Граничные значения для проверки максимальной суммы.
    // Максимальное среднее двух пикселей должно быть 255.
    input2[0] = 255;
    input2[1] = 255;

    // Формируем ожидаемый результат.
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 4; ++x) {
            // Первые четыре столбца — block1.
            expected[y * 8 + x] =
                (static_cast<uint16_t>(input1[y * 8 + 2 * x]) +
                 input1[y * 8 + 2 * x + 1]) / 2;

            // Последние четыре столбца — block2.
            expected[y * 8 + x + 4] =
                (static_cast<uint16_t>(input2[y * 8 + 2 * x]) +
                 input2[y * 8 + 2 * x + 1]) / 2;
        }
    }

    // Загружаем блоки в RVV-регистры.
    vuint8m2_t block1 =
        __riscv_vle8_v_u8m2(input1.data(), 64);

    vuint8m2_t block2 =
        __riscv_vle8_v_u8m2(input2.data(), 64);

    vuint8m2_t result;

    rvv_jpge::jpeg_compressor compressor;

    compressor.subsample_and_merge_H2V1(
        block1, block2, &result
    );

    // Сохраняем результат.
    __riscv_vse8_v_u8m2(actual.data(), result, 64);

    // Сравниваем.
    for (size_t i = 0; i < 64; ++i) {
        if (actual[i] != expected[i]) {
            std::cerr
                << "H2V1 FAILED at index " << i
                << ": expected " << static_cast<int>(expected[i])
                << ", got " << static_cast<int>(actual[i])
                << '\n';

            std::exit(EXIT_FAILURE);
        }
    }

    std::cout << "H2V1 PASSED\n";
}

void test_H2V2() {
    std::array<uint8_t, 64> input1{};
    std::array<uint8_t, 64> input2{};
    std::array<uint8_t, 64> input3{};
    std::array<uint8_t, 64> input4{};

    std::array<uint8_t, 64> expected{};
    std::array<uint8_t, 64> actual{};

    // Разные значения для каждого блока.
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) {
            input1[y * 8 + x] = 10 + y * 8 + x;
            input2[y * 8 + x] = 60 + y * 8 + x;
            input3[y * 8 + x] = 120 + y * 8 + x;
            input4[y * 8 + x] = 180 + y * 8 + x;
        }
    }

    // Граничный тест: максимальные значения.
    input4.fill(255);

    // Формируем ожидаемый результат.
    for (size_t y = 0; y < 4; ++y) {
        for (size_t x = 0; x < 4; ++x) {
            expected[y * 8 + x] =
                (input1[(2 * y) * 8 + 2 * x] +
                 input1[(2 * y) * 8 + 2 * x + 1] +
                 input1[(2 * y + 1) * 8 + 2 * x] +
                 input1[(2 * y + 1) * 8 + 2 * x + 1]) / 4;

            expected[y * 8 + x + 4] =
                (input2[(2 * y) * 8 + 2 * x] +
                 input2[(2 * y) * 8 + 2 * x + 1] +
                 input2[(2 * y + 1) * 8 + 2 * x] +
                 input2[(2 * y + 1) * 8 + 2 * x + 1]) / 4;

            expected[(y + 4) * 8 + x] =
                (input3[(2 * y) * 8 + 2 * x] +
                 input3[(2 * y) * 8 + 2 * x + 1] +
                 input3[(2 * y + 1) * 8 + 2 * x] +
                 input3[(2 * y + 1) * 8 + 2 * x + 1]) / 4;

            expected[(y + 4) * 8 + x + 4] =
                (input4[(2 * y) * 8 + 2 * x] +
                 input4[(2 * y) * 8 + 2 * x + 1] +
                 input4[(2 * y + 1) * 8 + 2 * x] +
                 input4[(2 * y + 1) * 8 + 2 * x + 1]) / 4;
        }
    }

    // Загружаем блоки в RVV-регистры.
    vuint8m2_t block1 =
        __riscv_vle8_v_u8m2(input1.data(), 64);

    vuint8m2_t block2 =
        __riscv_vle8_v_u8m2(input2.data(), 64);

    vuint8m2_t block3 =
        __riscv_vle8_v_u8m2(input3.data(), 64);

    vuint8m2_t block4 =
        __riscv_vle8_v_u8m2(input4.data(), 64);

    vuint8m2_t result;

    rvv_jpge::jpeg_compressor compressor;

    compressor.subsample_and_merge_H2V2(
        block1, block2, block3, block4, &result
    );

    // Сохраняем результат.
    __riscv_vse8_v_u8m2(actual.data(), result, 64);

    // Сравниваем.
    for (size_t i = 0; i < 64; ++i) {
        if (actual[i] != expected[i]) {
            std::cerr
                << "H2V2 FAILED at index " << i
                << ": expected " << static_cast<int>(expected[i])
                << ", got " << static_cast<int>(actual[i])
                << '\n';

            std::exit(EXIT_FAILURE);
        }
    }

    std::cout << "H2V2 PASSED\n";
}

int main() {
    test_H1V2();
    test_H2V1();
    test_H2V2();
    return 0;
}