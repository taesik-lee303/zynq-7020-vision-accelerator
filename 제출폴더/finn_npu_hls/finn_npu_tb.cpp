#include "finn_npu.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>

// 테스트 데이터 생성
static void generate_test_block(uint8_t* block, int channels) {
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
            for (int c = 0; c < channels; ++c) {
                int idx = (y * BLOCK_SIZE + x) * channels + c;
                // 간단한 패턴 생성
                block[idx] = ((x + y) % 256);
            }
        }
    }
}

int main() {
    hls::stream<axis_in_t> input_stream;
    hls::stream<axis_out_t> output_stream;
    finn_ctrl_t ctrl_regs = {1, 0, 0, 0};

    // 테스트 블록 생성 (6채널: 현재 블록 3 + Inter 결과 3)
    uint8_t* input_block = (uint8_t*)malloc(BLOCK_SIZE * BLOCK_SIZE * CH_IN);
    generate_test_block(input_block, CH_IN);

    // 입력 스트림에 데이터 쓰기
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
            axis_in_t in_pkt;
            ap_uint<48> in_data = 0;
            
            for (int c = 0; c < CH_IN; ++c) {
                int idx = (y * BLOCK_SIZE + x) * CH_IN + c;
                in_data |= ((ap_uint<48>)input_block[idx]) << (c * 8);
            }
            
            in_pkt.data = in_data;
            in_pkt.keep = 0xF;  // 6바이트
            in_pkt.last = (y == BLOCK_SIZE-1 && x == BLOCK_SIZE-1);
            input_stream.write(in_pkt);
        }
    }

    // FINN NPU 실행
    finn_npu_top(input_stream, output_stream, &ctrl_regs);

    // 결과 읽기
    int pixel_count = 0;
    while (!output_stream.empty()) {
        axis_out_t out_pkt = output_stream.read();
        ap_uint<24> data = out_pkt.data;
        
        uint8_t r = (data >> 0) & 0xFF;
        uint8_t g = (data >> 8) & 0xFF;
        uint8_t b = (data >> 16) & 0xFF;
        
        if (pixel_count < 5) {
            printf("[Pixel %d] R=%d, G=%d, B=%d\n", pixel_count, r, g, b);
        }
        pixel_count++;
    }

    printf("Total output pixels: %d (expected: %d)\n", 
           pixel_count, BLOCK_SIZE * BLOCK_SIZE);
    printf("Done flag: %d\n", (int)ctrl_regs.done);

    free(input_block);
    return 0;
}

