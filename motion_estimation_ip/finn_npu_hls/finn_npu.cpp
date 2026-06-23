#include "finn_npu.hpp"
#include "finn_weights.h"

// ---------------------------------------------------------
// Helper Functions
// ---------------------------------------------------------

// ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ReLU ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½
static act_t quantized_relu(acc_t x) {
#pragma HLS INLINE
    if (x < 0) return 0;
    // INT8 ë²”ìœ„ï¿??? ?ï¿½ï¿½ë¦¬í•‘ (-128 ~ 127)
    if (x > 127) return 127;
    if (x < -128) return -128;
    return (act_t)x;
}

// ---------------------------------------------------------
// Global Weights & Bias Storage (BRAM/URAM mapped)
// ---------------------------------------------------------
static weight_t weights1_global[16][3][3][3];   // conv1: [16][3][3][3]
static acc_t bias1_global[16] = {0};

static weight_t weights2_global[16][16][3][3];  // conv2: [16][16][3][3]
static acc_t bias2_global[16] = {0};

static weight_t weights3_global[1][16][3][3];   // conv3: [1][16][3][3]
static acc_t bias3_global[1] = {0};

// ï¿???ì¤‘ì¹˜ ì´ˆê¸°?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½ (ìµœì´ˆ 1?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½)
static void initialize_weights() {
#pragma HLS INLINE off
    static bool weights_initialized = false;
    if (!weights_initialized) {
        // conv1 ï¿???ì¤‘ì¹˜ ë¡œë“œ
        for (int f = 0; f < 16; ++f) {
            for (int c = 0; c < 3; ++c) {
                for (int ky = 0; ky < 3; ++ky) {
                    for (int kx = 0; kx < 3; ++kx) {
                        int idx = f * 3 * 3 * 3 + c * 3 * 3 + ky * 3 + kx;
                        int8_t w_val = conv1_weight[idx];
                        // INT2 ?ï¿½ï¿½ë¦¬í•‘ (-2 ~ 1)
                        if (w_val > 1) w_val = 1;
                        if (w_val < -2) w_val = -2;
                        weights1_global[f][c][ky][kx] = (weight_t)w_val;
                    }
                }
            }
            bias1_global[f] = (acc_t)(conv1_bias[f] * conv1_weight_scale * 128.0f);
        }
        
        // conv2 ï¿???ì¤‘ì¹˜ ë¡œë“œ
        for (int f = 0; f < 16; ++f) {
            for (int c = 0; c < 16; ++c) {
                for (int ky = 0; ky < 3; ++ky) {
                    for (int kx = 0; kx < 3; ++kx) {
                        int idx = f * 16 * 3 * 3 + c * 3 * 3 + ky * 3 + kx;
                        int8_t w_val = conv2_weight[idx];
                        if (w_val > 1) w_val = 1;
                        if (w_val < -2) w_val = -2;
                        weights2_global[f][c][ky][kx] = (weight_t)w_val;
                    }
                }
            }
            bias2_global[f] = (acc_t)(conv2_bias[f] * conv2_weight_scale * 128.0f);
        }
        
        // conv3 ï¿???ì¤‘ì¹˜ ë¡œë“œ
        for (int c = 0; c < 16; ++c) {
            for (int ky = 0; ky < 3; ++ky) {
                for (int kx = 0; kx < 3; ++kx) {
                    int idx = c * 3 * 3 + ky * 3 + kx;
                    int8_t w_val = conv3_weight[idx];
                    if (w_val > 1) w_val = 1;
                    if (w_val < -2) w_val = -2;
                    weights3_global[0][c][ky][kx] = (weight_t)w_val;
                }
            }
        }
        bias3_global[0] = (acc_t)(conv3_bias[0] * conv3_weight_scale * 128.0f);
        
        weights_initialized = true;
    }
}

// ---------------------------------------------------------
// Convolution Layers (Streaming)
// ---------------------------------------------------------

