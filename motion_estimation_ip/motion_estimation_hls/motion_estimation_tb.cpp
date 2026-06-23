#include "motion_estimation.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>

static void push_block(
        hls::stream<axis_pixel_t>& stream,
        const uint8_t* frame,
        int stride,
        int start_x, int start_y,
        int width, int height)
{
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            axis_pixel_t pkt;
            pkt.data = frame[(start_y + y) * stride + (start_x + x)];
            pkt.keep = 1;
            pkt.last = 0;
            stream.write(pkt);
        }
    }
}

static void generate_test_frames(uint8_t* cur, uint8_t* ref)
{
    // 간단한 이동 테스트: ref는 정적, cur는 +4,+3 이동
    for (int y = 0; y < IMG_H; ++y) {
        for (int x = 0; x < IMG_W; ++x) {
            // IMG_H=240으로 변경되었으므로 IMG_H_VALID 대신 IMG_H 사용
            ref[y*IMG_W + x] = ((x/32 + y/32) % 2) ? 200 : 50;
            int sx = x - 4;
            int sy = y - 3;
            if (sx >= 0 && sy >= 0 && sx < IMG_W && sy < IMG_H)
                cur[y*IMG_W + x] = ref[sy*IMG_W + sx];
            else
                cur[y*IMG_W + x] = 128;
        }
    }
}

int main()
{
    uint8_t* cur_frame = (uint8_t*)malloc(IMG_W * IMG_H);
    uint8_t* ref_frame = (uint8_t*)malloc(IMG_W * IMG_H);
    generate_test_frames(cur_frame, ref_frame);

    hls::stream<axis_pixel_t> cur_stream;
    hls::stream<axis_pixel_t> ref_stream;
    hls::stream<axis_res_t>  res_stream;
    ctrl_reg_t regs = {1, 0, 0, 0, 0};

    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            // 현재 16×16 블록
            push_block(cur_stream, cur_frame, IMG_W, bx, by, BLOCK_SIZE, BLOCK_SIZE);
            // 검색 윈도우 (48×48)
            int ref_x = bx - SEARCH_RANGE;
            int ref_y = by - SEARCH_RANGE;
            for (int wy = 0; wy < SEARCH_WIN; ++wy) {
                for (int wx = 0; wx < SEARCH_WIN; ++wx) {
                    int sx = ref_x + wx;
                    int sy = ref_y + wy;
                    uint8_t pix = 0;
                    if (sx >= 0 && sx < IMG_W && sy >= 0 && sy < IMG_H)
                        pix = ref_frame[sy*IMG_W + sx];
                    axis_pixel_t pkt;
                    pkt.data = pix;
                    pkt.keep = 1;
                    pkt.last = 0;
                    ref_stream.write(pkt);
                }
            }
        }
    }

    motion_estimation_top(cur_stream, ref_stream, res_stream, &regs);

    int block_idx = 0;
    while (!res_stream.empty()) {
        axis_res_t pkt = res_stream.read();
        sad_t sad = (pkt.data >> 12);
        mv_t mv_y = (pkt.data >> 6) & 0x3F;
        mv_t mv_x = pkt.data & 0x3F;

        // 6비트 2’s complement 복원
        if (mv_x & 0x20) mv_x |= ~0x3F;
        if (mv_y & 0x20) mv_y |= ~0x3F;

        if (block_idx == 0) {
            printf("[Block %d] MV=(%d,%d) SAD=%u\n",
                   block_idx, (int)mv_x, (int)mv_y, (unsigned)sad);
        }
        block_idx++;
    }
    printf("Total blocks: %d\n", block_idx);

    free(cur_frame);
    free(ref_frame);
    return 0;
}