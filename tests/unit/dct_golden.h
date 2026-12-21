#ifndef DCT_GOLDEN_H
#define DCT_GOLDEN_H

#include <array>
#include <cmath>
#include <cstdint>

namespace dct_golden {

using Block = std::array<std::int32_t, 64>;

constexpr int CONST_BITS = 13;
constexpr int ROW_BITS = 2;
constexpr int ROW_SHIFT = CONST_BITS - ROW_BITS;
constexpr int COLUMN_SHIFT = ROW_BITS + 3;
constexpr int COLUMN_SHIFT_AC = CONST_BITS + ROW_BITS + 3;

inline std::int32_t descale(std::int32_t x, int n) {
    return (x + (static_cast<std::int32_t>(1) << (n - 1))) >> n;
}

inline std::int32_t mul(std::int32_t var, std::int32_t c) {
    return static_cast<std::int16_t>(var) * c;
}

inline std::int32_t shift_left(std::int32_t x, int n) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(x) << n);
}

inline void dct1d(std::int32_t& s0, std::int32_t& s1, std::int32_t& s2, std::int32_t& s3,
                  std::int32_t& s4, std::int32_t& s5, std::int32_t& s6, std::int32_t& s7) {
    std::int32_t t0 = s0 + s7;
    std::int32_t t7 = s0 - s7;
    std::int32_t t1 = s1 + s6;
    std::int32_t t6 = s1 - s6;
    std::int32_t t2 = s2 + s5;
    std::int32_t t5 = s2 - s5;
    std::int32_t t3 = s3 + s4;
    std::int32_t t4 = s3 - s4;

    std::int32_t t10 = t0 + t3;
    std::int32_t t13 = t0 - t3;
    std::int32_t t11 = t1 + t2;
    std::int32_t t12 = t1 - t2;

    std::int32_t u1 = mul(t12 + t13, 4433);
    s2 = u1 + mul(t13, 6270);
    s6 = u1 + mul(t12, -15137);

    u1 = t4 + t7;
    std::int32_t u2 = t5 + t6;
    std::int32_t u3 = t4 + t6;
    std::int32_t u4 = t5 + t7;

    std::int32_t z5 = mul(u3 + u4, 9633);

    t4 = mul(t4, 2446);
    t5 = mul(t5, 16819);
    t6 = mul(t6, 25172);
    t7 = mul(t7, 12299);

    u1 = mul(u1, -7373);
    u2 = mul(u2, -20995);
    u3 = mul(u3, -16069);
    u4 = mul(u4, -3196);

    u3 += z5;
    u4 += z5;

    s0 = t10 + t11;
    s1 = t7 + u1 + u4;
    s3 = t6 + u2 + u3;
    s4 = t10 - t11;
    s5 = t5 + u2 + u4;
    s7 = t4 + u1 + u3;
}

inline void dct2d(std::int32_t* p) {
    for (int row = 0; row < 8; row++) {
        std::int32_t* r = p + row * 8;
        std::int32_t s0 = r[0], s1 = r[1], s2 = r[2], s3 = r[3], s4 = r[4], s5 = r[5], s6 = r[6], s7 = r[7];
        dct1d(s0, s1, s2, s3, s4, s5, s6, s7);
        r[0] = shift_left(s0, ROW_BITS);
        r[1] = descale(s1, ROW_SHIFT);
        r[2] = descale(s2, ROW_SHIFT);
        r[3] = descale(s3, ROW_SHIFT);
        r[4] = shift_left(s4, ROW_BITS);
        r[5] = descale(s5, ROW_SHIFT);
        r[6] = descale(s6, ROW_SHIFT);
        r[7] = descale(s7, ROW_SHIFT);
    }
    for (int col = 0; col < 8; col++) {
        std::int32_t s0 = p[0 * 8 + col], s1 = p[1 * 8 + col], s2 = p[2 * 8 + col], s3 = p[3 * 8 + col];
        std::int32_t s4 = p[4 * 8 + col], s5 = p[5 * 8 + col], s6 = p[6 * 8 + col], s7 = p[7 * 8 + col];
        dct1d(s0, s1, s2, s3, s4, s5, s6, s7);
        p[0 * 8 + col] = descale(s0, COLUMN_SHIFT);
        p[1 * 8 + col] = descale(s1, COLUMN_SHIFT_AC);
        p[2 * 8 + col] = descale(s2, COLUMN_SHIFT_AC);
        p[3 * 8 + col] = descale(s3, COLUMN_SHIFT_AC);
        p[4 * 8 + col] = descale(s4, COLUMN_SHIFT);
        p[5 * 8 + col] = descale(s5, COLUMN_SHIFT_AC);
        p[6 * 8 + col] = descale(s6, COLUMN_SHIFT_AC);
        p[7 * 8 + col] = descale(s7, COLUMN_SHIFT_AC);
    }
}

inline std::array<double, 64> float_dct(const Block& in) {
    const double pi = 3.14159265358979323846;
    std::array<double, 64> out{};
    for (int v = 0; v < 8; ++v) {
        for (int u = 0; u < 8; ++u) {
            double sum = 0;
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x)
                    sum += in[y * 8 + x] * std::cos((2 * x + 1) * u * pi / 16) * std::cos((2 * y + 1) * v * pi / 16);
            const double cu = (u == 0) ? 1.0 / std::sqrt(2.0) : 1.0;
            const double cv = (v == 0) ? 1.0 / std::sqrt(2.0) : 1.0;
            out[v * 8 + u] = 0.25 * cu * cv * sum;
        }
    }
    return out;
}

}

#endif