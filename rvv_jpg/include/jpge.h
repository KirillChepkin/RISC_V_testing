#include <riscv_vector.h>
#include <cstdint>

#ifndef JPEG_ENCODER_H
#define JPEG_ENCODER_H


using uint8  = std::uint8_t;
using int16  = std::int16_t;
using int32  = std::int32_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint   = unsigned int;

namespace rvv_jpge {
  
  class jpeg_encoder {
    private:
      int32 m_quantization_tables[2][64];
      void load_RGB_group(
        const uint8* pSrc,
        vuint8m1_t* r_group,
        vuint8m1_t* g_group,
        vuint8m1_t* b_group
      );
      void convert_RGB_block_to_YCC(
        vuint8m1_t r_group,
        vuint8m1_t g_group,
        vuint8m1_t b_group,
        vuint8m1_t* y_group,
        vuint8m1_t* cb_group,
        vuint8m1_t* cr_group
      );
      void jpeg_encoder::load_RGB_group(
        const uint8* pSrc,
        vuint8m1_t* r_group,
        vuint8m1_t* g_group,
        vuint8m1_t* b_group
      ); 
      void process_mcu();
    public:
      void compute_quant_table(int32 *pDst, int32 *pSrc, int32 quality);
  };
}

#endif