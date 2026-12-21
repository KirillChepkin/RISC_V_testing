#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include "jpge.h"
#include "unit_tests.h"

namespace {

constexpr size_t kBlockSize = 64;

using Block = std::array<uint8, kBlockSize>;

Block constant_block(uint8 value) {
    Block b;
    b.fill(value);
    return b;
}

Block zero_block() {
    return constant_block(0);
}

std::string block_to_string(const Block& b) {
    std::ostringstream os;
    for (int row = 0; row < 8; ++row) {
        os << "   ";
        for (int col = 0; col < 8; ++col) {
            os.width(4);
            os << static_cast<int>(b[row * 8 + col]);
        }
        os << '\n';
    }
    return os.str();
}

Block reference_h2v2(const Block& b1, const Block& b2, const Block& b3, const Block& b4) {
    const Block* blocks[4] = {&b1, &b2, &b3, &b4};
    Block out{};
    for (int q = 0; q < 4; ++q) {
        const Block& src = *blocks[q];
        const int quadrant_row = (q / 2) * 4;
        const int quadrant_col = (q % 2) * 4;
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                const int sum = src[(2 * y) * 8 + 2 * x] + src[(2 * y) * 8 + 2 * x + 1] +
                                src[(2 * y + 1) * 8 + 2 * x] + src[(2 * y + 1) * 8 + 2 * x + 1];
                out[(quadrant_row + y) * 8 + quadrant_col + x] = static_cast<uint8>(sum >> 2);
            }
        }
    }
    return out;
}

Block reference_h1v2(const Block& b1, const Block& b2) {
    const Block* blocks[2] = {&b1, &b2};
    Block out{};
    for (int q = 0; q < 2; ++q) {
        const Block& src = *blocks[q];
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 8; ++x) {
                const int sum = src[(2 * y) * 8 + x] + src[(2 * y + 1) * 8 + x];
                out[(q * 4 + y) * 8 + x] = static_cast<uint8>(sum >> 1);
            }
        }
    }
    return out;
}

Block run_h2v2(const Block& b1, const Block& b2, const Block& b3, const Block& b4) {
    rvv_jpge::jpeg_compressor compressor;
    vuint8m2_t v1 = __riscv_vle8_v_u8m2(b1.data(), kBlockSize);
    vuint8m2_t v2 = __riscv_vle8_v_u8m2(b2.data(), kBlockSize);
    vuint8m2_t v3 = __riscv_vle8_v_u8m2(b3.data(), kBlockSize);
    vuint8m2_t v4 = __riscv_vle8_v_u8m2(b4.data(), kBlockSize);
    vuint8m2_t result;
    compressor.subsample_and_merge_H2V2(v1, v2, v3, v4, &result);
    Block out{};
    __riscv_vse8_v_u8m2(out.data(), result, kBlockSize);
    return out;
}

Block run_h1v2(const Block& b1, const Block& b2) {
    rvv_jpge::jpeg_compressor compressor;
    vuint8m2_t v1 = __riscv_vle8_v_u8m2(b1.data(), kBlockSize);
    vuint8m2_t v2 = __riscv_vle8_v_u8m2(b2.data(), kBlockSize);
    vuint8m2_t result;
    compressor.subsample_and_merge_H1V2(v1, v2, &result);
    Block out{};
    __riscv_vse8_v_u8m2(out.data(), result, kBlockSize);
    return out;
}