// Layer 1: 3 ch -> 16 ch
static void conv2d_layer(
    hls::stream<act_t>& in_stream,
    hls::stream<act_t>& out_stream,
    int in_h, int in_w, int out_h, int out_w
) {
#pragma HLS INLINE off
    
    static act_t line_buffer[3][BLOCK_SIZE + 2][3];
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=1
#pragma HLS ARRAY_PARTITION variable=line_buffer cyclic factor=4 dim=2
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=3
    
    for (int y = 0; y < out_h; ++y) {
        for (int x = 0; x < out_w; ++x) {
            
            // ?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?? ?ï¿½ï¿½ï¿??? ï¿??? ?ï¿½ï¿½?ï¿½ï¿½ ë²„í¼ ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½
            if (y < in_h && x < in_w) {
                act_t pixel[3];
                for (int c = 0; c < 3; ++c) {
#pragma HLS PIPELINE II=1
                    pixel[c] = in_stream.read();
                }
                
                for (int c = 0; c < 3; ++c) {
#pragma HLS PIPELINE II=1
                    line_buffer[2][x+1][c] = line_buffer[1][x+1][c];
                    line_buffer[1][x+1][c] = line_buffer[0][x+1][c];
                    line_buffer[0][x+1][c] = pixel[c];
                }
            }
            
            // ì»¨ë³¼ë£¨ì…˜ ?ï¿½ï¿½?ï¿½ï¿½
            for (int f = 0; f < 16; ++f) {
#pragma HLS PIPELINE II=1
                acc_t sum = bias1_global[f];
                
                for (int ky = 0; ky < 3; ++ky) {
                    for (int kx = 0; kx < 3; ++kx) {
                        for (int c = 0; c < 3; ++c) {
                            int py = y + ky;
                            int px = x + kx;
                            
                            act_t pix_val = 0;
                            if (py >= 0 && py < in_h && px >= 0 && px < in_w) {
                                pix_val = line_buffer[2-ky][px+1][c];
                            }
                            sum += (acc_t)pix_val * (acc_t)weights1_global[f][c][ky][kx];
                        }
                    }
                }
                out_stream.write(quantized_relu(sum));
            }
        }
    }
}

// Layer 2: 16 ch -> 16 ch
static void conv2d_layer2(
    hls::stream<act_t>& in_stream,
    hls::stream<act_t>& out_stream,
    int h, int w
) {
#pragma HLS INLINE off
    
    static act_t line_buffer[3][BLOCK_SIZE + 2][16];
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=1
#pragma HLS ARRAY_PARTITION variable=line_buffer cyclic factor=4 dim=2
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=3
    
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            
            act_t pixel[16];
            for (int c = 0; c < 16; ++c) {
#pragma HLS PIPELINE II=1
                pixel[c] = in_stream.read();
            }
            
            for (int c = 0; c < 16; ++c) {
#pragma HLS PIPELINE II=1
                line_buffer[2][x+1][c] = line_buffer[1][x+1][c];
                line_buffer[1][x+1][c] = line_buffer[0][x+1][c];
                line_buffer[0][x+1][c] = pixel[c];
            }
            
            for (int f = 0; f < 16; ++f) {
#pragma HLS PIPELINE II=1
                acc_t sum = bias2_global[f];
                
                for (int ky = 0; ky < 3; ++ky) {
                    for (int kx = 0; kx < 3; ++kx) {
                        for (int c = 0; c < 16; ++c) {
                            int py = y + ky;
                            int px = x + kx;
                            
                            act_t pix_val = 0;
                            if (py >= 0 && py < h && px >= 0 && px < w) {
                                pix_val = line_buffer[2-ky][px+1][c];
                            }
                            sum += (acc_t)pix_val * (acc_t)weights2_global[f][c][ky][kx];
                        }
                    }
                }
                out_stream.write(quantized_relu(sum));
            }
        }
    }
}

// Layer 3: 16 ch -> 1 ch
static void conv2d_layer3(
    hls::stream<act_t>& in_stream,
    hls::stream<act_t>& out_stream,
    int h, int w
) {
#pragma HLS INLINE off
    
    static act_t line_buffer[3][BLOCK_SIZE + 2][16];
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=1
#pragma HLS ARRAY_PARTITION variable=line_buffer cyclic factor=4 dim=2
#pragma HLS ARRAY_PARTITION variable=line_buffer complete dim=3
    
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            
            act_t pixel[16];
            for (int c = 0; c < 16; ++c) {
#pragma HLS PIPELINE II=1
                pixel[c] = in_stream.read();
            }
            
            for (int c = 0; c < 16; ++c) {
#pragma HLS PIPELINE II=1
                line_buffer[2][x+1][c] = line_buffer[1][x+1][c];
                line_buffer[1][x+1][c] = line_buffer[0][x+1][c];
                line_buffer[0][x+1][c] = pixel[c];
            }
            
            acc_t sum = bias3_global[0];
            for (int ky = 0; ky < 3; ++ky) {
                for (int kx = 0; kx < 3; ++kx) {
                    for (int c = 0; c < 16; ++c) {
                        int py = y + ky;
                        int px = x + kx;
                        act_t pix_val = 0;
                        if (py >= 0 && py < h && px >= 0 && px < w) {
                            pix_val = line_buffer[2-ky][px+1][c];
                        }
                        sum += (acc_t)pix_val * (acc_t)weights3_global[0][c][ky][kx];
                    }
                }
            }
            out_stream.write(quantized_relu(sum));
        }
    }
}

// ---------------------------------------------------------
// Stream Adapters
// ---------------------------------------------------------

