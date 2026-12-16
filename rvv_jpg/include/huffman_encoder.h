#ifndef HUFFMAN_ENCODER
#define HUFFMAN_ENCODER


namespace rvv_jpge {
class huffman_encoder {
    public:
    void code_block(const int16_t* coefficients, int component_num);
    const params &get_params() const { return m_params; }
    uint get_total_passes() const { return m_params.m_two_pass_flag ? 2 : 1; }
    inline unsigned int get_cur_pass() { return m_pass_num; }
    void put_bits(unsigned int bits, unsigned int len);
    void flush_output_buffer();

    private:
    params m_params;
    int16_t m_coefficient_array[64];
    int16_t m_coefficient_array[64];
    unsigned int m_huff_codes[4][256];
    uint8_t m_huff_code_sizes[4][256];
    uint8_t m_huff_bits[4][17];
    uint8_t m_huff_val[4][256];
    int m_last_dc_val[3];
    enum { JPGE_OUT_BUF_SIZE = 2048 };
    uint32_t m_huff_count[4][256];
    uint32_t m_bit_buffer;
    unsigned int m_bits_in;
    uint32_t m_bit_buffer;
    unsigned int m_bits_in;
    uint8_t m_pass_num;


    void optimize_huffman_table(int table_num, int table_len);
    void compute_huffman_table(unsigned int *codes, uint8_t *code_sizes, uint8_t *bits, uint8_t *val);
    void compute_quant_table(int32_t *dst, int16_t *src);
    void adjust_quant_table(int32_t *dst, int32_t *src);
    void first_pass_init();
    bool second_pass_init();
    void code_coefficients_pass_one(int component_num);
    void code_coefficients_pass_two(int component_num);
}
}

#endif