void check_h2v2(const std::string& name, const Block& b1, const Block& b2, const Block& b3, const Block& b4) {
    const Block expected = reference_h2v2(b1, b2, b3, b4);
    const Block actual = run_h2v2(b1, b2, b3, b4);
    unit_tests::report(name, actual == expected,
                       "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(actual));
}

void check_h1v2(const std::string& name, const Block& b1, const Block& b2) {
    const Block expected = reference_h1v2(b1, b2);
    const Block actual = run_h1v2(b1, b2);
    unit_tests::report(name, actual == expected,
                       "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(actual));
}

struct Lcg {
    uint32 state;
    explicit Lcg(uint32 seed) : state(seed) {}
    uint32 next() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    uint8 byte() { return static_cast<uint8>(next() & 0xFF); }
};

Block random_block(Lcg& rng) {
    Block b;
    for (auto& v : b) v = rng.byte();
    return b;
}

Block quad_block(uint8 a, uint8 b, uint8 c, uint8 d) {
    Block block = zero_block();
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) block[y * 8 + x] = ((y & 1) ? ((x & 1) ? d : c) : ((x & 1) ? b : a));
    return block;
}

void test_h2v2_constants() {
    check_h2v2("subsample H2V2 four constant blocks land in four quadrants",
               constant_block(10), constant_block(20), constant_block(30), constant_block(40));

    Block out = run_h2v2(constant_block(10), constant_block(20), constant_block(30), constant_block(40));
    Block expected{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) expected[y * 8 + x] = (y < 4) ? ((x < 4) ? 10 : 20) : ((x < 4) ? 30 : 40);
    unit_tests::report("subsample H2V2 quadrant order is top-left, top-right, bottom-left, bottom-right",
                       out == expected, "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(out));

    check_h2v2("subsample H2V2 all zero", zero_block(), zero_block(), zero_block(), zero_block());
    check_h2v2("subsample H2V2 all 255 (no overflow in the sum)",
               constant_block(255), constant_block(255), constant_block(255), constant_block(255));
}

void test_h2v2_rounding() {
    check_h2v2("subsample H2V2 average of 1, 2, 2, 2 rounds down to 1",
               quad_block(1, 2, 2, 2), zero_block(), zero_block(), zero_block());
    check_h2v2("subsample H2V2 average of 0, 0, 0, 3 rounds down to 0",
               quad_block(0, 0, 0, 3), zero_block(), zero_block(), zero_block());
    check_h2v2("subsample H2V2 average of 255, 255, 255, 254 rounds down to 254",
               quad_block(255, 255, 255, 254), zero_block(), zero_block(), zero_block());
    check_h2v2("subsample H2V2 average of 0, 1, 1, 1 rounds down to 0",
               zero_block(), quad_block(0, 1, 1, 1), zero_block(), zero_block());
    check_h2v2("subsample H2V2 average of 3, 3, 3, 3 stays 3",
               zero_block(), zero_block(), quad_block(3, 3, 3, 3), zero_block());
    check_h2v2("subsample H2V2 average of 100, 101, 102, 103 gives 101",
               zero_block(), zero_block(), zero_block(), quad_block(100, 101, 102, 103));
}

void test_h2v2_placement() {
    Lcg rng(5);
    for (int target = 0; target < 4; ++target) {
        Block blocks[4] = {zero_block(), zero_block(), zero_block(), zero_block()};
        blocks[target] = random_block(rng);
        check_h2v2("subsample H2V2 only block " + std::to_string(target + 1) + " is non-zero",
                   blocks[0], blocks[1], blocks[2], blocks[3]);
    }
}

void test_h2v2_every_pixel() {
    int failures = 0;
    int first_bad = -1;
    for (int block = 0; block < 4; ++block) {
        for (int pos = 0; pos < 64; ++pos) {
            Block blocks[4] = {zero_block(), zero_block(), zero_block(), zero_block()};
            blocks[block][pos] = 100;
            const Block expected = reference_h2v2(blocks[0], blocks[1], blocks[2], blocks[3]);
            if (run_h2v2(blocks[0], blocks[1], blocks[2], blocks[3]) != expected) {
                if (!failures) first_bad = block * 64 + pos;
                ++failures;
            }
        }
    }
    unit_tests::report("subsample H2V2 every one of the 256 input pixels contributes to the right output pixel",
                       failures == 0,
                       "  failing pixels: " + std::to_string(failures) + ", first (block * 64 + position) = " +
                       std::to_string(first_bad) + '\n');
}

void test_h2v2_random() {
    Lcg rng(1234);
    int failures = 0;
    for (int i = 0; i < 2000; ++i) {
        const Block b1 = random_block(rng);
        const Block b2 = random_block(rng);
        const Block b3 = random_block(rng);
        const Block b4 = random_block(rng);
        if (run_h2v2(b1, b2, b3, b4) != reference_h2v2(b1, b2, b3, b4)) ++failures;
    }
    unit_tests::report("subsample H2V2 2000 random groups of four blocks match the reference", failures == 0,
                       "  failing groups: " + std::to_string(failures) + '\n');
}

void test_h1v2_constants() {
    check_h1v2("subsample H1V2 two constant blocks land in the top and bottom halves",
               constant_block(50), constant_block(200));

    const Block out = run_h1v2(constant_block(50), constant_block(200));
    Block expected{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) expected[y * 8 + x] = (y < 4) ? 50 : 200;
    unit_tests::report("subsample H1V2 first block fills rows 0-3 and second block fills rows 4-7",
                       out == expected, "  expected:\n" + block_to_string(expected) + "  actual:\n" + block_to_string(out));

    check_h1v2("subsample H1V2 all zero", zero_block(), zero_block());
    check_h1v2("subsample H1V2 all 255 (no overflow in the sum)", constant_block(255), constant_block(255));
}

void test_h1v2_rounding() {
    Block pairs{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) pairs[y * 8 + x] = (y & 1) ? static_cast<uint8>(x * 2 + 1) : static_cast<uint8>(x * 2);
    check_h1v2("subsample H1V2 average of n and n+1 rounds down", pairs, pairs);

    Block high{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) high[y * 8 + x] = (y & 1) ? 254 : 255;
    check_h1v2("subsample H1V2 average of 255 and 254 rounds down to 254", high, zero_block());

    Block spread{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) spread[y * 8 + x] = (y & 1) ? static_cast<uint8>(255 - x * 30) : static_cast<uint8>(x * 30);
    check_h1v2("subsample H1V2 average of opposite ramps", zero_block(), spread);
}

void test_h1v2_placement() {
    Lcg rng(8);
    check_h1v2("subsample H1V2 only block 1 is non-zero", random_block(rng), zero_block());
    check_h1v2("subsample H1V2 only block 2 is non-zero", zero_block(), random_block(rng));
}

void test_h1v2_every_pixel() {
    int failures = 0;
    int first_bad = -1;
    for (int block = 0; block < 2; ++block) {
        for (int pos = 0; pos < 64; ++pos) {
            Block blocks[2] = {zero_block(), zero_block()};
            blocks[block][pos] = 100;
            if (run_h1v2(blocks[0], blocks[1]) != reference_h1v2(blocks[0], blocks[1])) {
                if (!failures) first_bad = block * 64 + pos;
                ++failures;
            }
        }
    }
    unit_tests::report("subsample H1V2 every one of the 128 input pixels contributes to the right output pixel",
                       failures == 0,
                       "  failing pixels: " + std::to_string(failures) + ", first (block * 64 + position) = " +
                       std::to_string(first_bad) + '\n');
}

void test_h1v2_random() {
    Lcg rng(4321);
    int failures = 0;
    for (int i = 0; i < 2000; ++i) {
        const Block b1 = random_block(rng);
        const Block b2 = random_block(rng);
        if (run_h1v2(b1, b2) != reference_h1v2(b1, b2)) ++failures;
    }
    unit_tests::report("subsample H1V2 2000 random pairs of blocks match the reference", failures == 0,
                       "  failing pairs: " + std::to_string(failures) + '\n');
}

void test_repeatable() {
    Lcg rng(77);
    const Block a = random_block(rng);
    const Block b = random_block(rng);
    const Block c = random_block(rng);
    const Block d = random_block(rng);
    const Block first = run_h2v2(a, b, c, d);
    (void)run_h1v2(d, c);
    const Block second = run_h2v2(a, b, c, d);
    unit_tests::report("subsample H2V2 gives the same result on repeated calls", first == second,
                       "  first:\n" + block_to_string(first) + "  second:\n" + block_to_string(second));
}

}

namespace unit_tests {

void run_block_subsampling_tests() {
    if (__riscv_vsetvlmax_e8m2() < kBlockSize) {
        skip("block subsampling tests", "need a vector length of at least 256 bits (64 bytes per u8m2 register), have " +
             std::to_string(__riscv_vsetvlmax_e8m2()) + " bytes");
        return;
    }
    test_h2v2_constants();
    test_h2v2_rounding();
    test_h2v2_placement();
    test_h2v2_every_pixel();
    test_h2v2_random();
    // test_h1v2_constants();
    // test_h1v2_rounding();
    // test_h1v2_placement();
    // test_h1v2_every_pixel();
    // test_h1v2_random();
    test_repeatable();
}

}