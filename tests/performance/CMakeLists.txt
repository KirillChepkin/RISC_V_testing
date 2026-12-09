add_executable(
    ct_dct
    test_ct_dct.cpp)

target_link_libraries(
    ct_dct PRIVATE
    rvv_jpge
)

add_test(
    NAME test_ct_dct
    COMMAND unit_tests
)