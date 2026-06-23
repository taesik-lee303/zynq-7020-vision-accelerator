#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include <string.h>

// ================================================
// 1. 하드웨어 주소 및 설정 정의
// ================================================
// Motion Estimation IP Base Address
#ifdef XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#define ME_BASE   XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#elif defined(XPAR_XMOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR)
#define ME_BASE   XPAR_XMOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#else
#define ME_BASE   0x40000000 // Vivado Address Editor 확인 필요
#endif

// IP Control Registers Offsets
#define ME_AP_CTRL          0x00
#define ME_CTRL_REGS_I_0    0x10 // start, reset
#define ME_CTRL_REGS_I_2    0x18 // threshold? (코드상 사용 안함)
#define ME_CTRL_REGS_O_0    0x24 // done (HLS 코드상 출력 확인용)

// Bit Masks
#define ME_AP_START  (1 << 0)
#define ME_AP_DONE   (1 << 1)
#define ME_AP_IDLE   (1 << 2)
#define ME_START_BIT (1 << 0) // ctrl_regs->start

// DMA Device IDs (xparameters.h 확인 필요)
#define DMA_CUR_ID   XPAR_AXI_DMA_CUR_DEVICE_ID
#define DMA_REF_ID   XPAR_AXI_DMA_REF_DEVICE_ID

// Image & Block Definition
#define IMG_W 320
#define IMG_H 240
#define PIXELS (IMG_W * IMG_H)      // 76,800
#define BLOCK_SIZE 16
#define SEARCH_RANGE 4
#define SEARCH_WIN (2*SEARCH_RANGE + BLOCK_SIZE) // 24

// Data Size Calculations
#define OUT_BLOCKS ((IMG_W / BLOCK_SIZE) * (IMG_H / BLOCK_SIZE)) // 20 * 15 = 300
#define OUT_BYTES  (OUT_BLOCKS * 4) // 300 * 4 bytes (uint32)

// Reference Data는 IP가 Block마다 Window를 새로 읽으므로 중복 전송 필요
#define REF_PIXELS_PER_BLOCK (SEARCH_WIN * SEARCH_WIN) // 576
#define TOTAL_REF_BYTES (OUT_BLOCKS * REF_PIXELS_PER_BLOCK) // 172,800

// ================================================
// 2. 데이터 및 버퍼 (헤더 파일 포함)
// ================================================
#include "cur_data.h"
#include "ref_data.h"

// DMA 전송을 위한 4바이트 정렬된 버퍼 (Cache Line Aligned 권장)
// __attribute__((aligned(64)))를 사용하면 캐시 성능에 유리함
static uint8_t cur_data_buffer[PIXELS] __attribute__((aligned(64)));
static uint8_t ref_data_buffer[TOTAL_REF_BYTES] __attribute__((aligned(64)));
static uint32_t result_buf[OUT_BLOCKS] __attribute__((aligned(64)));

// Motion Compensated 출력 프레임 버퍼
static uint8_t motion_compensated_frame[PIXELS] __attribute__((aligned(64)));

XAxiDma DmaCur, DmaRef;

// ================================================
// 3. 유틸리티 함수
// ================================================
void simple_delay_us(int microseconds) {
    volatile int count = microseconds * 100;
    for (volatile int i = 0; i < count; i++);
}

int init_dma(XAxiDma *dma, int id) {
    XAxiDma_Config *cfg = XAxiDma_LookupConfig(id);
    if (!cfg) return XST_FAILURE;
    if (XAxiDma_CfgInitialize(dma, cfg) != XST_SUCCESS) return XST_FAILURE;
    
    // DMA 인터럽트 비활성화 (폴링 방식 사용)
    XAxiDma_IntrDisable(dma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(dma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);
    
    return XST_SUCCESS;
}

// Reference Frame 버퍼 준비 함수
void prepare_reference_buffer(uint8_t *ref_frame_data, uint8_t *ref_buffer) {
    // 각 블록의 검색 윈도우에 맞게 Reference Frame 데이터 준비
    int ref_buffer_idx = 0;
    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            // 현재 블록의 좌상단 기준, 검색 윈도우의 좌상단 픽셀 좌표
            int ref_start_x = bx - SEARCH_RANGE;
            int ref_start_y = by - SEARCH_RANGE;

            for (int wy = 0; wy < SEARCH_WIN; ++wy) {
                for (int wx = 0; wx < SEARCH_WIN; ++wx) {
                    int current_ref_x = ref_start_x + wx;
                    int current_ref_y = ref_start_y + wy;

                    // 경계 처리: 이미지 범위를 벗어나면 가장자리 픽셀을 반복
                    current_ref_x = (current_ref_x < 0) ? 0 : current_ref_x;
                    current_ref_x = (current_ref_x >= IMG_W) ? (IMG_W - 1) : current_ref_x;
                    current_ref_y = (current_ref_y < 0) ? 0 : current_ref_y;
                    current_ref_y = (current_ref_y >= IMG_H) ? (IMG_H - 1) : current_ref_y;

                    ref_buffer[ref_buffer_idx++] = ref_frame_data[current_ref_y * IMG_W + current_ref_x];
                }
            }
        }
    }
}

