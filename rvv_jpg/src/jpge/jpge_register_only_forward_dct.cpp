#include <riscv_vector.h>
#include "jpge_forward_dct.h"

namespace rvv_jpge {

// Forward DCT - DCT derived from jfdctint.
enum {
  CONST_BITS = 13,
  ROW_BITS = 2,

  ROW_SHIFT = CONST_BITS - ROW_BITS,
  COLUMN_SHIFT = ROW_BITS + 3,
  COLUMN_SHIFT_AC = CONST_BITS + ROW_BITS + 3
};

inline vint32m1_t DCT_DESCALE_VECTOR(vint32m1_t x, size_t n, size_t vl) {
    int32_t rounding = 1 << (n - 1);
    x = __riscv_vadd_vx_i32m1(x, rounding, vl);
    return __riscv_vsra_vx_i32m1(x, n, vl);
}

inline vint32m1_t narrow_to_i16(vint32m1_t x, size_t vl) {
    x = __riscv_vsll_vx_i32m1(x, 16, vl);
    x = __riscv_vsra_vx_i32m1(x, 16, vl);
    return x;
}

inline vint32m1_t DCT_MUL_VECTOR(vint32m1_t x, int32 c, size_t vl) {
    x = narrow_to_i16(x, vl);
    return __riscv_vmul_vx_i32m1(x, c, vl);
}

inline vint32m1_t sum_3_vectors(vint32m1_t a, vint32m1_t b, vint32m1_t c, size_t vl) {
  vint32m1_t a_plus_b = __riscv_vadd_vv_i32m1(a, b, vl);
  return __riscv_vadd_vv_i32m1(a_plus_b, c, vl);
}

inline void DCT1D(
    vint32m1_t& s0, vint32m1_t& s1,
    vint32m1_t& s2, vint32m1_t& s3,
    vint32m1_t& s4, vint32m1_t& s5,
    vint32m1_t& s6, vint32m1_t& s7,
    size_t vl
) {

    vint32m1_t t0 = __riscv_vadd_vv_i32m1(s0, s7, vl);
    vint32m1_t t7 = __riscv_vsub_vv_i32m1(s0, s7, vl);

    vint32m1_t t1 = __riscv_vadd_vv_i32m1(s1, s6, vl);
    vint32m1_t t6 = __riscv_vsub_vv_i32m1(s1, s6, vl);

    vint32m1_t t2 = __riscv_vadd_vv_i32m1(s2, s5, vl);
    vint32m1_t t5 = __riscv_vsub_vv_i32m1(s2, s5, vl);

    vint32m1_t t3 = __riscv_vadd_vv_i32m1(s3, s4, vl);
    vint32m1_t t4 = __riscv_vsub_vv_i32m1(s3, s4, vl);

    vint32m1_t t10 = __riscv_vadd_vv_i32m1(t0, t3, vl);
    vint32m1_t t13 = __riscv_vsub_vv_i32m1(t0, t3, vl);

    vint32m1_t t11 = __riscv_vadd_vv_i32m1(t1, t2, vl);
    vint32m1_t t12 = __riscv_vsub_vv_i32m1(t1, t2, vl);

    vint32m1_t t14 = __riscv_vadd_vv_i32m1(t12, t13, vl);
    vint32m1_t u1 = DCT_MUL_VECTOR(t14, 4433, vl);
    
    vint32m1_t t15 = DCT_MUL_VECTOR(t13, 6270, vl);
    s2 = __riscv_vadd_vv_i32m1(u1, t15, vl);

    vint32m1_t t16 = DCT_MUL_VECTOR(t12, -15137, vl);
    s6 = __riscv_vadd_vv_i32m1(u1, t16, vl);

    u1 = __riscv_vadd_vv_i32m1(t4, t7, vl);
    vint32m1_t u2 = __riscv_vadd_vv_i32m1(t5, t6, vl);
    vint32m1_t u3 = __riscv_vadd_vv_i32m1(t4, t6, vl);
    vint32m1_t u4 = __riscv_vadd_vv_i32m1(t5, t7, vl);

    vint32m1_t u5 = __riscv_vadd_vv_i32m1(u3, u4, vl);

    vint32m1_t z5 = DCT_MUL_VECTOR(u5, 9633, vl);

    t4 = DCT_MUL_VECTOR(t4, 2446, vl);
    t5 = DCT_MUL_VECTOR(t5, 16819, vl);
    t6 = DCT_MUL_VECTOR(t6, 25172, vl);
    t7 = DCT_MUL_VECTOR(t7, 12299, vl);

    u1 = DCT_MUL_VECTOR(u1, -7373, vl);
    u2 = DCT_MUL_VECTOR(u2, -20995, vl);
    u3 = DCT_MUL_VECTOR(u3, -16069, vl);
    u4 = DCT_MUL_VECTOR(u4, -3196, vl);

    u3 = __riscv_vadd_vv_i32m1(u3, z5, vl);
    u4 = __riscv_vadd_vv_i32m1(u4, z5, vl);

    s0 = __riscv_vadd_vv_i32m1(t10, t11, vl);

    s1 = sum_3_vectors(t7, u1, u4, vl);
    s3 = sum_3_vectors(t6, u2, u3, vl);

    s4 = __riscv_vsub_vv_i32m1(t10, t11, vl);

    s5 = sum_3_vectors(t5, u2, u4, vl);
    s7 = sum_3_vectors(t4, u1, u3, vl);
}

static inline void transpose_8x8(
    vint32m1_t& row0,
    vint32m1_t& row1,
    vint32m1_t& row2,
    vint32m1_t& row3,
    vint32m1_t& row4,
    vint32m1_t& row5,
    vint32m1_t& row6,
    vint32m1_t& row7
) {
    constexpr size_t vl = 8;

    // Original lane indices: [0, 1, 2, 3, 4, 5, 6, 7].
    vuint32m1_t indices = __riscv_vid_v_u32m1(vl);

    // Temporary registers.
    vint32m1_t tmp_a;
    vint32m1_t tmp_b;

    // Three butterfly stages.
    for (unsigned k = 0; k < 3; ++k) {
        const uint32_t bit = 1u << k;

        // Permuted lane indices: j XOR (1 << k).
        vuint32m1_t perm =
            __riscv_vxor_vx_u32m1(indices, bit, vl);

        // Mask: true when lane index j has bit k set.
        vuint32m1_t lane_bits =
            __riscv_vand_vx_u32m1(indices, bit, vl);

        vbool32_t mask =
            __riscv_vmsne_vx_u32m1_b32(lane_bits, 0, vl);

        // Process register pairs.
        for (unsigned i = 0; i < 8; ++i) {
            if (i & bit) {
                continue;
            }

            const unsigned j = i | bit;

            // Select the corresponding source registers.
            vint32m1_t* rows[8] = {
                &row0, &row1, &row2, &row3,
                &row4, &row5, &row6, &row7
            };

            // Gather both vectors before overwriting either source.
            tmp_a = __riscv_vrgather_vv_i32m1(
                *rows[j], perm, vl
            );

            tmp_b = __riscv_vrgather_vv_i32m1(
                *rows[i], perm, vl
            );

            // Update both rows in place.
            *rows[i] = __riscv_vmerge_vvm_i32m1(
                *rows[i], tmp_a, mask, vl
            );

            *rows[j] = __riscv_vmerge_vvm_i32m1(
                tmp_b, *rows[j], mask, vl
            );
        }
    }
}



void DCT2D(
  vint32m1_t& s0, vint32m1_t& s1,
  vint32m1_t& s2, vint32m1_t& s3,
  vint32m1_t& s4, vint32m1_t& s5,
  vint32m1_t& s6, vint32m1_t& s7) {

  transpose_8x8(s0, s1, s2, s3, s4, s5, s6, s7);

  size_t vl = 8;
  DCT1D(s0, s1, s2, s3, s4, s5, s6, s7, vl);

  // shifting the first row of the matrix by 2 bits (each element).
  s0 = __riscv_vsll_vx_i32m1(s0, ROW_BITS, vl);


  s1 = DCT_DESCALE_VECTOR(s1, ROW_SHIFT, vl);
  s2 = DCT_DESCALE_VECTOR(s2, ROW_SHIFT, vl);
  s3 = DCT_DESCALE_VECTOR(s3, ROW_SHIFT, vl);
  s5 = DCT_DESCALE_VECTOR(s5, ROW_SHIFT, vl);
  s6 = DCT_DESCALE_VECTOR(s6, ROW_SHIFT, vl);
  s7 = DCT_DESCALE_VECTOR(s7, ROW_SHIFT, vl);


  // shifting the fourth (by index) row of the matrix (each element by 2 bits).
  s4 = __riscv_vsll_vx_i32m1(s4, ROW_BITS, vl);

  transpose_8x8(s0, s1, s2, s3, s4, s5, s6, s7);

  DCT1D(s0, s1, s2, s3, s4, s5, s6, s7, vl);

  s0 = DCT_DESCALE_VECTOR(s0, COLUMN_SHIFT, vl);
  s1 = DCT_DESCALE_VECTOR(s1, COLUMN_SHIFT_AC, vl);
  s2 = DCT_DESCALE_VECTOR(s2, COLUMN_SHIFT_AC, vl);
  s3 = DCT_DESCALE_VECTOR(s3, COLUMN_SHIFT_AC, vl);
  s4 = DCT_DESCALE_VECTOR(s4, COLUMN_SHIFT, vl);
  s5 = DCT_DESCALE_VECTOR(s5, COLUMN_SHIFT_AC, vl);
  s6 = DCT_DESCALE_VECTOR(s6, COLUMN_SHIFT_AC, vl);
  s7 = DCT_DESCALE_VECTOR(s7, COLUMN_SHIFT_AC, vl);
}
}