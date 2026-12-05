#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef VECTOR

#include <riscv_vector.h>
#include "jpge_block_color_transform.h"

// #include "../../rvv_jpg/src/jpge/jpge_block_color_transform.cpp"

#else

#include "jpge_color_transform.h"

// #include "../../reference/src/jpge/jpge_color_transform.cpp"

#endif

constexpr int PIXELS = 32;
constexpr int ITERATIONS = 1000000;

volatile std::uint64_t checksum_sink = 0;

std::uint64_t calculate_checksum(
    const std::array<std::uint8_t, PIXELS * 3>& data)
{
    std::uint64_t result = 0;

    for (std::uint8_t value : data) {
        result = result * 31 + value;
    }

    return result;
}

int main()
{
    // One half of an 8x8 RGB block: 32 pixels.
    std::array<std::uint8_t, PIXELS * 3> rgb{};
    std::array<std::uint8_t, PIXELS * 3> selected_output{};

    // Generate deterministic input.
    for (int i = 0; i < PIXELS; ++i) {
        rgb[i * 3 + 0] = static_cast<std::uint8_t>((i * 17 + 31) % 256);
        rgb[i * 3 + 1] = static_cast<std::uint8_t>((i * 29 + 73) % 256);
        rgb[i * 3 + 2] = static_cast<std::uint8_t>((i * 43 + 19) % 256);
    }

#ifdef VECTOR

    // Prepare planar input for the RVV implementation.
    std::array<std::uint8_t, PIXELS> r{};
    std::array<std::uint8_t, PIXELS> g{};
    std::array<std::uint8_t, PIXELS> b{};

    for (int i = 0; i < PIXELS; ++i) {
        r[i] = rgb[i * 3 + 0];
        g[i] = rgb[i * 3 + 1];
        b[i] = rgb[i * 3 + 2];
    }

    const std::size_t vl = __riscv_vsetvl_e8m1(PIXELS);

    if (vl != PIXELS) {
        std::fprintf(stderr, "RVV vector length is insufficient\n");
        return EXIT_FAILURE;
    }

    const vuint8m1_t r_group = __riscv_vle8_v_u8m1(r.data(), vl);
    const vuint8m1_t g_group = __riscv_vle8_v_u8m1(g.data(), vl);
    const vuint8m1_t b_group = __riscv_vle8_v_u8m1(b.data(), vl);

    vuint8m1_t y_group;
    vuint8m1_t cb_group;
    vuint8m1_t cr_group;

    // Run the RVV conversion repeatedly.
    for (int i = 0; i < ITERATIONS; ++i) {
        rvv_jpge::jpeg_encoder::convert_RGB_block_to_YCC(
            r_group,
            g_group,
            b_group,
            &y_group,
            &cb_group,
            &cr_group);

        // Prevent the compiler from eliminating repeated output writes.
        asm volatile("" ::: "memory");
    }

    // Store the final vector results.
    std::array<std::uint8_t, PIXELS> y{};
    std::array<std::uint8_t, PIXELS> cb{};
    std::array<std::uint8_t, PIXELS> cr{};

    __riscv_vse8_v_u8m1(y.data(), y_group, vl);
    __riscv_vse8_v_u8m1(cb.data(), cb_group, vl);
    __riscv_vse8_v_u8m1(cr.data(), cr_group, vl);

    // Reconstruct interleaved YCbCr output.
    for (int i = 0; i < PIXELS; ++i) {
        selected_output[i * 3 + 0] = y[i];
        selected_output[i * 3 + 1] = cb[i];
        selected_output[i * 3 + 2] = cr[i];
    }

    // Calculate the scalar reference output for verification.
    std::array<std::uint8_t, PIXELS * 3> scalar_output{};

    jpge::RGB_to_YCC(
        scalar_output.data(),
        rgb.data(),
        PIXELS);

    // Compare the results.
    bool equal = true;

    for (int i = 0; i < PIXELS * 3; ++i) {
        if (selected_output[i] != scalar_output[i]) {
            std::printf(
                "Mismatch at byte %d: RVV=%u, scalar=%u\n",
                i,
                selected_output[i],
                scalar_output[i]);

            equal = false;
        }
    }

    if (!equal) {
        std::printf("Output verification FAILED\n");
        return EXIT_FAILURE;
    }

    std::printf("Output verification PASSED\n");

#else

    // Run the original scalar conversion repeatedly.
    for (int i = 0; i < ITERATIONS; ++i) {
        jpge::RGB_to_YCC(
            selected_output.data(),
            rgb.data(),
            PIXELS);

        // Prevent the compiler from eliminating repeated output writes.
        asm volatile("" ::: "memory");
    }

#endif

    // Keep the final result observable.
    checksum_sink = calculate_checksum(selected_output);

    std::printf("Checksum: %llu\n",
        static_cast<unsigned long long>(checksum_sink));

    // Print the converted pixels.
    for (int i = 0; i < PIXELS; ++i) {
        std::printf(
            "%3u %3u %3u\n",
            selected_output[i * 3 + 0],
            selected_output[i * 3 + 1],
            selected_output[i * 3 + 2]);
    }

    return EXIT_SUCCESS;
}
