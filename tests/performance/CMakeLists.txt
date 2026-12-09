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
    reference
)

add_test(
    NAME test_vector_ct_dct
    COMMAND perf stat -e cycles $<TARGET_FILE:test_vector_ct_dct>
)

add_test(
    NAME test_scalar_ct_dct
    COMMAND perf stat -e cycles $<TARGET_FILE:test_scalar_ct_dct>
)