static void input_conversion(
    hls::stream<axis_in_t>& input_stream,
    hls::stream<act_t>& stream1
) {
#pragma HLS INLINE off
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
            axis_in_t in_pkt = input_stream.read();
            
            // 24bit ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½(3ì±„ë„ x 8bit)?ï¿½ï¿½?ï¿½ï¿½ ì±„ë„ ë¶„ë¦¬ ï¿??? ?ï¿½ï¿½ê·œí™”
            for (int c = 0; c < CH_IN; ++c) {
#pragma HLS PIPELINE II=1
                ap_uint<8> pixel = (in_pkt.data >> (c * 8)) & 0xFF;
                // ?ï¿½ï¿½ê·œí™” (0~255 -> -128~127)
                act_t norm_pixel = (act_t)((int)pixel - 128);
                stream1.write(norm_pixel);
            }
        }
    }
}

static void output_conversion(
    hls::stream<act_t>& stream_out,
    hls::stream<axis_out_t>& output_stream,
    bool is_last_block
) {
#pragma HLS INLINE off
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
            axis_out_t out_pkt;
            act_t pixel = stream_out.read();
            
            // ?ï¿½ï¿½?ï¿½ï¿½ê·œí™” (-128~127 -> 0~255)
            ap_uint<8> out_pixel = (ap_uint<8>)((int)pixel + 128);
            
            out_pkt.data = (ap_uint<8>)out_pixel;
            out_pkt.keep = 0x1;
            // ë§ˆì?ë§? ë¸”ë¡?˜ ë§ˆì?ë§? ?”½???¼ ?•Œë§? TLAST ?„¤? •
            out_pkt.last = (is_last_block && y == BLOCK_SIZE-1 && x == BLOCK_SIZE-1);
            output_stream.write(out_pkt);
        }
    }
}

// ---------------------------------------------------------
// Dataflow Region
// ---------------------------------------------------------
static void finn_npu_dataflow(
    hls::stream<axis_in_t>& input_stream,
    hls::stream<axis_out_t>& output_stream,
    bool is_last_block
) {
#pragma HLS DATAFLOW
    
    hls::stream<act_t> stream1, stream2, stream3, stream4;
#pragma HLS STREAM variable=stream1 depth=1024
#pragma HLS STREAM variable=stream2 depth=1024
#pragma HLS STREAM variable=stream3 depth=1024
#pragma HLS STREAM variable=stream4 depth=1024

    // Processing Pipeline
    input_conversion(input_stream, stream1);
    
    conv2d_layer(stream1, stream2, 
                 BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE);
                 
    conv2d_layer2(stream2, stream3, 
                   BLOCK_SIZE, BLOCK_SIZE);
                   
    conv2d_layer3(stream3, stream4, 
                   BLOCK_SIZE, BLOCK_SIZE);
    
    output_conversion(stream4, output_stream, is_last_block);
}

// ---------------------------------------------------------
// Top Function
// ---------------------------------------------------------
void finn_npu_top(
    hls::stream<axis_in_t>& input_stream,
    hls::stream<axis_out_t>& output_stream,
    volatile finn_ctrl_t* ctrl_regs
) {
#pragma HLS INTERFACE axis port=input_stream
#pragma HLS INTERFACE axis port=output_stream
    // ì¤‘ìš”: ëª¨ë“  AXI-Lite ?ï¿½ï¿½?ï¿½ï¿½ï¿??? 'CTRL' ë²ˆë“¤ï¿??? ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ë¶„ë¦¬ ë°©ï¿½?
#pragma HLS INTERFACE s_axilite port=ctrl_regs bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return    bundle=CTRL
    
    // ?ï¿½ï¿½ï¿??? ?ï¿½ï¿½?ï¿½ï¿½ï¿??? ì´ˆê¸°?ï¿½ï¿½
    ctrl_regs->done = 0;
    
    // ï¿???ì¤‘ì¹˜ ì´ˆê¸°?ï¿½ï¿½ (ìµœì´ˆ 1?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½)
    initialize_weights();

    // DMA Streaming?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½ ë°˜ë³µ ì²˜ë¦¬ ë£¨í”„
    // SW?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ë¸”ë¡ ê°œìˆ˜ë§Œí¼ ?ï¿½ï¿½?ï¿½ï¿½ ì²˜ë¦¬?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½ï¿??(Starvation) ë°©ï¿½?
    // block_countï¿?? 0?ï¿½ï¿½ï¿?? ìµœì†Œ 1?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½
    // volatile ?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½?ï¿½ï¿½ ê°’ì„ ?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½ ï¿???ï¿½ï¿½ ?ï¿½ï¿½?ï¿½ï¿½
    ap_uint<32> block_count_val = ctrl_regs->block_count;
    unsigned int count = block_count_val.to_uint();
    if (count == 0) count = 1;

    for (unsigned int i = 0; i < count; i++) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=300
        // ë§ˆì?ë§? ë¸”ë¡?¸ì§? ?™•?¸
        bool is_last_block = (i == count - 1);
        finn_npu_dataflow(input_stream, output_stream, is_last_block);
    }
    
    // ì²˜ë¦¬ ?ï¿½ï¿½ï¿??? ?ï¿½ï¿½?ï¿½ï¿½ï¿??? ?ï¿½ï¿½?ï¿½ï¿½
    ctrl_regs->done = 1;
}