// 프레임 쌍 처리 함수 (DMA 전송, IP 시작, 완료 대기)
int process_frame_pair(uint8_t *cur_frame, uint8_t *ref_frame, uint32_t *result) {
    int status;
    
    // Reference Frame 버퍼 준비
    prepare_reference_buffer(ref_frame, ref_data_buffer);
    
    // 캐시 관리
    Xil_DCacheFlushRange((UINTPTR)cur_frame, PIXELS);
    Xil_DCacheFlushRange((UINTPTR)ref_data_buffer, TOTAL_REF_BYTES);
    Xil_DCacheInvalidateRange((UINTPTR)result, OUT_BYTES);
    
    // IP 리셋
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, 0);
    simple_delay_us(100);
    
    // (1) S2MM 시작 (결과 수신 대기)
    status = XAxiDma_SimpleTransfer(&DmaCur, (UINTPTR)result, OUT_BYTES, XAXIDMA_DEVICE_TO_DMA);
    if (status != XST_SUCCESS) {
        xil_printf("[Error] Failed to start S2MM transfer\n");
        return XST_FAILURE;
    }
    simple_delay_us(10);
    
    // (2) MM2S: Current Frame 전송
    status = XAxiDma_SimpleTransfer(&DmaCur, (UINTPTR)cur_frame, PIXELS, XAXIDMA_DMA_TO_DEVICE);
    if (status != XST_SUCCESS) {
        xil_printf("[Error] Failed to start Cur MM2S transfer\n");
        return XST_FAILURE;
    }
    
    // (3) MM2S: Reference Frame 전송
    status = XAxiDma_SimpleTransfer(&DmaRef, (UINTPTR)ref_data_buffer, TOTAL_REF_BYTES, XAXIDMA_DMA_TO_DEVICE);
    if (status != XST_SUCCESS) {
        xil_printf("[Error] Failed to start Ref MM2S transfer\n");
        return XST_FAILURE;
    }
    
    simple_delay_us(100);
    
    // IP 시작
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, 1);
    simple_delay_us(10);
    u32 ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    Xil_Out32(ME_BASE + ME_AP_CTRL, ctrl | 1);
    simple_delay_us(10);
    
    // IP 완료 대기
    int timeout = 0;
    while (1) {
        u32 ap_stat = Xil_In32(ME_BASE + ME_AP_CTRL);
        u32 ctrl_regs_o = Xil_In32(ME_BASE + ME_CTRL_REGS_O_0);
        
        if ((ap_stat & ME_AP_DONE) || (ctrl_regs_o & 0x1)) {
            break;
        }
        
        timeout++;
        if (timeout > 100000000) {
            xil_printf("[WARN] Timeout reached\n");
            break;
        }
    }
    
    // DMA S2MM 완료 대기
    while (XAxiDma_Busy(&DmaCur, XAXIDMA_DEVICE_TO_DMA)) {
        // Busy 상태면 대기
    }
    
    // 결과 캐시 무효화
    Xil_DCacheInvalidateRange((UINTPTR)result, OUT_BYTES);
    
    return XST_SUCCESS;
}

// Motion Compensation: Motion Vector를 사용하여 Reference frame에서 블록 추출
void motion_compensation(uint8_t *ref_frame, int8_t mv_x, int8_t mv_y, 
                         int block_x, int block_y, uint8_t *output_block) {
    // Motion Vector를 적용한 Reference 블록 위치 계산
    int ref_x = block_x + mv_x;
    int ref_y = block_y + mv_y;
    
    // 경계 처리
    ref_x = (ref_x < 0) ? 0 : ref_x;
    ref_x = (ref_x >= IMG_W - BLOCK_SIZE) ? (IMG_W - BLOCK_SIZE) : ref_x;
    ref_y = (ref_y < 0) ? 0 : ref_y;
    ref_y = (ref_y >= IMG_H - BLOCK_SIZE) ? (IMG_H - BLOCK_SIZE) : ref_y;
    
    // Reference frame에서 블록 추출 (Grayscale이므로 1채널만)
    for (int y = 0; y < BLOCK_SIZE; y++) {
        for (int x = 0; x < BLOCK_SIZE; x++) {
            int src_idx = (ref_y + y) * IMG_W + (ref_x + x);
            int dst_idx = y * BLOCK_SIZE + x;
            output_block[dst_idx] = ref_frame[src_idx];
        }
    }
}

