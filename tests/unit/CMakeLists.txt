add_executable(
    unit_tests
    test_jpge_color_transform.cpp
)

target_link_libraries(
    unit_tests PRIVATE
    rvv_jpge
)

add_test(
    NAME jpge_color_transform
    COMMAND unit_tests
)


# Scalar, vector and register-only DCT comparison.
add_executable(
    test_dct
    test_dct.cpp
)

target_include_directories(
    test_dct BEFORE PRIVATE
    ${PROJECT_SOURCE_DIR}/reference/include
)

target_link_libraries(
    test_dct PRIVATE
    reference_jpge
    rvv_jpge
)

add_test(
    NAME dct
    COMMAND test_dct
)


# MCU RGB -> YCbCr and H2V2 subsampling.
add_executable(
    test_mcu
    test_mcu.cpp
)

target_link_libraries(
    test_mcu PRIVATE
    rvv_jpge
)

add_test(
    NAME mcu
    COMMAND test_mcu
)


# H2V2 chroma block merging.
add_executable(
    test_merge
    test_merge.cpp
)

target_link_libraries(
    test_merge PRIVATE
    rvv_jpge
)

add_test(
    NAME merge
    COMMAND test_merge
)


# Integrated MCU -> DCT pipeline.
add_executable(
    test_mcu_dct
    test_mcu_dct.cpp
)

target_link_libraries(
    test_mcu_dct PRIVATE
    rvv_jpge
    reference_jpge
)

add_test(
    NAME mcu_dct
    COMMAND test_mcu_dct
)