#include <array>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include "jpge.h"
#include "unit_tests.h"

namespace {

constexpr size_t kPixels = 32;

using Plane = std::array<uint8, kPixels>;

struct Pixel {
    uint8 r;
    uint8 g;
    uint8 b;
};

using Group = std::array<Pixel, kPixels>;

struct Ycc {
    Plane y;
    Plane cb;
    Plane cr;
};

uint8 clamp_u8(int value) {
    if (value < 0) return 0;
    if (value > 255) return 255;
    return static_cast<uint8>(value);
}

uint8 reference_y(Pixel p) {
    return static_cast<uint8>((p.r * 19595 + p.g * 38470 + p.b * 7471 + 32768) >> 16);
}

uint8 reference_cb(Pixel p) {
    return clamp_u8(128 + ((p.r * -11059 + p.g * -21709 + p.b * 32768 + 32768) >> 16));
}

uint8 reference_cr(Pixel p) {
    return clamp_u8(128 + ((p.r * 32768 + p.g * -27439 + p.b * -5329 + 32768) >> 16));
}

Ycc reference_ycc(const Group& group) {
    Ycc out{};
    for (size_t i = 0; i < kPixels; ++i) {
        out.y[i] = reference_y(group[i]);
        out.cb[i] = reference_cb(group[i]);
        out.cr[i] = reference_cr(group[i]);
    }
    return out;
}

bool close_to_float_formula(const Group& group, const Ycc& actual) {
    for (size_t i = 0; i < kPixels; ++i) {
        const double r = group[i].r;
        const double g = group[i].g;
        const double b = group[i].b;
        const double y = 0.299 * r + 0.587 * g + 0.114 * b;
        double cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b;
        double cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b;
        cb = std::fmin(255.0, std::fmax(0.0, cb));
        cr = std::fmin(255.0, std::fmax(0.0, cr));
        if (std::fabs(actual.y[i] - y) > 1.0) return false;
        if (std::fabs(actual.cb[i] - cb) > 1.0) return false;
        if (std::fabs(actual.cr[i] - cr) > 1.0) return false;
    }
    return true;
}

void split_planes(const Group& group, Plane& r, Plane& g, Plane& b) {
    for (size_t i = 0; i < kPixels; ++i) {
        r[i] = group[i].r;
        g[i] = group[i].g;
        b[i] = group[i].b;
    }
}

Ycc run_rgb_to_ycc(const Group& group) {
    Plane r, g, b;
    split_planes(group, r, g, b);
    rvv_jpge::jpeg_encoder encoder;
    vuint8m1_t vr = __riscv_vle8_v_u8m1(r.data(), kPixels);
    vuint8m1_t vg = __riscv_vle8_v_u8m1(g.data(), kPixels);
    vuint8m1_t vb = __riscv_vle8_v_u8m1(b.data(), kPixels);
    vuint8m1_t vy;
    vuint8m1_t vcb;
    vuint8m1_t vcr;
    encoder.convert_RGB_block_to_YCC(vr, vg, vb, &vy, &vcb, &vcr);
    Ycc out{};
    __riscv_vse8_v_u8m1(out.y.data(), vy, kPixels);
    __riscv_vse8_v_u8m1(out.cb.data(), vcb, kPixels);
    __riscv_vse8_v_u8m1(out.cr.data(), vcr, kPixels);
    return out;
}

Plane run_rgb_to_y(const Group& group) {
    Plane r, g, b;
    split_planes(group, r, g, b);
    rvv_jpge::jpeg_encoder encoder;
    vuint8m1_t vr = __riscv_vle8_v_u8m1(r.data(), kPixels);
    vuint8m1_t vg = __riscv_vle8_v_u8m1(g.data(), kPixels);
    vuint8m1_t vb = __riscv_vle8_v_u8m1(b.data(), kPixels);
    vuint8m1_t vy;
    encoder.convert_RGB_block_to_Y(vr, vg, vb, &vy);
    Plane out{};
    __riscv_vse8_v_u8m1(out.data(), vy, kPixels);
    return out;
}

Ycc run_y_to_ycc(const Plane& y) {
    rvv_jpge::jpeg_encoder encoder;
    vuint8m1_t vin = __riscv_vle8_v_u8m1(y.data(), kPixels);
    vuint8m1_t vy;
    vuint8m1_t vcb;
    vuint8m1_t vcr;
    encoder.convert_Y_block_to_YCC(vin, &vy, &vcb, &vcr);
    Ycc out{};
    __riscv_vse8_v_u8m1(out.y.data(), vy, kPixels);
    __riscv_vse8_v_u8m1(out.cb.data(), vcb, kPixels);
    __riscv_vse8_v_u8m1(out.cr.data(), vcr, kPixels);
    return out;
}

Group filled(Pixel p) {
    Group g;
    g.fill(p);
    return g;
}

Group cycled(const std::vector<Pixel>& colors) {
    Group g;
    for (size_t i = 0; i < kPixels; ++i) g[i] = colors[i % colors.size()];
    return g;
}

std::string plane_to_string(const Plane& p) {
    std::ostringstream os;
    for (size_t i = 0; i < kPixels; ++i) os << ' ' << static_cast<int>(p[i]);
    return os.str();
}

std::string describe_mismatch(const Group& group, const Ycc& expected, const Ycc& actual) {
    std::ostringstream os;
    for (size_t i = 0; i < kPixels; ++i) {
        if (expected.y[i] != actual.y[i] || expected.cb[i] != actual.cb[i] || expected.cr[i] != actual.cr[i]) {
            os << "  first mismatching lane " << i << ": input RGB = (" << static_cast<int>(group[i].r) << ", "
               << static_cast<int>(group[i].g) << ", " << static_cast<int>(group[i].b) << ")\n"
               << "    expected YCbCr = (" << static_cast<int>(expected.y[i]) << ", "
               << static_cast<int>(expected.cb[i]) << ", " << static_cast<int>(expected.cr[i]) << ")\n"
               << "    actual   YCbCr = (" << static_cast<int>(actual.y[i]) << ", "
               << static_cast<int>(actual.cb[i]) << ", " << static_cast<int>(actual.cr[i]) << ")\n";
            break;
        }
    }
    os << "  expected Y: " << plane_to_string(expected.y) << "\n  actual Y:   " << plane_to_string(actual.y) << '\n';
    return os.str();
}

bool equal(const Ycc& a, const Ycc& b) {
    return a.y == b.y && a.cb == b.cb && a.cr == b.cr;
}

void check_group(const std::string& name, const Group& group) {
    const Ycc expected = reference_ycc(group);
    const Ycc actual = run_rgb_to_ycc(group);
    unit_tests::report(name, equal(expected, actual) && close_to_float_formula(group, actual),
                       describe_mismatch(group, expected, actual));
}

void check_many_groups(const std::string& name, const std::vector<Group>& groups) {
    int failures = 0;
    int y_failures = 0;
    size_t first_bad = 0;
    for (size_t i = 0; i < groups.size(); ++i) {
        const Ycc expected = reference_ycc(groups[i]);
        const Ycc actual = run_rgb_to_ycc(groups[i]);
        const bool ok = equal(expected, actual) && close_to_float_formula(groups[i], actual);
        if (!ok) {
            if (!failures) first_bad = i;
            ++failures;
        }
        if (run_rgb_to_y(groups[i]) != expected.y) ++y_failures;
    }
    std::string details = "  groups checked: " + std::to_string(groups.size()) + ", failed: " +
                          std::to_string(failures) + '\n';
    if (failures) {
        const Ycc expected = reference_ycc(groups[first_bad]);
        details += describe_mismatch(groups[first_bad], expected, run_rgb_to_ycc(groups[first_bad]));
    }
    unit_tests::report(name + " (RGB to YCC)", failures == 0, details);
    unit_tests::report(name + " (RGB to Y)", y_failures == 0,
                       "  groups with wrong Y: " + std::to_string(y_failures) + '\n');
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

void test_known_colors() {
    struct Known {
        const char* name;
        Pixel rgb;
        uint8 y;
        uint8 cb;
        uint8 cr;
    };
    const Known known[] = {
        {"black", {0, 0, 0}, 0, 128, 128},
        {"white", {255, 255, 255}, 255, 128, 128},
        {"red", {255, 0, 0}, 76, 85, 255},
        {"green", {0, 255, 0}, 150, 44, 21},
        {"blue", {0, 0, 255}, 29, 255, 107},
        {"yellow", {255, 255, 0}, 226, 1, 149},
        {"cyan", {0, 255, 255}, 179, 171, 1},
        {"magenta", {255, 0, 255}, 105, 212, 235},
    };
    for (const auto& k : known) {
        const Ycc actual = run_rgb_to_ycc(filled(k.rgb));
        Ycc expected{};
        expected.y.fill(k.y);
        expected.cb.fill(k.cb);
        expected.cr.fill(k.cr);
        unit_tests::report(std::string("block RGB to YCC ") + k.name + " in all 32 lanes",
                           equal(expected, actual), describe_mismatch(filled(k.rgb), expected, actual));

        const Plane y_only = run_rgb_to_y(filled(k.rgb));
        Plane expected_y;
        expected_y.fill(k.y);
        unit_tests::report(std::string("block RGB to Y ") + k.name + " in all 32 lanes", y_only == expected_y,
                           "  expected Y: " + plane_to_string(expected_y) + "\n  actual Y:   " +
                           plane_to_string(y_only) + '\n');
    }
}

void test_gray_levels() {
    int failures = 0;
    int y_failures = 0;
    int first_bad = -1;
    for (int base = 0; base < 256; base += static_cast<int>(kPixels)) {
        Group group;
        for (size_t i = 0; i < kPixels; ++i) {
            const uint8 v = static_cast<uint8>(base + i);
            group[i] = {v, v, v};
        }
        const Ycc actual = run_rgb_to_ycc(group);
        bool ok = true;
        for (size_t i = 0; i < kPixels; ++i) {
            const uint8 v = static_cast<uint8>(base + i);
            if (actual.y[i] != v || actual.cb[i] != 128 || actual.cr[i] != 128) ok = false;
        }
        if (!ok) {
            if (first_bad < 0) first_bad = base;
            ++failures;
        }
        const Plane y = run_rgb_to_y(group);
        for (size_t i = 0; i < kPixels; ++i)
            if (y[i] != static_cast<uint8>(base + i)) { ++y_failures; break; }
    }
    unit_tests::report("block RGB to YCC every gray level 0..255 gives (v, 128, 128)", failures == 0,
                       "  failing groups: " + std::to_string(failures) + ", first starts at level " +
                       std::to_string(first_bad) + '\n');
    unit_tests::report("block RGB to Y every gray level 0..255 gives v", y_failures == 0,
                       "  failing groups: " + std::to_string(y_failures) + '\n');
}

void test_mixed_group() {
    check_group("block RGB to YCC group made of eight different colors",
                cycled({{0, 0, 0}, {255, 255, 255}, {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {12, 34, 56},
                        {200, 150, 100}, {90, 220, 30}}));
}

void test_lane_independence() {
    int failures = 0;
    size_t first_bad = 0;
    for (size_t lane = 0; lane < kPixels; ++lane) {
        Group group = filled({0, 0, 0});
        group[lane] = {200, 30, 90};
        const Ycc expected = reference_ycc(group);
        const Ycc actual = run_rgb_to_ycc(group);
        if (!equal(expected, actual)) {
            if (!failures) first_bad = lane;
            ++failures;
        }
    }
    unit_tests::report("block RGB to YCC a single colored pixel in each of the 32 lanes does not disturb the others",
                       failures == 0,
                       "  failing lane positions: " + std::to_string(failures) + ", first lane " +
                       std::to_string(first_bad) + '\n');
}

void test_color_cube() {
    std::vector<Pixel> pixels;
    for (int r = 0; r <= 255; r += 17)
        for (int g = 0; g <= 255; g += 17)
            for (int b = 0; b <= 255; b += 17)
                pixels.push_back({static_cast<uint8>(r), static_cast<uint8>(g), static_cast<uint8>(b)});
    std::vector<Group> groups;
    for (size_t i = 0; i < pixels.size(); i += kPixels) {
        Group g;
        for (size_t k = 0; k < kPixels; ++k) g[k] = pixels[(i + k) % pixels.size()];
        groups.push_back(g);
    }
    check_many_groups("block conversion of a 16x16x16 grid of the RGB cube", groups);
}

void test_cube_corners_and_edges() {
    std::vector<Group> groups;
    const uint8 levels[] = {0, 1, 127, 128, 254, 255};
    std::vector<Pixel> pixels;
    for (uint8 r : levels)
        for (uint8 g : levels)
            for (uint8 b : levels) pixels.push_back({r, g, b});
    for (size_t i = 0; i < pixels.size(); i += kPixels) {
        Group group;
        for (size_t k = 0; k < kPixels; ++k) group[k] = pixels[(i + k) % pixels.size()];
        groups.push_back(group);
    }
    check_many_groups("block conversion of all combinations of boundary levels 0, 1, 127, 128, 254, 255", groups);
}

void test_random_groups() {
    Lcg rng(2025);
    std::vector<Group> groups;
    for (int i = 0; i < 2000; ++i) {
        Group g;
        for (auto& p : g) p = {rng.byte(), rng.byte(), rng.byte()};
        groups.push_back(g);
    }
    check_many_groups("block conversion of 2000 random groups of 32 pixels", groups);
}

void test_y_block_to_ycc() {
    Lcg rng(31);
    int failures = 0;
    for (int i = 0; i < 500; ++i) {
        Plane y;
        for (auto& v : y) v = rng.byte();
        const Ycc actual = run_y_to_ycc(y);
        Plane c;
        c.fill(128);
        if (actual.y != y || actual.cb != c || actual.cr != c) ++failures;
    }
    unit_tests::report("block Y to YCC keeps Y and sets Cb = Cr = 128 for 500 random groups", failures == 0,
                       "  failing groups: " + std::to_string(failures) + '\n');

    Plane zeros{};
    Plane full;
    full.fill(255);
    Plane c;
    c.fill(128);
    const Ycc z = run_y_to_ycc(zeros);
    const Ycc f = run_y_to_ycc(full);
    unit_tests::report("block Y to YCC works for all-zero and all-255 input",
                       z.y == zeros && z.cb == c && z.cr == c && f.y == full && f.cb == c && f.cr == c);
}

void test_repeatable() {
    Lcg rng(99);
    Group a;
    for (auto& p : a) p = {rng.byte(), rng.byte(), rng.byte()};
    Group other;
    for (auto& p : other) p = {rng.byte(), rng.byte(), rng.byte()};
    const Ycc first = run_rgb_to_ycc(a);
    (void)run_rgb_to_ycc(other);
    const Ycc second = run_rgb_to_ycc(a);
    unit_tests::report("block RGB to YCC gives the same result for the same input on repeated calls",
                       equal(first, second));
}

}

namespace unit_tests {

void run_block_color_transform_tests() {
    if (__riscv_vsetvlmax_e8m1() < kPixels) {
        skip("block color transform tests", "need a vector length of at least 256 bits (32 bytes per u8m1 register), have " +
             std::to_string(__riscv_vsetvlmax_e8m1()) + " bytes");
        return;
    }
    test_known_colors();
    test_gray_levels();
    test_mixed_group();
    test_lane_independence();
    test_color_cube();
    test_cube_corners_and_edges();
    test_random_groups();
    test_y_block_to_ycc();
    test_repeatable();
}

}