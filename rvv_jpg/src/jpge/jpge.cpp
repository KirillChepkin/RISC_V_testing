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
        vuint8m1_t* r_group,
        vuint8m1_t* g_group,
        vuint8m1_t* b_group
    ) {
        const size_t vl = __riscv_vsetvl_e8m1(32);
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
        vuint8m1_t r, g, b;
        load_RGB_group(pSrc, &r, &g, &b);
        convert_RGB_block_to_YCC(
            r, g, b,
            y_group, cb_group, cr_group
        );
    }
}