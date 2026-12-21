#include <riscv_vector.h>
#include <cstdint>
#include <cstdio>

int main() {
    constexpr size_t N = 16;

    // Две строки по 16 RGB-пикселей.
    uint8_t row0[N * 3];
    uint8_t row1[N * 3];

    // Заполняем разными значениями, чтобы строки было легко различить.
    for (size_t i = 0; i < N; ++i) {
        row0[i * 3]     = 10 + i;
        row0[i * 3 + 1] = 40 + i;
        row0[i * 3 + 2] = 70 + i;

        row1[i * 3]     = 110 + i;
        row1[i * 3 + 1] = 140 + i;
        row1[i * 3 + 2] = 170 + i;
    }

    const size_t row_vl = __riscv_vsetvl_e8m1(16);

    // Загружаем RGB первой строки.
    vuint8m1_t r0 = __riscv_vlse8_v_u8m1(row0, 3, row_vl);
    vuint8m1_t g0 = __riscv_vlse8_v_u8m1(row0 + 1, 3, row_vl);
    vuint8m1_t b0 = __riscv_vlse8_v_u8m1(row0 + 2, 3, row_vl);

    // Загружаем RGB второй строки.
    vuint8m1_t r1 = __riscv_vlse8_v_u8m1(row1, 3, row_vl);
    vuint8m1_t g1 = __riscv_vlse8_v_u8m1(row1 + 1, 3, row_vl);
    vuint8m1_t b1 = __riscv_vlse8_v_u8m1(row1 + 2, 3, row_vl);

    const size_t mcu_vl = __riscv_vsetvl_e8m1(32);

    // Объединяем строки.
    vuint8m1_t r = r0;
    vuint8m1_t g = g0;
    vuint8m1_t b = b0;

    r = __riscv_vslideup_vx_u8m1(r, r1, 16, mcu_vl);
    g = __riscv_vslideup_vx_u8m1(g, g1, 16, mcu_vl);
    b = __riscv_vslideup_vx_u8m1(b, b1, 16, mcu_vl);

    // Выгружаем результаты только для проверки.
    uint8_t result_r[32];
    uint8_t result_g[32];
    uint8_t result_b[32];

    __riscv_vse8_v_u8m1(result_r, r, mcu_vl);
    __riscv_vse8_v_u8m1(result_g, g, mcu_vl);
    __riscv_vse8_v_u8m1(result_b, b, mcu_vl);

    // Проверяем все 32 пикселя.
    for (size_t i = 0; i < 32; ++i) {
        size_t source_i = i % 16;
        const uint8_t* source = (i < 16) ? row0 : row1;

        if (result_r[i] != source[source_i * 3] ||
            result_g[i] != source[source_i * 3 + 1] ||
            result_b[i] != source[source_i * 3 + 2]) {
            std::printf("ERROR at element %zu\n", i);
            return 1;
        }
    }

    std::printf("OK: all 32 pixels merged correctly\n");
    return 0;
}