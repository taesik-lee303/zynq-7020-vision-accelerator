#include "motion_estimation.hpp"

static void load_search_window(
    pixel_t ref[SEARCH_WIN][SEARCH_WIN],
    hls::stream<axis_pixel_t>& ref_stream)
{
#pragma HLS INLINE off
    for (int y = 0; y < SEARCH_WIN; ++y) {
        for (int x = 0; x < SEARCH_WIN; ++x) {
#pragma HLS PIPELINE II=1
            axis_pixel_t pkt = ref_stream.read();
            ref[y][x] = pkt.data;
        }
    }
}

static void load_current_block(
    pixel_t cur[BLOCK_SIZE][BLOCK_SIZE],
    hls::stream<axis_pixel_t>& cur_stream)
{
#pragma HLS INLINE off
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
#pragma HLS PIPELINE II=1
            axis_pixel_t pkt = cur_stream.read();
            cur[y][x] = pkt.data;
        }
    }
}

static sad_t compute_block_sad(
    pixel_t cur[BLOCK_SIZE][BLOCK_SIZE],
    pixel_t ref[SEARCH_WIN][SEARCH_WIN],
    int mv_x, int mv_y)
{
#pragma HLS INLINE off
    sad_t sad = 0;
    for (int y = 0; y < BLOCK_SIZE; ++y) {
        for (int x = 0; x < BLOCK_SIZE; ++x) {
#pragma HLS PIPELINE II=1
            int ref_x = x + mv_x + SEARCH_RANGE;
            int ref_y = y + mv_y + SEARCH_RANGE;
            ap_int<9> diff = (ap_int<9>)cur[y][x] - (ap_int<9>)ref[ref_y][ref_x];
            ap_uint<9> abs_diff = (diff < 0) ? (ap_uint<9>)(-diff) : (ap_uint<9>)diff;
            sad += (sad_t)abs_diff;
        }
    }
    return sad;
}

static void full_search(
    pixel_t cur[BLOCK_SIZE][BLOCK_SIZE],
    pixel_t ref[SEARCH_WIN][SEARCH_WIN],
    me_result_t& best)
{
#pragma HLS INLINE off
    sad_t best_sad = 0xFFFFF;
    mv_t  best_x = 0;
    mv_t  best_y = 0;

    for (int mv_y = -SEARCH_RANGE; mv_y <= SEARCH_RANGE; ++mv_y) {
        for (int mv_x = -SEARCH_RANGE; mv_x <= SEARCH_RANGE; ++mv_x) {
#pragma HLS LOOP_FLATTEN off
            sad_t sad = compute_block_sad(cur, ref, mv_x, mv_y);
            if (sad < best_sad) {
                best_sad = sad;
                best_x   = mv_t(mv_x);
                best_y   = mv_t(mv_y);
            }
        }
    }
    best.mv_x = best_x;
    best.mv_y = best_y;
    best.sad  = best_sad;
}

// ?��?��?��?��로우 처리 ?��?�� (DATAFLOW ?��?��)
static void motion_estimation_dataflow(
    hls::stream<axis_pixel_t>& cur_stream,
    hls::stream<axis_pixel_t>& ref_stream,
    hls::stream<axis_res_t>&  res_stream)
{
#pragma HLS DATAFLOW

    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            pixel_t cur_block[BLOCK_SIZE][BLOCK_SIZE];
            pixel_t ref_window[SEARCH_WIN][SEARCH_WIN];
#pragma HLS ARRAY_PARTITION variable=cur_block complete dim=2
#pragma HLS ARRAY_PARTITION variable=ref_window complete dim=2

            load_current_block(cur_block, cur_stream);
            load_search_window(ref_window, ref_stream);

            me_result_t best;
            full_search(cur_block, ref_window, best);

            axis_res_t out_pkt;
            // SAD (20bit)�?? ?��?�� 20bit?��, MV (12bit)�?? ?��?�� 12bit?�� 배치
            ap_uint<32> mv_part = (ap_uint<12>((best.mv_y & 0x3F) << 6) | (ap_uint<12>(best.mv_x & 0x3F)));
            out_pkt.data = (ap_uint<32>(best.sad) << 12) | ap_uint<32>(mv_part);
            out_pkt.keep = 0xF;
            out_pkt.last = ( (bx + BLOCK_SIZE) >= IMG_W &&
                             (by + BLOCK_SIZE) >= IMG_H );
            res_stream.write(out_pkt);
        }
    }
}

void motion_estimation_top(
    hls::stream<axis_pixel_t>& cur_stream,
    hls::stream<axis_pixel_t>& ref_stream,
    hls::stream<axis_res_t>&  res_stream,
    volatile ctrl_reg_t*      ctrl_regs)
{
#pragma HLS INTERFACE axis      port=cur_stream
#pragma HLS INTERFACE axis      port=ref_stream
#pragma HLS INTERFACE axis      port=res_stream
#pragma HLS INTERFACE s_axilite port=ctrl_regs bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return   bundle=CTRL
    
    // ?��?�� 로직 (DATAFLOW 밖에?�� 처리)
    ap_uint<1> start_flag = ctrl_regs->start;
    if (!start_flag) {
        ctrl_regs->done = 0;
        return;
    }
    ctrl_regs->done = 0;

    // ?��?��?��?��로우 처리
    motion_estimation_dataflow(cur_stream, ref_stream, res_stream);

    ctrl_regs->done = 1;
}