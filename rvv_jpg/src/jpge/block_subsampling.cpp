#include <riscv_vector.h>

#include "jpge.h"

namespace rvv_jpge {
    volatile unsigned int zero = 0;
    void jpeg_compressor :: subsample_and_merge_H1V2(vuint8m2_t block1, vuint8m2_t block2, vuint8m2_t *result) {
        size_t y;
        size_t vl = 8;

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t first = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t first_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(first);
            
            indices = __riscv_vadd_vx_u8m2(indices, 8, vl);
            vuint8m2_t second = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            
            // I don't know how much we need this trunc, but in theory it reduces the number of registers.
            vuint8m1_t second_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(second);

            vuint16m2_t res = __riscv_vwaddu_vv_u16m2(first_8m1, second_8m1, vl);
            res = __riscv_vsrl_vx_u16m2(res, 1, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = y * 8;
            *result = __riscv_vslideup_vx_u8m2(*result, res_8m2, offset, offset + 8);
        }

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t first = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t first_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(first);
            
            indices = __riscv_vadd_vx_u8m2(indices, 8, vl);
            vuint8m2_t second = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            
            // I don't know how much we need this trunc, but in theory it reduces the number of registers.
            vuint8m1_t second_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(second);

            vuint16m2_t res = __riscv_vwaddu_vv_u16m2(first_8m1, second_8m1, vl);
            res = __riscv_vsrl_vx_u16m2(res, 1, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = (4 + y) * 8;
            *result = __riscv_vslideup_vx_u8m2(*result, res_8m2, offset, offset + 8);
        }
    }
}