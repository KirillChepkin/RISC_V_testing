
#ifndef JPGE_REGISTER_ONLY_FORWARD_DCT_H
#define JPGE_REGISTER_ONLY_FORWARD_DCT_H

#include <riscv_vector.h>

namespace rvv_jpge {

// Forward DCT constants, derived from jfdctint.
enum {
    CONST_BITS = 13,
    ROW_BITS = 2,

    ROW_SHIFT = CONST_BITS - ROW_BITS,
    COLUMN_SHIFT = ROW_BITS + 3,
    COLUMN_SHIFT_AC = CONST_BITS + ROW_BITS + 3
};

// Performs a 2D forward DCT on an 8x8 matrix.
//
// The matrix is represented by eight RVV vector registers,
// each containing one row of the matrix.
//
// The result is stored back into the same eight registers.
void DCT2D(
    vint32m1_t& s0, vint32m1_t& s1,
    vint32m1_t& s2, vint32m1_t& s3,
    vint32m1_t& s4, vint32m1_t& s5,
    vint32m1_t& s6, vint32m1_t& s7
);

} // namespace rvv_jpge

#endif // JPGE_REGISTER_ONLY_FORWARD_DCT_H
