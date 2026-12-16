#ifndef JPEG_WRITER
#define JPEG_WRITER

namespace rvv_jpge {
class jpeg_writer {
    public:
    bool jpg_open(int p_x_res, int p_y_res, int src_channels);
    void flush_output_buffer();
    private:
    output_stream *m_pStream;
    params m_params;
    uint8_t m_num_components;
    uint8_t m_out_buf[JPGE_OUT_BUF_SIZE];
    uint8_t m_comp_h_samp[3], m_comp_v_samp[3];
    int32 m_quantization_tables[2][64];
    uint8_t *m_pOut_buf;
    unsigned int m_out_buf_left;
    bool m_all_stream_writes_succeeded;

    

    void emit_byte(uint8_t i);
    void emit_word(unsigned int i);
    void emit_marker(int marker);
    void emit_jfif_app0();
    void emit_dqt();
    void emit_sof();
    void emit_dht(uint8_t *bits, uint8_t *val, int index, bool ac_flag);
    void emit_dhts();
    void emit_sos();
    void emit_markers();
}
}

#endif