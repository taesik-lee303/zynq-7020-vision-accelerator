#pragma once
#include <stdint.h>
#include <hls_stream.h>
#include <ap_int.h>
#include <ap_axi_sdata.h>
#include <ap_fixed.h>

// FINN NPU 상수 정의
constexpr int BLOCK_SIZE = 16;        // 입력 블록 크기
constexpr int CH_IN = 3;              // 입력 채널 (3채널)
constexpr int CH_OUT = 1;             // 출력 채널 (1채널)
constexpr int NUM_FILTERS = 16;       // 첫 번째 레이어 필터 수
constexpr int NUM_FILTERS2 = 16;      // 두 번째 레이어 필터 수
constexpr int NUM_FILTERS3 = 1;       // 세 번째 레이어 필터 수

// 양자화 설정
constexpr int W_BITS = 2;             // Weight 비트폭 (INT2)
constexpr int A_BITS = 8;             // Activation 비트폭 (INT8)
constexpr int ACC_BITS = 16;          // Accumulator 비트폭

// 데이터 타입 정의
using pixel_t = ap_uint<8>;
using weight_t = ap_int<W_BITS>;
using act_t = ap_int<A_BITS>;
using acc_t = ap_int<ACC_BITS>;

// AXI4-Stream 인터페이스
using axis_in_t = ap_axiu<CH_IN*8, 0, 0, 0>;   // 3채널 × 8bit = 24bit
using axis_out_t = ap_axiu<CH_OUT*8, 0, 0, 0>;  // 1채널 × 8bit = 8bit

// AXI4-Lite 제어 레지스터 구조체
struct finn_ctrl_t {
    ap_uint<1> start;
    ap_uint<1> reset;
    ap_uint<32> block_count;
    ap_uint<1> done;
};

// Top 함수 선언
void finn_npu_top(
    hls::stream<axis_in_t>& input_stream,
    hls::stream<axis_out_t>& output_stream,
    volatile finn_ctrl_t* ctrl_regs
);
