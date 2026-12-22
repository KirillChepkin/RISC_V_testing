add_compile_options(-O0)


add_executable(
    vector_ct_dct
    test_vector_ct_dct.cpp
)

add_executable(
    scalar_ct_dct
    test_scalar_ct_dct.cpp
)

add_executable(
    vwaddu_twice
    test_vwadd.cpp
)




target_link_libraries(
    vwaddu_twice PRIVATE
    rvv_options
)
target_link_libraries(
    vector_ct_dct PRIVATE
    rvv_options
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
    NAME vector_ct_dct_input_data_generation
    COMMAND perf stat -e cycles $<TARGET_FILE:vector_ct_dct> --input-only
)

add_test(
    NAME scalar_ct_dct_input_data_generation
    COMMAND perf stat -e cycles $<TARGET_FILE:scalar_ct_dct> --input-only
)





add_test(
    NAME vwaddu_m1_total_with_iterations
    COMMAND bash -c 
            "perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-total 100 &&
            perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-total 1000 &&
            perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-total 10000 &&
            perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-total 100000"
)






add_test(
    NAME vwaddu_m1_total
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-total
)

add_test(
    NAME vwaddu_m1_overhead
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-m1-overhead
)

add_test(
    NAME vwaddu_m1_zero_filling_overhead
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --m1-zero-filling-overhead
)

add_test(
    NAME vwaddu_m1_only_loop
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --only-loop
)







add_test(
    NAME vwaddu_mf4_total
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-mf4-total
)

add_test(
    NAME vwaddu_mf4_overhead
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --vwaddu-mf4-overhead
)

add_test(
    NAME vwaddu_mf4_zero_filling_overhead
    COMMAND perf stat -e cycles $<TARGET_FILE:vwaddu_twice> --mf4-zero-filling-overhead
)