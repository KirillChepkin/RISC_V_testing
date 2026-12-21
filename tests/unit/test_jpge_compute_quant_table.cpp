#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include "jpge.h"
#include "unit_tests.h"

namespace {

using Table = std::array<int32, 64>;

const Table kStdLuminance = {
    16, 11, 10, 16, 24, 40, 51, 61,
    12, 12, 14, 19, 26, 58, 60, 55,
    14, 13, 16, 24, 40, 57, 69, 56,
    14, 17, 22, 29, 51, 87, 80, 62,
    18, 22, 37, 56, 68, 109, 103, 77,
    24, 35, 55, 64, 81, 104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99};

const Table kStdChrominance = {
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99};

const Table kStdLuminanceQuality75 = {
    8, 6, 5, 8, 12, 20, 26, 31,
    6, 6, 7, 10, 13, 29, 30, 28,
    7, 7, 8, 12, 20, 29, 35, 28,
    7, 9, 11, 15, 26, 44, 40, 31,
    9, 11, 19, 28, 34, 55, 52, 39,
    12, 18, 28, 32, 41, 52, 57, 46,
    25, 32, 39, 44, 52, 61, 60, 51,
    36, 46, 48, 49, 56, 50, 52, 50};

int32 reference_value(int32 source, int32 quality) {
    const int32 scale = (quality < 50) ? 5000 / quality : 200 - quality * 2;
    int32 value = (source * scale + 50) / 100;
    if (value < 1) value = 1;
    if (value > 255) value = 255;
    return value;
}

Table reference_table(const Table& source, int32 quality) {
    Table out{};
    for (int i = 0; i < 64; ++i) out[i] = reference_value(source[i], quality);
    return out;
}

Table run_compute(const Table& source, int32 quality) {
    rvv_jpge::jpeg_encoder encoder;
    Table src = source;
    Table dst{};
    encoder.compute_quant_table(dst.data(), src.data(), quality);
    return dst;
}

std::string table_to_string(const Table& t) {
    std::ostringstream os;
    for (int row = 0; row < 8; ++row) {
        os << "   ";
        for (int col = 0; col < 8; ++col) {
            os.width(5);
            os << t[row * 8 + col];
        }
        os << '\n';
    }
    return os.str();
}

void check_table(const std::string& name, const Table& source, int32 quality, const Table& expected) {
    const Table actual = run_compute(source, quality);
    unit_tests::report(name, actual == expected,
                       "  expected:\n" + table_to_string(expected) + "  actual:\n" + table_to_string(actual));
}

struct Lcg {
    uint32 state;
    explicit Lcg(uint32 seed) : state(seed) {}
    uint32 next() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
};

void test_known_answers() {
    check_table("compute_quant_table luminance quality 75 matches the libjpeg table",
                kStdLuminance, 75, kStdLuminanceQuality75);

    const Table q90 = run_compute(kStdLuminance, 90);
    const int32 expected_row[8] = {3, 2, 2, 3, 5, 8, 10, 12};
    bool row_ok = true;
    for (int i = 0; i < 8; ++i) row_ok = row_ok && (q90[i] == expected_row[i]);
    unit_tests::report("compute_quant_table luminance quality 90 first row is 3 2 2 3 5 8 10 12", row_ok,
                       "  actual:\n" + table_to_string(q90));

    const Table q75_chroma = run_compute(kStdChrominance, 75);
    const int32 chroma_row[8] = {9, 9, 12, 24, 50, 50, 50, 50};
    bool chroma_ok = true;
    for (int i = 0; i < 8; ++i) chroma_ok = chroma_ok && (q75_chroma[i] == chroma_row[i]);
    unit_tests::report("compute_quant_table chrominance quality 75 first row is 9 9 12 24 50 50 50 50", chroma_ok,
                       "  actual:\n" + table_to_string(q75_chroma));

    check_table("compute_quant_table quality 50 keeps the luminance table unchanged",
                kStdLuminance, 50, kStdLuminance);
    check_table("compute_quant_table quality 50 keeps the chrominance table unchanged",
                kStdChrominance, 50, kStdChrominance);

    Table ones;
    ones.fill(1);
    check_table("compute_quant_table quality 100 gives all ones (luminance)", kStdLuminance, 100, ones);
    check_table("compute_quant_table quality 100 gives all ones (chrominance)", kStdChrominance, 100, ones);

    Table saturated;
    saturated.fill(255);
    check_table("compute_quant_table quality 1 saturates to 255 (luminance)", kStdLuminance, 1, saturated);
    check_table("compute_quant_table quality 1 saturates to 255 (chrominance)", kStdChrominance, 1, saturated);
}

void test_all_qualities() {
    int failures = 0;
    int first_bad_quality = 0;
    bool first_is_chroma = false;
    for (int quality = 1; quality <= 100; ++quality) {
        if (run_compute(kStdLuminance, quality) != reference_table(kStdLuminance, quality)) {
            if (!failures) { first_bad_quality = quality; first_is_chroma = false; }
            ++failures;
        }
        if (run_compute(kStdChrominance, quality) != reference_table(kStdChrominance, quality)) {
            if (!failures) { first_bad_quality = quality; first_is_chroma = true; }
            ++failures;
        }
    }
    unit_tests::report("compute_quant_table matches the formula for every quality 1..100 (both tables)",
                       failures == 0,
                       "  mismatching tables: " + std::to_string(failures) + ", first at quality " +
                       std::to_string(first_bad_quality) + (first_is_chroma ? " (chrominance)\n" : " (luminance)\n"));
}

void test_clamping() {
    Table zeros{};
    Table ones;
    ones.fill(1);
    check_table("compute_quant_table clamps zero entries up to 1", zeros, 50, ones);
    check_table("compute_quant_table clamps zero entries up to 1 at quality 10", zeros, 10, ones);

    Table large;
    large.fill(100000);
    Table saturated;
    saturated.fill(255);
    check_table("compute_quant_table clamps huge entries down to 255", large, 50, saturated);

    Table mixed{};
    for (int i = 0; i < 64; ++i) mixed[i] = (i % 2) ? 1000 : 1;
    check_table("compute_quant_table clamps both ends in the same table", mixed, 75, reference_table(mixed, 75));
}

void test_output_range_and_monotonic() {
    bool range_ok = true;
    bool monotonic_ok = true;
    for (int quality = 1; quality <= 100; ++quality) {
        const Table t = run_compute(kStdLuminance, quality);
        for (int32 v : t)
            if (v < 1 || v > 255) range_ok = false;
        if (quality > 1) {
            const Table previous = run_compute(kStdLuminance, quality - 1);
            for (int i = 0; i < 64; ++i)
                if (t[i] > previous[i]) monotonic_ok = false;
        }
    }
    unit_tests::report("compute_quant_table output is always within 1..255", range_ok);
    unit_tests::report("compute_quant_table values never grow when quality grows", monotonic_ok);
}

void test_random_tables() {
    Lcg rng(4242);
    int failures = 0;
    for (int i = 0; i < 300; ++i) {
        Table source;
        for (auto& v : source) v = static_cast<int32>(rng.next() % 256);
        const int32 quality = 1 + static_cast<int32>(rng.next() % 100);
        if (run_compute(source, quality) != reference_table(source, quality)) ++failures;
    }
    unit_tests::report("compute_quant_table 300 random tables and qualities match the formula", failures == 0,
                       "  mismatching tables: " + std::to_string(failures) + '\n');
}

void test_source_and_bounds() {
    constexpr int kGuard = 16;
    constexpr int32 kCanary = 0x5A5A5A5A;
    std::vector<int32> source_buffer(kGuard + 64 + kGuard, kCanary);
    std::vector<int32> dest_buffer(kGuard + 64 + kGuard, kCanary);
    for (int i = 0; i < 64; ++i) source_buffer[kGuard + i] = kStdLuminance[i];
    const std::vector<int32> source_before = source_buffer;

    rvv_jpge::jpeg_encoder encoder;
    encoder.compute_quant_table(dest_buffer.data() + kGuard, source_buffer.data() + kGuard, 85);

    bool guards_ok = true;
    for (int i = 0; i < kGuard; ++i) {
        if (dest_buffer[i] != kCanary) guards_ok = false;
        if (dest_buffer[kGuard + 64 + i] != kCanary) guards_ok = false;
    }
    Table result;
    for (int i = 0; i < 64; ++i) result[i] = dest_buffer[kGuard + i];

    unit_tests::report("compute_quant_table does not write outside the 64 destination elements", guards_ok);
    unit_tests::report("compute_quant_table does not modify the source table", source_buffer == source_before);
    unit_tests::report("compute_quant_table result in a larger buffer matches the formula",
                       result == reference_table(kStdLuminance, 85), "  actual:\n" + table_to_string(result));
}

void test_repeatable_and_independent() {
    const Table first = run_compute(kStdLuminance, 60);
    (void)run_compute(kStdChrominance, 20);
    const Table second = run_compute(kStdLuminance, 60);
    unit_tests::report("compute_quant_table gives the same result on repeated calls", first == second);
}

}

namespace unit_tests {

void run_quant_table_tests() {
    test_known_answers();
    test_all_qualities();
    test_clamping();
    test_output_range_and_monotonic();
    test_random_tables();
    test_source_and_bounds();
    test_repeatable_and_independent();
}

}