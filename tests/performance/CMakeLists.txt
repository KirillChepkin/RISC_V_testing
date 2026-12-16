add_executable(
    vector_ct_dct
    test_vector_ct_dct.cpp
)

add_executable(
    scalar_ct_dct
    test_scalar_ct_dct.cpp
)

target_link_libraries(
    vector_ct_dct PRIVATE
    rvv_jpge
)

target_link_libraries(
    scalar_ct_dct PRIVATE
    reference_jpge
)

add_test(
    NAME vector_ct_dct
    COMMAND perf stat -e cycles $<TARGET_FILE:vector_ct_dct>
)

add_test(
    NAME scalar_ct_dct
    COMMAND perf stat -e cycles $<TARGET_FILE:scalar_ct_dct>
)

add_test(
    NAME vector_input_data_generation
    COMMAND perf stat -e cycles $<TARGET_FILE:vector_ct_dct> --input-only
)

add_test(
    NAME scalar_input_data_generation
    COMMAND perf stat -e cycles $<TARGET_FILE:vector_ct_dct> --input-only
)