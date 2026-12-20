#include <riscv_vector.h>
#include <cstdint>

#ifndef RVV_JPEG_ENCODER_H
#define RVV_JPEG_ENCODER_H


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
        size_t vl,
        vuint8m1_t* r_group,
        vuint8m1_t* g_group,
        vuint8m1_t* b_group
      );
      void load_and_convert_RGB_group(
        const uint8* pSrc,
        vuint8m1_t* y_group,
        vuint8m1_t* cb_group,
        vuint8m1_t* cr_group
      );
      void insert_component_pair(
        vuint8m1_t component,
        size_t pair_index,
        vuint8m2_t* block_left,
        vuint8m2_t* block_right
      );
      void process_mcu_row_pair(
          const uint8* row0,
          const uint8* row1,
          size_t pair_index,
          vuint8m2_t* y_left,
          vuint8m2_t* y_right,
          vuint8m2_t* cb_left,
          vuint8m2_t* cb_right,
          vuint8m2_t* cr_left,
          vuint8m2_t* cr_right
      );
      void process_mcu_blocks(
        const uint8* mcu_src,
        size_t src_stride,
        vuint8m2_t* y1_result,
        vuint8m2_t* y2_result,
        vuint8m2_t* y3_result,
        vuint8m2_t* y4_result,
        vuint8m2_t* cb_result,
        vuint8m2_t* cr_result
      );
      void transform_block(
        vuint8m2_t block,
        int32* result
      );
      void process_mcu(
        const uint8* mcu_src,
        size_t src_stride,
        int32* y1_result,
        int32* y2_result,
        int32* y3_result,
        int32* y4_result,
        int32* cb_result,
        int32* cr_result
      );
    public:
      void process_mcu_with_y_for_test(
        const uint8* mcu_src,
        size_t src_stride,
        vuint8m2_t* y1_result,
        vuint8m2_t* y2_result,
        vuint8m2_t* y3_result,
        vuint8m2_t* y4_result,
        vuint8m2_t* cb_result,
        vuint8m2_t* cr_result
      ) {
        process_mcu_blocks(
          mcu_src, src_stride,
          y1_result, y2_result, y3_result, y4_result,
          cb_result, cr_result
        );
      }
      void process_mcu_with_dct_for_test(
        const uint8* mcu_src,
        size_t src_stride,
        int32* y1_result,
        int32* y2_result,
        int32* y3_result,
        int32* y4_result,
        int32* cb_result,
        int32* cr_result
      ) {
        process_mcu(
          mcu_src, src_stride,
          y1_result, y2_result, y3_result, y4_result,
          cb_result, cr_result
        );
      }
      void compute_quant_table(int32 *pDst, int32 *pSrc, int32 quality);
      void convert_RGB_block_to_YCC(
        vuint8m1_t r_group, vuint8m1_t g_group, vuint8m1_t b_group,
        vuint8m1_t *y_group, vuint8m1_t *cb_group, vuint8m1_t *cr_group);
      void convert_RGB_block_to_Y(vuint8m1_t r_group, vuint8m1_t g_group, vuint8m1_t b_group, vuint8m1_t *y_group);
      void convert_Y_block_to_YCC(vuint8m1_t y_in_group, vuint8m1_t *y_out_group, vuint8m1_t *cb_group, vuint8m1_t *cr_group);
      };
  class jpeg_compressor {
    private:
      vuint8m2_t subsample_block_H1V2(vuint8m2_t block, size_t y, size_t vl);
      vuint8m2_t subsample_block_H2V2(vuint8m2_t block, size_t y, size_t vl);
    public:
      void subsample_and_merge_H2V2(vuint8m2_t block1, vuint8m2_t block2, vuint8m2_t block3, vuint8m2_t block4, vuint8m2_t* result);
      void subsample_and_merge_H1V2(vuint8m2_t block1, vuint8m2_t block2, vuint8m2_t* result);
  };
}

#endif