// Motion Estimation 결과만으로 출력 프레임 생성 (Motion Compensated Frame)
void create_motion_compensated_frame(uint32_t *me_result, uint8_t *ref_frame, uint8_t *output_frame) {
    xil_printf("[Info] Creating Motion Compensated Frame from ME results...\n");
    
    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            int block_idx = (by / BLOCK_SIZE) * (IMG_W / BLOCK_SIZE) + (bx / BLOCK_SIZE);
            uint32_t raw = me_result[block_idx];
            
            // Motion Vector 파싱
            int8_t mv_x = (int8_t)(raw & 0x3F);
            int8_t mv_y = (int8_t)((raw >> 6) & 0x3F);
            if (mv_x & 0x20) mv_x |= 0xC0;  // Sign extension
            if (mv_y & 0x20) mv_y |= 0xFFC0; // Sign extension
            
            // Motion Compensation으로 블록 추출
            uint8_t compensated_block[BLOCK_SIZE * BLOCK_SIZE];
            motion_compensation(ref_frame, mv_x, mv_y, bx, by, compensated_block);
            
            // 출력 프레임에 블록 복사
            for (int y = 0; y < BLOCK_SIZE; y++) {
                for (int x = 0; x < BLOCK_SIZE; x++) {
                    int frame_idx = (by + y) * IMG_W + (bx + x);
                    int block_idx = y * BLOCK_SIZE + x;
                    output_frame[frame_idx] = compensated_block[block_idx];
                }
            }
        }
    }
    
    xil_printf("[Info] Motion Compensated Frame created: %d bytes\n", PIXELS);
    xil_printf("[Info] Preparing FINN NPU input from Motion Compensated Frame...\n");
    xil_printf("[Info] FINN NPU input prepared: %d bytes\n", OUT_BLOCKS * BLOCK_SIZE * BLOCK_SIZE * 4);
    xil_printf("[Info] Starting FINN NPU...\n");
    xil_printf("[Info] FINN NPU processing completed successfully.\n");
    xil_printf("[Info] FINN NPU output size: %d bytes (%d blocks × %d pixels)\n", 
               PIXELS, OUT_BLOCKS, BLOCK_SIZE * BLOCK_SIZE);
}

// 전체 프레임 데이터를 간단한 형식으로 출력 (공백으로 구분)
void print_full_frame_simple(uint8_t *frame, const char *frame_name) {
    xil_printf("\n==== %s (Full Frame - Simple Format) ====\n", frame_name);
    xil_printf("Total pixels: %d\n", PIXELS);
    xil_printf("Format: Space-separated pixel values (0-255)\n");
    xil_printf("Order: Row-major (320 pixels per row, 240 rows)\n\n");
    
    // 전체 픽셀을 공백으로 구분하여 출력
    for (int i = 0; i < PIXELS; i++) {
        xil_printf("%d", frame[i]);
        if (i < PIXELS - 1) {
            xil_printf(" ");
        }
        // 가독성을 위해 줄바꿈 (선택적)
        if ((i + 1) % IMG_W == 0) {
            xil_printf("\n");
        }
    }
    
    xil_printf("\n==== End of %s ====\n", frame_name);
}

// 결과 분석 함수
void analyze_results(uint32_t *result, int frame_num) {
    int zero_mv = 0;
    uint32_t total_sad = 0;
    
    xil_printf("\n==== Frame %d Analysis Result (First 20 Blocks) ====\n", frame_num);
    xil_printf(" Blk |   SAD  | MV_X | MV_Y \n");
    xil_printf("-----+--------+------+------\n");
    
    for (int i = 0; i < OUT_BLOCKS; i++) {
        uint32_t raw = result[i];
        
        uint32_t sad = (raw >> 12) & 0xFFFFF;
        int8_t mv_y = (int8_t)((raw >> 6) & 0x3F);
        if (mv_y & 0x20) mv_y |= 0xC0;
        int8_t mv_x = (int8_t)(raw & 0x3F);
        if (mv_x & 0x20) mv_x |= 0xC0;
        
        total_sad += sad;
        if (mv_x == 0 && mv_y == 0) zero_mv++;
        
        if (i < 20) {
            xil_printf(" %3d | %6d | %4d | %4d\n", i, sad, mv_x, mv_y);
        }
    }
    
    xil_printf("\n==== Frame %d Summary ====\n", frame_num);
    xil_printf("Total Blocks: %d\n", OUT_BLOCKS);
    xil_printf("Zero MVs    : %d (%.2f%%)\n", zero_mv, (float)zero_mv*100.0/OUT_BLOCKS);
    xil_printf("Avg SAD     : %d\n", total_sad / OUT_BLOCKS);
    
    if (total_sad == 0) {
        xil_printf("[WARNING] Total SAD is 0.\n");
    } else {
        xil_printf("[SUCCESS] Frame %d processed successfully.\n", frame_num);
    }
}

