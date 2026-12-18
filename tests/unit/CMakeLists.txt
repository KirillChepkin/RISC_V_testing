add_executable(
    unit_tests
    main.cpp
    test_jpge_color_transform.cpp
    test_jpge_forward_dct.cpp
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

add_test(
    NAME jpge_color_transform
    COMMAND unit_tests color
)

add_test(
    NAME jpge_forward_dct
    COMMAND unit_tests dct
)

# include(GoogleTest)
# gtest_discover_tests(unit_tests)