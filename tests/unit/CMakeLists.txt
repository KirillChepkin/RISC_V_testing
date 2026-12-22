# add_executable(
#     unit_tests
#     test_jpge_color_transform.cpp
# )

# target_link_libraries(
#     unit_tests PRIVATE
#     rvv_jpge
# )

# add_test(
#     NAME jpge_color_transform
#     COMMAND unit_tests
# )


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
















add_executable(
    unit_tests
    main.cpp
    test_jpge_color_transform.cpp
    test_jpge_forward_dct.cpp
    test_jpge_compute_quant_table.cpp
    test_jpge_register_only_forward_dct.cpp
)

target_include_directories(
    unit_tests PRIVATE
    ${PROJECT_SOURCE_DIR}/rvv_jpg/src/jpge
)

target_link_libraries(
    unit_tests PRIVATE
    rvv_jpge
    # GTest
)

# jpge_block_color_transform.cpp and block_subsampling.cpp both define the global variable rvv_jpge::zero,
# so the tests that use them cannot be linked into one executable. Each gets its own.
add_executable(
    unit_tests_block_color
    main_block_color.cpp
    test_jpge_block_color_transform.cpp
)

target_link_libraries(
    unit_tests_block_color PRIVATE
    rvv_jpge
)

add_executable(
    unit_tests_block_subsampling
    main_block_subsampling.cpp
    test_jpge_block_subsampling.cpp
)

target_link_libraries(
    unit_tests_block_subsampling PRIVATE
    rvv_jpge
)

# add_test(
#     NAME jpge_color_transform
#     COMMAND unit_tests color
# )

# add_test(
#     NAME jpge_forward_dct
#     COMMAND unit_tests dct
# )

# add_test(
#     NAME jpge_quant_table
#     COMMAND unit_tests quant
# )

# add_test(
#     NAME jpge_register_only_forward_dct
#     COMMAND unit_tests dct_regs
# )

# add_test(
#     NAME jpge_block_color_transform
#     COMMAND unit_tests_block_color
# )

# add_test(
#     NAME jpge_block_subsampling
#     COMMAND unit_tests_block_subsampling
# )

add_test(
    NAME jpge_forward_dct
    COMMAND unit_tests dct
)

add_test(
    NAME jpge_quant_table
    COMMAND unit_tests quant
)

add_test(
    NAME jpge_register_only_forward_dct
    COMMAND unit_tests dct_regs
)

add_test(
    NAME jpge_block_color_transform
    COMMAND unit_tests_block_color
)

# add_test(
#     NAME jpge_block_subsampling
#     COMMAND unit_tests_block_subsampling
# )