#include <riscv_vector.h>
#include "jpge.h"
#include "jpge_register_only_forward_dct.h"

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

    void jpeg_encoder::insert_component_pair(
        vuint8m1_t component,
        size_t pair_index,
        vuint8m2_t* block_left,
        vuint8m2_t* block_right
    ) {
        const size_t local_pair = pair_index % 4;
        const size_t offset = local_pair * 16;

        vuint8m1_t left_row0 =
            __riscv_vslidedown_vx_u8m1(component, 0, 8);

        vuint8m1_t right_row0 =
            __riscv_vslidedown_vx_u8m1(component, 8, 8);

        vuint8m1_t left_row1 =
            __riscv_vslidedown_vx_u8m1(component, 16, 8);

        vuint8m1_t right_row1 =
            __riscv_vslidedown_vx_u8m1(component, 24, 8);

        vuint8m2_t left0_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(left_row0);

        vuint8m2_t right0_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(right_row0);

        vuint8m2_t left1_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(left_row1);

        vuint8m2_t right1_m2 =
            __riscv_vlmul_ext_v_u8m1_u8m2(right_row1);

        *block_left = __riscv_vslideup_vx_u8m2(
            *block_left, left0_m2, offset, offset + 8
        );

        *block_right = __riscv_vslideup_vx_u8m2(
            *block_right, right0_m2, offset, offset + 8
        );

        *block_left = __riscv_vslideup_vx_u8m2(
            *block_left, left1_m2, offset + 8, offset + 16
        );

        *block_right = __riscv_vslideup_vx_u8m2(
            *block_right, right1_m2, offset + 8, offset + 16
        );
    }

    void jpeg_encoder::process_mcu_row_pair(
        const uint8* row0,
        const uint8* row1,
        size_t pair_index,
        vuint8m2_t* y_left,
        vuint8m2_t* y_right,
        vuint8m2_t* cb_left,
        vuint8m2_t* cb_right,
        vuint8m2_t* cr_left,
        vuint8m2_t* cr_right
    ) {
        const size_t row_vl = __riscv_vsetvl_e8m1(16);

        vuint8m1_t r0, g0, b0;
        vuint8m1_t r1, g1, b1;

        load_RGB_group(row0, row_vl, &r0, &g0, &b0);
        load_RGB_group(row1, row_vl, &r1, &g1, &b1);

        const size_t mcu_vl = __riscv_vsetvl_e8m1(32);

        vuint8m1_t r = r0;
        vuint8m1_t g = g0;
        vuint8m1_t b = b0;

        r = __riscv_vslideup_vx_u8m1(r, r1, 16, mcu_vl);
        g = __riscv_vslideup_vx_u8m1(g, g1, 16, mcu_vl);
        b = __riscv_vslideup_vx_u8m1(b, b1, 16, mcu_vl);

        vuint8m1_t y, cb, cr;

        convert_RGB_block_to_YCC(
            r, g, b,
            &y, &cb, &cr
        );

        // Y — без подвыборки, сохраняем все пиксели.
        insert_component_pair(y, pair_index, y_left, y_right);

        // Cb и Cr пока только накапливаем.
        insert_component_pair(cb, pair_index, cb_left, cb_right);
        insert_component_pair(cr, pair_index, cr_left, cr_right);
    }
    void jpeg_encoder::process_mcu_blocks(
        const uint8* mcu_src,
        size_t src_stride,
        vuint8m2_t* y1_result,
        vuint8m2_t* y2_result,
        vuint8m2_t* y3_result,
        vuint8m2_t* y4_result,
        vuint8m2_t* cb_result,
        vuint8m2_t* cr_result
    ) {
        // Четыре блока Y.
        vuint8m2_t y1 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t y2 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t y3 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t y4 = __riscv_vmv_v_x_u8m2(0, 64);

        // Четыре промежуточных блока Cb.
        vuint8m2_t cb1 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb2 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb3 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cb4 = __riscv_vmv_v_x_u8m2(0, 64);

        // Четыре промежуточных блока Cr.
        vuint8m2_t cr1 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr2 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr3 = __riscv_vmv_v_x_u8m2(0, 64);
        vuint8m2_t cr4 = __riscv_vmv_v_x_u8m2(0, 64);

        for (size_t pair_index = 0; pair_index < 8; ++pair_index) {
            const uint8* row0 =
                mcu_src + (pair_index * 2) * src_stride;

            const uint8* row1 =
                mcu_src + (pair_index * 2 + 1) * src_stride;

            if (pair_index < 4) {
                process_mcu_row_pair(
                    row0, row1, pair_index,
                    &y1, &y2,
                    &cb1, &cb2,
                    &cr1, &cr2
                );
            }
            else {
                process_mcu_row_pair(
                    row0, row1, pair_index,
                    &y3, &y4,
                    &cb3, &cb4,
                    &cr3, &cr4
                );
            }
        }

        // Возвращаем четыре Y-блока отдельно.
        *y1_result = y1;
        *y2_result = y2;
        *y3_result = y3;
        *y4_result = y4;

        jpeg_compressor compressor;

        // Подвыборка и объединение Cb.
        compressor.subsample_and_merge_H2V2(
            cb1, cb2, cb3, cb4,
            cb_result
        );

        // Подвыборка и объединение Cr.
        compressor.subsample_and_merge_H2V2(
            cr1, cr2, cr3, cr4,
            cr_result
        );
    }
    void jpeg_encoder::transform_block(
        vuint8m2_t block,
        int32* result
    ) {
        // Сохраняем 64 исходных пикселя.
        alignas(32) uint8 pixels[64];
        __riscv_vse8_v_u8m2(pixels, block, 64);

        // Центрируем значения: [0, 255] -> [-128, 127].
        alignas(32) int32 centered[64];

        for (size_t i = 0; i < 64; ++i) {
            centered[i] = static_cast<int32>(pixels[i]) - 128;
        }

        // Загружаем восемь строк матрицы в RVV-регистры.
        const size_t vl = __riscv_vsetvl_e32m1(8);

        vint32m1_t s0 = __riscv_vle32_v_i32m1(centered +  0, vl);
        vint32m1_t s1 = __riscv_vle32_v_i32m1(centered +  8, vl);
        vint32m1_t s2 = __riscv_vle32_v_i32m1(centered + 16, vl);
        vint32m1_t s3 = __riscv_vle32_v_i32m1(centered + 24, vl);
        vint32m1_t s4 = __riscv_vle32_v_i32m1(centered + 32, vl);
        vint32m1_t s5 = __riscv_vle32_v_i32m1(centered + 40, vl);
        vint32m1_t s6 = __riscv_vle32_v_i32m1(centered + 48, vl);
        vint32m1_t s7 = __riscv_vle32_v_i32m1(centered + 56, vl);

        // Выполняем двумерное DCT.
        DCT2D(s0, s1, s2, s3, s4, s5, s6, s7);

        // Временно сохраняем результат для проверки.
        __riscv_vse32_v_i32m1(result +  0, s0, vl);
        __riscv_vse32_v_i32m1(result +  8, s1, vl);
        __riscv_vse32_v_i32m1(result + 16, s2, vl);
        __riscv_vse32_v_i32m1(result + 24, s3, vl);
        __riscv_vse32_v_i32m1(result + 32, s4, vl);
        __riscv_vse32_v_i32m1(result + 40, s5, vl);
        __riscv_vse32_v_i32m1(result + 48, s6, vl);
        __riscv_vse32_v_i32m1(result + 56, s7, vl);
    }
    void jpeg_encoder::process_mcu(
        const uint8* mcu_src,
        size_t src_stride,
        int32* y1_result,
        int32* y2_result,
        int32* y3_result,
        int32* y4_result,
        int32* cb_result,
        int32* cr_result
    ) {
        // Получаем шесть исходных блоков после RGB -> YCbCr и H2V2 subsampling.
        vuint8m2_t y1, y2, y3, y4, cb, cr;

        process_mcu_blocks(
            mcu_src,
            src_stride,
            &y1, &y2, &y3, &y4,
            &cb, &cr
        );

        // Последовательно выполняем DCT для каждого блока.
        transform_block(y1, y1_result);
        transform_block(y2, y2_result);
        transform_block(y3, y3_result);
        transform_block(y4, y4_result);
        transform_block(cb, cb_result);
        transform_block(cr, cr_result);
    }
}