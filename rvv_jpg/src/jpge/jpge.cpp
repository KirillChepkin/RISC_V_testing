#include <riscv_vector.h>
#include "jpge.h"

namespace rvv_jpge {
    void jpeg_encoder::compute_quant_table(int32_t *pDst, int32_t *pSrc, int32_t quality) {
        int32_t q;
        if (quality < 50) {
            q = 5000 / quality;
        }
        else {
            q = 200 - quality * 2;
        }
        int32_t n = 64;
        while (n > 0) {
            int32_t vl = __riscv_vsetvl_e32m8(n);
            vint32m8_t vector = __riscv_vle32_v_i32m8(pSrc, vl);
            vector = __riscv_vmul_vx_i32m8(vector, q, vl);
            vector = __riscv_vadd_vx_i32m8(vector, 50, vl);
            vector = __riscv_vdiv_vx_i32m8(vector, 100, vl);
            vector = __riscv_vmax_vx_i32m8(vector, 1, vl);
            vector = __riscv_vmin_vx_i32m8(vector, 255, vl);
            __riscv_vse32_v_i32m8(pDst, vector, vl);
            n -= vl;
            pSrc += vl;
            pDst += vl;
        }
    }
    void jpeg_encoder::load_RGB_group(
        const uint8* pSrc,
        size_t vl,
        vuint8m1_t* r_group,
        vuint8m1_t* g_group,
        vuint8m1_t* b_group
    ) {
        *r_group = __riscv_vlse8_v_u8m1(pSrc,     3, vl);
        *g_group = __riscv_vlse8_v_u8m1(pSrc + 1, 3, vl);
        *b_group = __riscv_vlse8_v_u8m1(pSrc + 2, 3, vl);
    }
    void jpeg_encoder::load_and_convert_RGB_group(
        const uint8* pSrc,
        vuint8m1_t* y_group,
        vuint8m1_t* cb_group,
        vuint8m1_t* cr_group
    ) {
        const size_t vl = __riscv_vsetvl_e8m1(32);
        vuint8m1_t r, g, b;
        load_RGB_group(pSrc, vl, &r, &g, &b);
        convert_RGB_block_to_YCC(
            r, g, b,
            y_group, cb_group, cr_group
        );
    }

    void jpeg_encoder::insert_chroma_pair(
        vuint8m1_t chroma,
        size_t pair_index,
        vuint8m2_t* block_left,
        vuint8m2_t* block_right
    ) {
        // Номер пары внутри соответствующего блока: 0, 1, 2 или 3.
        const size_t local_pair = pair_index % 4;

        // Смещение первой из двух строк в блоке 8x8.
        const size_t offset = local_pair * 16;

        // Извлекаем четыре фрагмента по 8 элементов.
        vuint8m1_t left_row0 =
            __riscv_vslidedown_vx_u8m1(chroma, 0, 8);

        vuint8m1_t right_row0 =
            __riscv_vslidedown_vx_u8m1(chroma, 8, 8);

        vuint8m1_t left_row1 =
            __riscv_vslidedown_vx_u8m1(chroma, 16, 8);

        vuint8m1_t right_row1 =
            __riscv_vslidedown_vx_u8m1(chroma, 24, 8);

        // Расширяем LMUL: m1 -> m2.
        vuint8m2_t left0_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(left_row0);

        vuint8m2_t right0_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(right_row0);

        vuint8m2_t left1_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(left_row1);

        vuint8m2_t right1_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(right_row1);

        // Записываем первую строку пары.
        *block_left = __riscv_vslideup_vx_u8m2(
            *block_left,
            left0_m2,
            offset,
            offset + 8
        );

        *block_right = __riscv_vslideup_vx_u8m2(
            *block_right,
            right0_m2,
            offset,
            offset + 8
        );

        // Записываем вторую строку пары.
        *block_left = __riscv_vslideup_vx_u8m2(
            *block_left,
            left1_m2,
            offset + 8,
            offset + 16
        );

        *block_right = __riscv_vslideup_vx_u8m2(
            *block_right,
            right1_m2,
            offset + 8,
            offset + 16
        );
    }

    void jpeg_encoder::process_mcu_row_pair(
        const uint8* row0,
        const uint8* row1,
        size_t pair_index,
        vuint8m2_t* cb_left,
        vuint8m2_t* cb_right,
        vuint8m2_t* cr_left,
        vuint8m2_t* cr_right
    ) {
        // Загружаем по 16 пикселей из каждой строки.
        const size_t row_vl = __riscv_vsetvl_e8m1(16);

        // RGB первой строки.
        vuint8m1_t r0, g0, b0;

        // RGB второй строки.
        vuint8m1_t r1, g1, b1;

        load_RGB_group(row0, row_vl, &r0, &g0, &b0);
        load_RGB_group(row1, row_vl, &r1, &g1, &b1);

        // Создаём векторы для объединённых 32 пикселей.
        const size_t mcu_vl = __riscv_vsetvl_e8m1(32);

        vuint8m1_t r = r0;
        vuint8m1_t g = g0;
        vuint8m1_t b = b0;

        // Первые 16 элементов — первая строка.
        // Следующие 16 элементов — вторая строка.
        r = __riscv_vslideup_vx_u8m1(r, r1, 16, mcu_vl);
        g = __riscv_vslideup_vx_u8m1(g, g1, 16, mcu_vl);
        b = __riscv_vslideup_vx_u8m1(b, b1, 16, mcu_vl);

        // Преобразуем все 32 пикселя RGB -> YCbCr.
        vuint8m1_t y, cb, cr;

        convert_RGB_block_to_YCC(
            r, g, b,
            &y, &cb, &cr
        );

        // Записываем полученные Cb и Cr в накопительные блоки.
        insert_chroma_pair(cb, pair_index, cb_left, cb_right);
        insert_chroma_pair(cr, pair_index, cr_left, cr_right);
    }

    void jpeg_encoder::process_mcu(
        const uint8* mcu_src,
        size_t src_stride,
        vuint8m2_t* cb_result,
        vuint8m2_t* cr_result
    ) {
        // Создаём четыре блока для Cb.
        vuint8m2_t cb1 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb2 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb3 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb4 = __riscv_vmv_v_x_u8m2(0, 64);

        // Создаём четыре блока для Cr.
        vuint8m2_t cr1 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr2 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr3 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr4 = __riscv_vmv_v_x_u8m2(0, 64);

        // Обрабатываем восемь пар строк MCU.
        for (size_t pair_index = 0; pair_index < 8; ++pair_index) {

            // Адреса двух строк текущей пары.
            const uint8* row0 =
                mcu_src + (pair_index * 2) * src_stride;

            const uint8* row1 =
                mcu_src + (pair_index * 2 + 1) * src_stride;

            if (pair_index < 4) {
                // Верхняя половина MCU.
                process_mcu_row_pair(
                    row0, row1, pair_index,
                    &cb1, &cb2,
                    &cr1, &cr2
                );
            }
            else {
                // Нижняя половина MCU.
                process_mcu_row_pair(
                    row0, row1, pair_index,
                    &cb3, &cb4,
                    &cr3, &cr4
                );
            }
        }

        // Объединяем четыре блока Cb в один блок 8x8.
        jpeg_compressor compressor;

        compressor.subsample_and_merge_H2V2(
            cb1, cb2, cb3, cb4,
            cb_result
        );

        // Объединяем четыре блока Cr в один блок 8x8.
        compressor.subsample_and_merge_H2V2(
            cr1, cr2, cr3, cr4,
            cr_result
        );
    }
}