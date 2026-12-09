g++ -O3 -DNDEBUG -std=c++20 \
    main.cpp \
    -I "../../reference/include"
    -o color_transform_scalar


g++ -O3 -DNDEBUG -std=gnu++20 \
    -march=rv64gcv -mabi=lp64d -DVECTOR \
    main.cpp \
    jpge_register_only_forward_dct.cpp \
    -o color_transform_vector

perf stat -e cycles:u ./color_transform_scalar
perf stat -e cycles:u ./color_transform_vector