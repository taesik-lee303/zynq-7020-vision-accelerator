#pragma once
#include <stdint.h>
#include <hls_stream.h>
#include <ap_int.h>
#include <ap_axi_sdata.h>

// motion_estimation.hpp
#define FAST_COSIM

#ifdef FAST_COSIM
constexpr int IMG_W        = 320;
constexpr int IMG_H        = 240;      // 320Ã—240 ?•´?ƒ?„ë¡? ë³?ê²?
// constexpr int IMG_H_VALID  = 240;   // IMG_H?? ?™?¼?•˜ë¯?ë¡? ? œê±?
constexpr int SEARCH_RANGE = 4;
#else
constexpr int IMG_W        = 1280;
constexpr int IMG_H        = 720;    // 720 is already multiple of BLOCK_SIZE (16)
constexpr int IMG_H_VALID  = 720;   // actual valid lines
constexpr int SEARCH_RANGE = 16;     // Â±16
#endif

constexpr int BLOCK_SIZE   = 16;
constexpr int SEARCH_WIN   = 2*SEARCH_RANGE + BLOCK_SIZE;

using pixel_t   = ap_uint<8>;
using sad_t     = ap_uint<20>;
using mv_t      = ap_int<6>;

struct me_result_t {
    mv_t mv_x;
    mv_t mv_y;
    sad_t sad;
};

// AXI4-Stream ?ï¿½ï¿½ï¿?????: 8ë¹„íŠ¸ ?ï¿½ï¿½?? / 32ë¹„íŠ¸ ê²°ê³¼
using axis_pixel_t = ap_axiu<8,0,0,0>;
using axis_res_t   = ap_axiu<32,0,0,0>;

// AXI-Lite ?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½ï¿??????ï¿½ï¿½?ï¿½ï¿½ êµ¬ì¡° (?ï¿½ï¿½?ï¿½ï¿½)
struct ctrl_reg_t {
    ap_uint<1> start;
    ap_uint<1> reset;
    ap_uint<20> threshold;
    ap_uint<32> block_cnt;   // ì¶œë ¥ ë¸”ë¡ ?ï¿½ï¿½
    ap_uint<1> done;
};

// Top ?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½
void motion_estimation_top(
    hls::stream<axis_pixel_t>& cur_stream,
    hls::stream<axis_pixel_t>& ref_stream,
    hls::stream<axis_res_t>&  res_stream,
    volatile ctrl_reg_t*      ctrl_regs
);