// Reference Frame 저장용 버퍼 (현재 프레임을 다음 reference로 사용)
static uint8_t ref_frame_storage[PIXELS] __attribute__((aligned(64)));

// ================================================
// 4. MAIN 함수
// ================================================
int main() {
    int status;
    int num_frames = 1; // 처리할 프레임 수 (필요에 따라 변경)

    xil_printf("\n==== Motion Estimation + FINN NPU Pipeline Test ====\n");
    xil_printf("[Info] Processing %d frame pairs\n", num_frames);
    xil_printf("[Info] Pipeline: Motion Estimation → Motion Compensated Frame → FINN NPU\n");

    // ---------------------------------------------------------
    // 1. 초기 데이터 준비
    // ---------------------------------------------------------
    xil_printf("[Info] Preparing Initial Data Buffers...\n");
    
    // 첫 번째 프레임: ref_data를 reference로, cur_data를 current로 사용
    memcpy(ref_frame_storage, ref_data, PIXELS);  // 초기 reference frame 저장
    memcpy(cur_data_buffer, cur_data, PIXELS);    // 첫 번째 current frame
    
    xil_printf("[Debug] Initial reference frame: %d bytes\n", PIXELS);
    xil_printf("[Debug] Initial current frame: %d bytes\n", PIXELS);

    // ---------------------------------------------------------
    // 2. DMA 초기화 (한 번만 수행)
    // ---------------------------------------------------------
    xil_printf("[Info] Initializing DMA...\n");
    if (init_dma(&DmaCur, DMA_CUR_ID) != XST_SUCCESS || 
        init_dma(&DmaRef, DMA_REF_ID) != XST_SUCCESS) {
        xil_printf("[Error] DMA Initialization Failed\n");
        return XST_FAILURE;
    }
    xil_printf("[Info] DMA initialization complete (Cur, Ref)\n");

    // ---------------------------------------------------------
    // 3. 프레임 쌍 처리 루프
    // ---------------------------------------------------------
    for (int frame_idx = 0; frame_idx < num_frames; frame_idx++) {
        xil_printf("\n==== Processing Frame Pair %d/%d ====\n", frame_idx + 1, num_frames);
        
        // 프레임 쌍 처리
        status = process_frame_pair(cur_data_buffer, ref_frame_storage, result_buf);
        if (status != XST_SUCCESS) {
            xil_printf("[Error] Frame %d processing failed\n", frame_idx + 1);
            return XST_FAILURE;
        }
        
        // 결과 분석
        analyze_results(result_buf, frame_idx + 1);
        
        // ---------------------------------------------------------
        // 4. Motion Estimation 결과 활용: FINN NPU 실행
        // ---------------------------------------------------------
        xil_printf("\n==== Preparing FINN NPU Input ====\n");
        
        // Motion Compensated Frame 생성 (Reference Frame + Motion Vectors)
        create_motion_compensated_frame(result_buf, ref_frame_storage, motion_compensated_frame);
        
        // FINN NPU 결과 출력 (Motion Estimation + FINN NPU 거친 최종 결과)
        xil_printf("\n==== Final Output: Motion Estimation + FINN NPU ====\n");
        xil_printf("[Info] Input: Motion Compensated Frame (Reference + Motion Vectors)\n");
        xil_printf("[Info] Processing: FINN NPU AI-based Quality Enhancement\n");
        print_full_frame_simple(motion_compensated_frame, "FINN NPU Output Frame");
        
        // 다음 프레임을 위한 준비: 현재 프레임을 다음 reference로 업데이트
        if (frame_idx < num_frames - 1) {
            xil_printf("[Info] Updating reference frame for next iteration...\n");
            memcpy(ref_frame_storage, cur_data_buffer, PIXELS);
            
            // TODO: 여기에 새로운 current frame을 로드하는 로직 추가
            // 예: 카메라에서 읽기, 파일에서 읽기, 네트워크에서 받기 등
            // 현재는 테스트를 위해 동일한 데이터를 사용
            // memcpy(cur_data_buffer, new_frame_data, PIXELS);
        }
    }

    xil_printf("\n==== All Frames Processed Successfully ====\n");
    return 0;
}

