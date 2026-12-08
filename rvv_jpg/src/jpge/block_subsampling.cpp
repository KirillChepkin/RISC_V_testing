#include <cstddef>
#include <riscv_vector.h>

#include "jpge.h"

namespace rvv_jpge {
    volatile unsigned int zero = 0;
    void jpeg_compressor :: subsample_and_merge_H1V2(vuint8m2_t block1, vuint8m2_t block2, vuint8m2_t *result) {
        size_t y;
        size_t vl = 8;
        vuint8m2_t output = __riscv_vmv_v_x_u8m2(0, 64);

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t up_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up);
            
            indices = __riscv_vadd_vx_u8m2(indices, 8, vl);
            vuint8m2_t down = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            
            // I don't know how much we need this trunc, but in theory it reduces the number of registers.
            vuint8m1_t down_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down);

            vuint16m2_t res = __riscv_vwaddu_vv_u16m2(up_8m1, down_8m1, vl);
            res = __riscv_vsrl_vx_u16m2(res, 1, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = y * 8;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 8);
        }

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t up_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up);
            
            indices = __riscv_vadd_vx_u8m2(indices, 8, vl);
            vuint8m2_t down = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            
            vuint8m1_t down_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down);

            vuint16m2_t res = __riscv_vwaddu_vv_u16m2(up_8m1, down_8m1, vl);
            res = __riscv_vsrl_vx_u16m2(res, 1, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = (4 + y) * 8;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 8);
        }

        *result = output;
    }

    vuint8m2_t subsamble_block(vuint8m2_t block, size_t y, size_t vl) {
        vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
        indices = __riscv_vmul_vx_u8m2(indices, 2, vl);
        indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
        
        vuint8m2_t up_left = __riscv_vrgather_vv_u8m2(block, indices, vl);
        vuint8m1_t up_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_left);
        
        indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
        vuint8m2_t up_right = __riscv_vrgather_vv_u8m2(block, indices, vl);
        vuint8m1_t up_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_right);
        
        indices = __riscv_vadd_vx_u8m2(indices, 7, vl);
        vuint8m2_t down_left = __riscv_vrgather_vv_u8m2(block, indices, vl);
        vuint8m1_t down_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_left);
        
        indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
        vuint8m2_t down_right = __riscv_vrgather_vv_u8m2(block, indices, vl);
        vuint8m1_t down_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_right);

        vuint16m2_t up = __riscv_vwaddu_vv_u16m2(up_left_8m1, up_right_8m1, vl);
        vuint16m2_t down = __riscv_vwaddu_vv_u16m2(down_left_8m1, down_right_8m1, vl);

        vuint16m2_t res = __riscv_vadd_vv_u16m2(up, down, vl);
        res = __riscv_vsrl_vx_u16m2(res, 2, vl);
        
        vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
        return __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
    }

    void jpeg_compressor::subsample_and_merge_H2V2(vuint8m2_t block1, vuint8m2_t block2, vuint8m2_t block3, vuint8m2_t block4, vuint8m2_t* result) {
        size_t y;
        size_t vl = 4;
        vuint8m2_t output = __riscv_vmv_v_x_u8m2(0, 64);

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vmul_vx_u8m2(indices, 2, vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up_left = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t up_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t up_right = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t up_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_right);
            
            indices = __riscv_vadd_vx_u8m2(indices, 7, vl);
            vuint8m2_t down_left = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t down_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t down_right = __riscv_vrgather_vv_u8m2(block1, indices, vl);
            vuint8m1_t down_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_right);

            vuint16m2_t up = __riscv_vwaddu_vv_u16m2(up_left_8m1, up_right_8m1, vl);
            vuint16m2_t down = __riscv_vwaddu_vv_u16m2(down_left_8m1, down_right_8m1, vl);

            vuint16m2_t res = __riscv_vadd_vv_u16m2(up, down, vl);
            res = __riscv_vsrl_vx_u16m2(res, 2, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = y * 8;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 4);
        }

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vmul_vx_u8m2(indices, 2, vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up_left = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t up_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t up_right = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t up_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_right);
            
            indices = __riscv_vadd_vx_u8m2(indices, 7, vl);
            vuint8m2_t down_left = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t down_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t down_right = __riscv_vrgather_vv_u8m2(block2, indices, vl);
            vuint8m1_t down_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_right);

            vuint16m2_t up = __riscv_vwaddu_vv_u16m2(up_left_8m1, up_right_8m1, vl);
            vuint16m2_t down = __riscv_vwaddu_vv_u16m2(down_left_8m1, down_right_8m1, vl);

            vuint16m2_t res = __riscv_vadd_vv_u16m2(up, down, vl);
            res = __riscv_vsrl_vx_u16m2(res, 2, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = y * 8 + 4;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 4);
        }

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vmul_vx_u8m2(indices, 2, vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up_left = __riscv_vrgather_vv_u8m2(block3, indices, vl);
            vuint8m1_t up_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t up_right = __riscv_vrgather_vv_u8m2(block3, indices, vl);
            vuint8m1_t up_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_right);
            
            indices = __riscv_vadd_vx_u8m2(indices, 7, vl);
            vuint8m2_t down_left = __riscv_vrgather_vv_u8m2(block3, indices, vl);
            vuint8m1_t down_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t down_right = __riscv_vrgather_vv_u8m2(block3, indices, vl);
            vuint8m1_t down_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_right);

            vuint16m2_t up = __riscv_vwaddu_vv_u16m2(up_left_8m1, up_right_8m1, vl);
            vuint16m2_t down = __riscv_vwaddu_vv_u16m2(down_left_8m1, down_right_8m1, vl);

            vuint16m2_t res = __riscv_vadd_vv_u16m2(up, down, vl);
            res = __riscv_vsrl_vx_u16m2(res, 2, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = (y + 4) * 8;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 4);
        }

        for (y = 0; y < 4; y++) {
            vuint8m2_t indices = __riscv_vid_v_u8m2(vl);
            indices = __riscv_vmul_vx_u8m2(indices, 2, vl);
            indices = __riscv_vadd_vx_u8m2(indices, 16 * y, vl);
            
            vuint8m2_t up_left = __riscv_vrgather_vv_u8m2(block4, indices, vl);
            vuint8m1_t up_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t up_right = __riscv_vrgather_vv_u8m2(block4, indices, vl);
            vuint8m1_t up_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(up_right);
            
            indices = __riscv_vadd_vx_u8m2(indices, 7, vl);
            vuint8m2_t down_left = __riscv_vrgather_vv_u8m2(block4, indices, vl);
            vuint8m1_t down_left_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_left);
            
            indices = __riscv_vadd_vx_u8m2(indices, 1, vl);
            vuint8m2_t down_right = __riscv_vrgather_vv_u8m2(block4, indices, vl);
            vuint8m1_t down_right_8m1 = __riscv_vlmul_trunc_v_u8m2_u8m1(down_right);

            vuint16m2_t up = __riscv_vwaddu_vv_u16m2(up_left_8m1, up_right_8m1, vl);
            vuint16m2_t down = __riscv_vwaddu_vv_u16m2(down_left_8m1, down_right_8m1, vl);

            vuint16m2_t res = __riscv_vadd_vv_u16m2(up, down, vl);
            res = __riscv_vsrl_vx_u16m2(res, 2, vl);
            
            vuint8m1_t res_8 = __riscv_vnclipu_wx_u8m1(res, zero, vl);
            vuint8m2_t res_8m2 = __riscv_vlmul_ext_v_u8m1_u8m2(res_8);
            
            size_t offset = (y + 4) * 8 + 4;
            output = __riscv_vslideup_vx_u8m2(output, res_8m2, offset, offset + 4);
        }

        *result = output;
    }
}