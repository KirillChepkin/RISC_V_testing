#include <array>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include "dct_golden.h"
#include "jpge_internal_modules.h"
#include "jpge_register_only_forward_dct.h"
#include "unit_tests.h"

namespace {

using Block = dct_golden::Block;

constexpr double kFloatTolerance = 1.0;
constexpr size_t kLanes = 8;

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

Block run_registers(const Block& input) {
    const int32* p = input.data();
    vint32m1_t r0 = __riscv_vle32_v_i32m1(p + 0, kLanes);
    vint32m1_t r1 = __riscv_vle32_v_i32m1(p + 8, kLanes);
    vint32m1_t r2 = __riscv_vle32_v_i32m1(p + 16, kLanes);
    vint32m1_t r3 = __riscv_vle32_v_i32m1(p + 24, kLanes);
    vint32m1_t r4 = __riscv_vle32_v_i32m1(p + 32, kLanes);
    vint32m1_t r5 = __riscv_vle32_v_i32m1(p + 40, kLanes);
    vint32m1_t r6 = __riscv_vle32_v_i32m1(p + 48, kLanes);
    vint32m1_t r7 = __riscv_vle32_v_i32m1(p + 56, kLanes);

    rvv_jpge::DCT2D(r0, r1, r2, r3, r4, r5, r6, r7);

    Block out{};
    int32* q = out.data();
    __riscv_vse32_v_i32m1(q + 0, r0, kLanes);
    __riscv_vse32_v_i32m1(q + 8, r1, kLanes);
    __riscv_vse32_v_i32m1(q + 16, r2, kLanes);
    __riscv_vse32_v_i32m1(q + 24, r3, kLanes);
    __riscv_vse32_v_i32m1(q + 32, r4, kLanes);
    __riscv_vse32_v_i32m1(q + 40, r5, kLanes);
    __riscv_vse32_v_i32m1(q + 48, r6, kLanes);
    __riscv_vse32_v_i32m1(q + 56, r7, kLanes);
    return out;
}

Block run_golden(const Block& input) {
    Block data = input;
    dct_golden::dct2d(data.data());
    return data;
}

Block run_memory_version(const Block& input) {
    Block data = input;
    rvv_jpge::DCT2D(data.data());
    return data;
}

void check(const std::string& name, const Block& input) {
    const Block actual = run_registers(input);
    const Block expected = run_golden(input);
    const Block memory = run_memory_version(input);
    const std::array<double, 64> exact = dct_golden::float_dct(input);

    double max_diff = 0;
    for (int i = 0; i < 64; ++i) max_diff = std::fmax(max_diff, std::fabs(actual[i] - exact[i]));

    const bool ok = (actual == expected) && (actual == memory) && (max_diff <= kFloatTolerance);
    std::ostringstream details;
    details << "  input:\n" << block_to_string(input) << "  expected (scalar reference):\n"
            << block_to_string(expected) << "  actual (registers):\n" << block_to_string(actual)
            << "  memory version result:\n" << block_to_string(memory)
            << "  max |actual - exact DCT| = " << max_diff << " (allowed " << kFloatTolerance << ")\n";
    unit_tests::report(name, ok, details.str());
}

void check_exact(const std::string& name, const Block& input, const Block& expected) {
    const Block actual = run_registers(input);
    unit_tests::report(name, actual == expected,
                       "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(actual));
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

void test_zero_and_constant() {
    check_exact("register DCT2D zero block gives zero block", constant_block(0), constant_block(0));
    const int32 values[] = {-128, -64, -1, 1, 7, 64, 100, 127};
    for (int32 v : values) {
        Block expected{};
        expected[0] = 8 * v;
        check_exact("register DCT2D constant block " + std::to_string(v) + " has only DC = 8 * value",
                    constant_block(v), expected);
    }
}

void test_impulses() {
    const int positions[][2] = {{0, 0}, {7, 0}, {0, 7}, {7, 7}, {3, 4}, {4, 3}, {1, 6}};
    for (const auto& p : positions)
        check("register DCT2D impulse at x=" + std::to_string(p[0]) + " y=" + std::to_string(p[1]),
              impulse_block(p[0], p[1], 100));
    check("register DCT2D negative impulse", impulse_block(2, 5, -128));
}

void test_every_impulse_position() {
    int failures = 0;
    int first_x = -1;
    int first_y = -1;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const Block in = impulse_block(x, y, 77);
            if (run_registers(in) != run_golden(in)) {
                if (!failures) { first_x = x; first_y = y; }
                ++failures;
            }
        }
    }
    unit_tests::report("register DCT2D matches the reference for an impulse at every one of the 64 positions",
                       failures == 0,
                       "  mismatching positions: " + std::to_string(failures) + ", first at x=" +
                       std::to_string(first_x) + " y=" + std::to_string(first_y) + '\n');
}

void test_row_layout() {
    Block rows_only{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) rows_only[y * 8 + x] = y * 16 - 56;
    check("register DCT2D rows differ, columns equal (vertical variation only)", rows_only);

    Block cols_only{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) cols_only[y * 8 + x] = x * 16 - 56;
    check("register DCT2D columns differ, rows equal (horizontal variation only)", cols_only);

    const Block out = run_registers(rows_only);
    bool only_first_column = true;
    for (int v = 0; v < 8; ++v)
        for (int u = 1; u < 8; ++u)
            if (out[v * 8 + u] != 0) only_first_column = false;
    unit_tests::report("register DCT2D vertical variation produces only coefficients in the first column",
                       only_first_column, "  actual:\n" + block_to_string(out));

    const Block out2 = run_registers(cols_only);
    bool only_first_row = true;
    for (int v = 1; v < 8; ++v)
        for (int u = 0; u < 8; ++u)
            if (out2[v * 8 + u] != 0) only_first_row = false;
    unit_tests::report("register DCT2D horizontal variation produces only coefficients in the first row",
                       only_first_row, "  actual:\n" + block_to_string(out2));
}

void test_patterns() {
    check("register DCT2D horizontal gradient", make_block([](int x, int) -> int32 { return x * 32 - 112; }));
    check("register DCT2D vertical gradient", make_block([](int, int y) -> int32 { return y * 32 - 112; }));
    check("register DCT2D diagonal gradient", make_block([](int x, int y) -> int32 { return (x + y) * 16 - 112; }));
    check("register DCT2D checkerboard",
          make_block([](int x, int y) -> int32 { return ((x + y) & 1) ? 100 : -100; }));
    check("register DCT2D vertical stripes", make_block([](int x, int) -> int32 { return (x & 1) ? 90 : -90; }));
    check("register DCT2D horizontal stripes", make_block([](int, int y) -> int32 { return (y & 1) ? 90 : -90; }));
    check("register DCT2D left half dark, right half bright",
          make_block([](int x, int) -> int32 { return x < 4 ? -100 : 100; }));
    check("register DCT2D one bright row", make_block([](int, int y) -> int32 { return y == 3 ? 120 : -20; }));
}

void test_extreme_values() {
    check("register DCT2D all 127", constant_block(127));
    check("register DCT2D all -128", constant_block(-128));
    check("register DCT2D checkerboard -128/127",
          make_block([](int x, int y) -> int32 { return ((x + y) & 1) ? 127 : -128; }));
    check("register DCT2D columns -128/127", make_block([](int x, int) -> int32 { return (x & 1) ? 127 : -128; }));
    check("register DCT2D rows -128/127", make_block([](int, int y) -> int32 { return (y & 1) ? 127 : -128; }));
    check("register DCT2D quadrants -128/127",
          make_block([](int x, int y) -> int32 { return ((x < 4) == (y < 4)) ? -128 : 127; }));
}

void test_random_blocks() {
    Lcg rng(12345);
    int reference_failures = 0;
    int memory_failures = 0;
    int float_failures = 0;
    double worst = 0;
    const int count = 2000;
    for (int i = 0; i < count; ++i) {
        Block in;
        for (auto& v : in) v = rng.sample();
        const Block actual = run_registers(in);
        if (actual != run_golden(in)) ++reference_failures;
        if (actual != run_memory_version(in)) ++memory_failures;
        const std::array<double, 64> exact = dct_golden::float_dct(in);
        double max_diff = 0;
        for (int k = 0; k < 64; ++k) max_diff = std::fmax(max_diff, std::fabs(actual[k] - exact[k]));
        if (max_diff > kFloatTolerance) ++float_failures;
        worst = std::fmax(worst, max_diff);
    }
    unit_tests::report("register DCT2D " + std::to_string(count) + " random blocks match the scalar reference",
                       reference_failures == 0, "  mismatching blocks: " + std::to_string(reference_failures) + '\n');
    unit_tests::report("register DCT2D " + std::to_string(count) + " random blocks match the memory version",
                       memory_failures == 0, "  mismatching blocks: " + std::to_string(memory_failures) + '\n');
    unit_tests::report("register DCT2D " + std::to_string(count) + " random blocks are close to the exact DCT",
                       float_failures == 0,
                       "  blocks too far: " + std::to_string(float_failures) + ", worst difference " +
                       std::to_string(worst) + '\n');
}

void test_smooth_random_blocks() {
    Lcg rng(777);
    int failures = 0;
    for (int i = 0; i < 500; ++i) {
        const int32 base = rng.sample();
        Block in;
        for (auto& v : in) {
            int32 x = base + static_cast<int32>(rng.next() % 9) - 4;
            v = x < -128 ? -128 : (x > 127 ? 127 : x);
        }
        if (run_registers(in) != run_golden(in)) ++failures;
    }
    unit_tests::report("register DCT2D 500 smooth random blocks match the scalar reference", failures == 0,
                       "  mismatching blocks: " + std::to_string(failures) + '\n');
}

void test_repeatable() {
    Lcg rng(2024);
    Block a;
    for (auto& v : a) v = rng.sample();
    const Block first = run_registers(a);
    Block other;
    for (auto& v : other) v = rng.sample();
    (void)run_registers(other);
    const Block second = run_registers(a);
    unit_tests::report("register DCT2D gives the same result for the same input on repeated calls", first == second,
                       "  first:\n" + block_to_string(first) + "  second:\n" + block_to_string(second));
}

}

namespace unit_tests {

void run_register_only_dct_tests() {
    if (__riscv_vsetvlmax_e32m1() < kLanes) {
        skip("register-only DCT2D tests", "need a vector length of at least 256 bits (8 lanes of int32), have " +
             std::to_string(__riscv_vsetvlmax_e32m1()) + " lanes");
        return;
    }
    test_zero_and_constant();
    test_impulses();
    test_every_impulse_position();
    test_row_layout();
    test_patterns();
    test_extreme_values();
    test_random_blocks();
    test_smooth_random_blocks();
    test_repeatable();
}

}