#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "jpge_internal_modules.h"
#include "unit_tests.h"


namespace {

using Block = std::array<int32, 64>;

namespace golden {

constexpr int CONST_BITS = 13;
constexpr int ROW_BITS = 2;
constexpr int ROW_SHIFT = CONST_BITS - ROW_BITS;
constexpr int COLUMN_SHIFT = ROW_BITS + 3;
constexpr int COLUMN_SHIFT_AC = CONST_BITS + ROW_BITS + 3;

int32 descale(int32 x, int n) { return (x + (static_cast<int32>(1) << (n - 1))) >> n; }

int32 mul(int32 var, int32 c) { return static_cast<int16>(var) * c; }

int32 shift_left(int32 x, int n) { return static_cast<int32>(static_cast<uint32>(x) << n); }

void dct1d(int32& s0, int32& s1, int32& s2, int32& s3, int32& s4, int32& s5, int32& s6, int32& s7) {
    int32 t0 = s0 + s7;
    int32 t7 = s0 - s7;
    int32 t1 = s1 + s6;
    int32 t6 = s1 - s6;
    int32 t2 = s2 + s5;
    int32 t5 = s2 - s5;
    int32 t3 = s3 + s4;
    int32 t4 = s3 - s4;

    int32 t10 = t0 + t3;
    int32 t13 = t0 - t3;
    int32 t11 = t1 + t2;
    int32 t12 = t1 - t2;

    int32 u1 = mul(t12 + t13, 4433);
    s2 = u1 + mul(t13, 6270);
    s6 = u1 + mul(t12, -15137);

    u1 = t4 + t7;
    int32 u2 = t5 + t6;
    int32 u3 = t4 + t6;
    int32 u4 = t5 + t7;

    int32 z5 = mul(u3 + u4, 9633);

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

void dct2d(int32* p) {
    for (int row = 0; row < 8; row++) {
        int32* r = p + row * 8;
        int32 s0 = r[0], s1 = r[1], s2 = r[2], s3 = r[3], s4 = r[4], s5 = r[5], s6 = r[6], s7 = r[7];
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
        int32 s0 = p[0 * 8 + col], s1 = p[1 * 8 + col], s2 = p[2 * 8 + col], s3 = p[3 * 8 + col];
        int32 s4 = p[4 * 8 + col], s5 = p[5 * 8 + col], s6 = p[6 * 8 + col], s7 = p[7 * 8 + col];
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

}

std::array<double, 64> float_dct(const Block& in) {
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

constexpr double kFloatTolerance = 1.0;

std::string block_to_string(const Block& b) {
    std::ostringstream os;
    for (int row = 0; row < 8; ++row) {
        os << "   ";
        for (int col = 0; col < 8; ++col) {
            os.width(6);
            os << b[row * 8 + col];
        }
        os << '\n';
    }
    return os.str();
}

Block run_dct(const Block& input) {
    Block data = input;
    rvv_jpge::DCT2D(data.data());
    return data;
}

Block run_golden(const Block& input) {
    Block data = input;
    golden::dct2d(data.data());
    return data;
}

void check_exact(const std::string& name, const Block& input) {
    const Block actual = run_dct(input);
    const Block expected = run_golden(input);
    unit_tests::report(name, actual == expected,
        "  input:\n" + block_to_string(input) + "  expected:\n" + block_to_string(expected) +
        "  actual:\n" + block_to_string(actual));
}

void check_exact_and_float(const std::string& name, const Block& input) {
    const Block actual = run_dct(input);
    const Block expected = run_golden(input);
    const std::array<double, 64> exact = float_dct(input);

    double max_diff = 0;
    for (int i = 0; i < 64; ++i) max_diff = std::fmax(max_diff, std::fabs(actual[i] - exact[i]));

    const bool ok = (actual == expected) && (max_diff <= kFloatTolerance);
    std::ostringstream details;
    details << "  input:\n" << block_to_string(input) << "  expected (integer reference):\n"
            << block_to_string(expected) << "  actual:\n" << block_to_string(actual)
            << "  max |actual - exact DCT| = " << max_diff << " (allowed " << kFloatTolerance << ")\n";
    unit_tests::report(name, ok, details.str());
}

Block make_block(int32 (*fn)(int x, int y)) {
    Block b{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) b[y * 8 + x] = fn(x, y);
    return b;
}

Block constant_block(int32 value) {
    Block b;
    b.fill(value);
    return b;
}

Block impulse_block(int x, int y, int32 value) {
    Block b{};
    b[y * 8 + x] = value;
    return b;
}

struct Lcg {
    uint32 state;
    explicit Lcg(uint32 seed) : state(seed) {}
    uint32 next() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    int32 sample() { return static_cast<int32>(next() % 256) - 128; }
};

void test_zero_block() {
    const Block actual = run_dct(constant_block(0));
    unit_tests::report("DCT2D zero block gives zero block", actual == constant_block(0),
                       "  actual:\n" + block_to_string(actual));
}

void test_constant_blocks() {
    const int32 values[] = {-128, -64, -1, 1, 7, 64, 100, 127};
    for (int32 v : values) {
        const Block actual = run_dct(constant_block(v));
        Block expected{};
        expected[0] = 8 * v;
        unit_tests::report("DCT2D constant block " + std::to_string(v) + " has only DC = 8 * value",
                           actual == expected,
                           "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(actual));
    }
}

void test_impulses() {
    const int positions[][2] = {{0, 0}, {7, 0}, {0, 7}, {7, 7}, {3, 4}, {4, 3}, {1, 6}};
    for (const auto& p : positions)
        check_exact_and_float("DCT2D impulse at x=" + std::to_string(p[0]) + " y=" + std::to_string(p[1]),
                              impulse_block(p[0], p[1], 100));
    check_exact_and_float("DCT2D negative impulse", impulse_block(2, 5, -128));
}

void test_patterns() {
    check_exact_and_float("DCT2D horizontal gradient",
                          make_block([](int x, int) -> int32 { return x * 32 - 112; }));
    check_exact_and_float("DCT2D vertical gradient",
                          make_block([](int, int y) -> int32 { return y * 32 - 112; }));
    check_exact_and_float("DCT2D diagonal gradient",
                          make_block([](int x, int y) -> int32 { return (x + y) * 16 - 112; }));
    check_exact_and_float("DCT2D checkerboard",
                          make_block([](int x, int y) -> int32 { return ((x + y) & 1) ? 100 : -100; }));
    check_exact_and_float("DCT2D vertical stripes",
                          make_block([](int x, int) -> int32 { return (x & 1) ? 90 : -90; }));
    check_exact_and_float("DCT2D horizontal stripes",
                          make_block([](int, int y) -> int32 { return (y & 1) ? 90 : -90; }));
    check_exact_and_float("DCT2D left half dark, right half bright",
                          make_block([](int x, int) -> int32 { return x < 4 ? -100 : 100; }));
    check_exact_and_float("DCT2D one bright row",
                          make_block([](int, int y) -> int32 { return y == 3 ? 120 : -20; }));
}

void test_extreme_values() {
    check_exact("DCT2D all 127", constant_block(127));
    check_exact("DCT2D all -128", constant_block(-128));
    check_exact_and_float("DCT2D checkerboard -128/127",
                          make_block([](int x, int y) -> int32 { return ((x + y) & 1) ? 127 : -128; }));
    check_exact_and_float("DCT2D columns -128/127",
                          make_block([](int x, int) -> int32 { return (x & 1) ? 127 : -128; }));
    check_exact_and_float("DCT2D rows -128/127",
                          make_block([](int, int y) -> int32 { return (y & 1) ? 127 : -128; }));
    check_exact_and_float("DCT2D quadrants -128/127",
                          make_block([](int x, int y) -> int32 { return ((x < 4) == (y < 4)) ? -128 : 127; }));
}

void test_random_blocks() {
    Lcg rng(12345);
    int exact_failures = 0;
    int float_failures = 0;
    double worst = 0;
    Block first_bad_input{};
    bool have_bad = false;
    const int count = 2000;
    for (int i = 0; i < count; ++i) {
        Block in;
        for (auto& v : in) v = rng.sample();
        const Block actual = run_dct(in);
        const Block expected = run_golden(in);
        const std::array<double, 64> exact = float_dct(in);
        bool bad = false;
        if (actual != expected) { ++exact_failures; bad = true; }
        double max_diff = 0;
        for (int k = 0; k < 64; ++k) max_diff = std::fmax(max_diff, std::fabs(actual[k] - exact[k]));
        if (max_diff > kFloatTolerance) { ++float_failures; bad = true; }
        worst = std::fmax(worst, max_diff);
        if (bad && !have_bad) { first_bad_input = in; have_bad = true; }
    }
    std::ostringstream d;
    d << "  mismatches with integer reference: " << exact_failures << " of " << count << '\n'
      << "  blocks too far from exact DCT: " << float_failures << " (worst difference " << worst << ")\n";
    if (have_bad) d << "  first bad input:\n" << block_to_string(first_bad_input);
    unit_tests::report("DCT2D " + std::to_string(count) + " random blocks match the integer reference",
                       exact_failures == 0, d.str());
    unit_tests::report("DCT2D " + std::to_string(count) + " random blocks are close to the exact DCT",
                       float_failures == 0, d.str());
}

void test_random_smooth_blocks() {
    Lcg rng(777);
    int failures = 0;
    for (int i = 0; i < 500; ++i) {
        const int32 base = rng.sample();
        Block in;
        for (auto& v : in) {
            int32 x = base + static_cast<int32>(rng.next() % 9) - 4;
            v = x < -128 ? -128 : (x > 127 ? 127 : x);
        }
        if (run_dct(in) != run_golden(in)) ++failures;
    }
    unit_tests::report("DCT2D 500 smooth random blocks match the integer reference", failures == 0,
                       "  mismatching blocks: " + std::to_string(failures) + '\n');
}

void test_repeatable() {
    Lcg rng(2024);
    Block a, b;
    for (auto& v : a) v = rng.sample();
    b = a;
    const Block first = run_dct(a);
    Block other;
    for (auto& v : other) v = rng.sample();
    (void)run_dct(other);
    const Block second = run_dct(b);
    unit_tests::report("DCT2D gives the same result for the same input on repeated calls", first == second,
                       "  first:\n" + block_to_string(first) + "  second:\n" + block_to_string(second));
}

void test_no_out_of_bounds_writes() {
    constexpr int kGuard = 16;
    constexpr int32 kCanary = 0x5A5A5A5A;
    std::vector<int32> buffer(kGuard + 64 + kGuard, kCanary);
    Lcg rng(99);
    Block in;
    for (int i = 0; i < 64; ++i) {
        in[i] = rng.sample();
        buffer[kGuard + i] = in[i];
    }
    rvv_jpge::DCT2D(buffer.data() + kGuard);

    bool guards_ok = true;
    for (int i = 0; i < kGuard; ++i) {
        if (buffer[i] != kCanary) guards_ok = false;
        if (buffer[kGuard + 64 + i] != kCanary) guards_ok = false;
    }
    Block result;
    for (int i = 0; i < 64; ++i) result[i] = buffer[kGuard + i];
    unit_tests::report("DCT2D does not write outside the 64 block elements", guards_ok);
    unit_tests::report("DCT2D result in a larger buffer equals the reference", result == run_golden(in),
                       "  actual:\n" + block_to_string(result));
}

void test_linearity() {
    Lcg rng(31337);
    int failures = 0;
    double worst = 0;
    for (int i = 0; i < 200; ++i) {
        Block a, b, sum;
        for (int k = 0; k < 64; ++k) {
            a[k] = rng.sample() / 2;
            b[k] = rng.sample() / 2;
            sum[k] = a[k] + b[k];
        }
        const Block da = run_dct(a), db = run_dct(b), dsum = run_dct(sum);
        double max_diff = 0;
        for (int k = 0; k < 64; ++k) max_diff = std::fmax(max_diff, std::fabs(da[k] + db[k] - dsum[k]));
        worst = std::fmax(worst, max_diff);
        if (max_diff > 2 * kFloatTolerance) ++failures;
    }
    unit_tests::report("DCT2D is linear (DCT(a)+DCT(b) is close to DCT(a+b))", failures == 0,
                       "  blocks outside tolerance: " + std::to_string(failures) + ", worst difference " +
                       std::to_string(worst) + '\n');
}

}

namespace unit_tests {

void run_forward_dct_tests() {
    test_zero_block();
    test_constant_blocks();
    test_impulses();
    test_patterns();
    test_extreme_values();
    test_random_blocks();
    test_random_smooth_blocks();
    test_repeatable();
    test_no_out_of_bounds_writes();
    test_linearity();
}

}