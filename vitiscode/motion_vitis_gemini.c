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
#define DMA_OUT_ID   XPAR_AXI_DMA_OUT_DEVICE_ID  // FINN NPU용 DMA

// FINN NPU IP Base Address (블록 디자인 확인: 0x40010000)
// 주의: 블록 디자인에서 finn_npu_top_1로 사용됨
#ifdef XPAR_FINN_NPU_TOP_1_S_AXI_CTRL_BASEADDR
#define FINN_BASE   XPAR_FINN_NPU_TOP_1_S_AXI_CTRL_BASEADDR
#elif defined(XPAR_XFINN_NPU_TOP_1_S_AXI_CTRL_BASEADDR)
#define FINN_BASE   XPAR_XFINN_NPU_TOP_1_S_AXI_CTRL_BASEADDR
#elif defined(XPAR_FINN_NPU_TOP_0_S_AXI_CTRL_BASEADDR)
#define FINN_BASE   XPAR_FINN_NPU_TOP_0_S_AXI_CTRL_BASEADDR
#elif defined(XPAR_XFINN_NPU_TOP_0_S_AXI_CTRL_BASEADDR)
#define FINN_BASE   XPAR_XFINN_NPU_TOP_0_S_AXI_CTRL_BASEADDR
#else
#define FINN_BASE   0x40010000 // 블록 디자인에서 확인된 주소
#endif

// FINN NPU AP_CTRL 레지스터 (ap_ctrl_chain 인터페이스용)
#define FINN_AP_CTRL    0x00  // AP_CTRL 레지스터 offset

// FINN NPU Control Registers
// HLS 생성 레지스터 맵 (csynth.xml 확인):
// - ctrl_regs_i_1: 0x10 (start[0], reset[1])
// - ctrl_regs_i_2: 0x14 (reserved)
// - ctrl_regs_i_3: 0x18 (block_count[31:0])
// - ctrl_regs_o_1: 0x20 (done[0])
#define FINN_CTRL_REGS_I_0    0x10 // start, reset
#define FINN_CTRL_REGS_I_1    0x18 // block_count (구조체 순서에 따라 0x18)
#define FINN_CTRL_REGS_O_0    0x20 // done

// FINN NPU 데이터 크기 (3채널 입력, 1채널 출력)
#define FINN_INPUT_CHANNELS  3
#define FINN_OUTPUT_CHANNELS 1
#define FINN_BLOCK_PIXELS    (BLOCK_SIZE * BLOCK_SIZE)  // 256
#define FINN_INPUT_BYTES     (OUT_BLOCKS * FINN_BLOCK_PIXELS * 4)
#define FINN_OUTPUT_BYTES    (OUT_BLOCKS * FINN_BLOCK_PIXELS * FINN_OUTPUT_CHANNELS) // 300 * 256 * 1 = 76,800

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

// FINN NPU용 버퍼 (현재는 주석 처리된 코드에서 사용, 나중에 활성화 가능)
static uint8_t finn_input_buffer[FINN_INPUT_BYTES] __attribute__((aligned(64))) __attribute__((unused));
static uint8_t finn_output_buffer[FINN_OUTPUT_BYTES] __attribute__((aligned(64))) __attribute__((unused));

// Motion Compensated 출력 프레임 버퍼
static uint8_t motion_compensated_frame[PIXELS] __attribute__((aligned(64)));

XAxiDma DmaCur, DmaRef, DmaOut;  // DmaOut: FINN NPU용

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
}

// 전체 프레임 데이터 출력 (복원된 이미지 확인용)
void print_full_frame(uint8_t *frame, const char *frame_name) {
    xil_printf("\n==== %s (Full Frame Data) ====\n", frame_name);
    xil_printf("Total pixels: %d (%d x %d)\n", PIXELS, IMG_W, IMG_H);
    xil_printf("Data format: Row-major order (left-to-right, top-to-bottom)\n");
    xil_printf("\nPixel values:\n");
    
    // 전체 픽셀 출력 (행 단위로)
    for (int y = 0; y < IMG_H; y++) {
        xil_printf("Row %3d: ", y);
        for (int x = 0; x < IMG_W; x++) {
            int idx = y * IMG_W + x;
            xil_printf("%3d ", frame[idx]);
            
            // 한 줄에 너무 많이 출력되지 않도록 (선택적)
            // if ((x + 1) % 32 == 0) xil_printf("\n       ");
        }
        xil_printf("\n");
    }
    
    xil_printf("\n==== End of %s ====\n", frame_name);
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

// Motion Estimation 결과를 파싱하여 FINN NPU 입력 데이터 준비
void prepare_finn_input(uint32_t *me_result, uint8_t *cur_frame, uint8_t *ref_frame, uint8_t *finn_input) {
    // [수정] 32비트 단위로 쓰기 위해 포인터 캐스팅
    uint32_t *finn_input_32 = (uint32_t*)finn_input;
    int finn_pixel_idx = 0; // 픽셀 단위 인덱스
    
    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            int block_idx = (by / BLOCK_SIZE) * (IMG_W / BLOCK_SIZE) + (bx / BLOCK_SIZE);
            uint32_t raw = me_result[block_idx];
            
            // Motion Vector 파싱 (현재는 사용하지 않지만 유지)
            int8_t mv_x = (int8_t)(raw & 0x3F);
            int8_t mv_y = (int8_t)((raw >> 6) & 0x3F);
            if (mv_x & 0x20) mv_x |= 0xC0;  // Sign extension
            if (mv_y & 0x20) mv_y |= 0xFFC0; // Sign extension
            
            // Current 블록 추출
            uint8_t cur_block[BLOCK_SIZE * BLOCK_SIZE];
            for (int y = 0; y < BLOCK_SIZE; y++) {
                for (int x = 0; x < BLOCK_SIZE; x++) {
                    int src_idx = (by + y) * IMG_W + (bx + x);
                    cur_block[y * BLOCK_SIZE + x] = cur_frame[src_idx];
                }
            }
            
            // [수정됨] FINN NPU 입력 준비: 4바이트 패킹 (0x00BBGGRR)
            for (int i = 0; i < BLOCK_SIZE * BLOCK_SIZE; i++) {
                uint8_t val = cur_block[i]; // Grayscale 값
                
                // 32비트 변수에 RGB를 채우고 상위 1바이트는 0으로 둠 (Padding)
                // 하드웨어 Subset Converter가 하위 24비트(RGB)만 가져감
                uint32_t packed_pixel = (uint32_t)val        | // R (byte 0)
                                        ((uint32_t)val << 8) | // G (byte 1)
                                        ((uint32_t)val << 16); // B (byte 2)
                                        // ((uint32_t)0 << 24); // Padding (byte 3)
                
                finn_input_32[finn_pixel_idx++] = packed_pixel;
            }
        }
    }
}
// FINN NPU 실행 함수
int run_finn_npu(uint8_t *finn_input, uint8_t *finn_output) {
    int status;
    
    xil_printf("[Info] Starting FINN NPU...\n");
    xil_printf("[Debug] FINN_BASE: 0x%08X\n", FINN_BASE);
    
    // 캐시 관리
    Xil_DCacheFlushRange((UINTPTR)finn_input, FINN_INPUT_BYTES);
    Xil_DCacheInvalidateRange((UINTPTR)finn_output, FINN_OUTPUT_BYTES);
    
    // IP 리셋 및 초기 상태 확인
    xil_printf("[Debug] Resetting FINN NPU...\n");
    Xil_Out32(FINN_BASE + FINN_CTRL_REGS_I_0, 0);  // Reset
    simple_delay_us(100);
    
    // 초기 상태 확인
    u32 ap_ctrl_init = Xil_In32(FINN_BASE + FINN_AP_CTRL);
    u32 ctrl_regs_init = Xil_In32(FINN_BASE + FINN_CTRL_REGS_I_0);
    xil_printf("[Debug] Initial AP_CTRL: 0x%08X, CTRL_REGS_I_0: 0x%08X\n", ap_ctrl_init, ctrl_regs_init);
    
    // Block count 설정
    Xil_Out32(FINN_BASE + FINN_CTRL_REGS_I_1, OUT_BLOCKS);
    xil_printf("[Debug] Block count set to: %d\n", OUT_BLOCKS);
    
    // (1) S2MM 시작 (결과 수신) - 먼저 시작해야 IP가 출력 가능
    xil_printf("[Debug] Starting S2MM transfer...\n");
    status = XAxiDma_SimpleTransfer(&DmaOut, (UINTPTR)finn_output, FINN_OUTPUT_BYTES, XAXIDMA_DEVICE_TO_DMA);
    if (status != XST_SUCCESS) {
        xil_printf("[Error] Failed to start FINN S2MM transfer (status=%d)\n", status);
        return XST_FAILURE;
    }
    simple_delay_us(10);
    
    // (2) MM2S 시작 (입력 데이터 전송)
    xil_printf("[Debug] Starting MM2S transfer...\n");
    status = XAxiDma_SimpleTransfer(&DmaOut, (UINTPTR)finn_input, FINN_INPUT_BYTES, XAXIDMA_DMA_TO_DEVICE);
    if (status != XST_SUCCESS) {
        xil_printf("[Error] Failed to start FINN MM2S transfer (status=%d)\n", status);
        return XST_FAILURE;
    }
    
    // MM2S 완료 대기 (입력 데이터 전송 완료 확인)
    xil_printf("[Debug] Waiting for DMA MM2S to finish...\n");
    int mm2s_timeout = 0;
    while (XAxiDma_Busy(&DmaOut, XAXIDMA_DMA_TO_DEVICE)) {
        if (mm2s_timeout % 1000000 == 0) {
            u32 dma_mm2s_sr = XAxiDma_ReadReg(DmaOut.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            xil_printf("[Debug] MM2S Status: 0x%08X (IOC=%d)\n", dma_mm2s_sr, (dma_mm2s_sr >> 1) & 0x1);
        }
        mm2s_timeout++;
        if (mm2s_timeout > 10000000) {
            xil_printf("[WARN] MM2S transfer timeout\n");
            break;
        }
    }
    xil_printf("[Info] DMA MM2S transfer done.\n");
    
    simple_delay_us(100);
    
    // IP 시작 (s_axilite 인터페이스)
    // s_axilite 인터페이스: ap_start는 AP_CTRL 레지스터로 제어됨
    xil_printf("[Debug] Starting FINN NPU IP...\n");
    
    // ap_start 레지스터 설정 (AP_CTRL 레지스터, offset 0x00)
    // s_axilite 인터페이스를 사용하면 ap_start 설정 시 함수가 자동으로 실행됨
    u32 ap_ctrl = Xil_In32(FINN_BASE + FINN_AP_CTRL);
    Xil_Out32(FINN_BASE + FINN_AP_CTRL, ap_ctrl | 0x1);  // ap_start 비트 설정
    simple_delay_us(10);
    
    // 시작 후 상태 확인
    u32 ap_ctrl_after = Xil_In32(FINN_BASE + FINN_AP_CTRL);
    u32 ctrl_regs_after = Xil_In32(FINN_BASE + FINN_CTRL_REGS_I_0);
    xil_printf("[Debug] After start - AP_CTRL: 0x%08X, CTRL_REGS_I_0: 0x%08X\n", ap_ctrl_after, ctrl_regs_after);
    
    // 완료 대기
    xil_printf("[Info] Waiting for FINN NPU to finish...\n");
    int timeout = 0;
    while (1) {
        // AP_DONE 비트 확인 (AP_CTRL 레지스터 bit 1)
        u32 ap_ctrl_status = Xil_In32(FINN_BASE + FINN_AP_CTRL);
        u32 ap_done = (ap_ctrl_status >> 1) & 0x1;
        u32 ap_idle = (ap_ctrl_status >> 2) & 0x1;
        u32 ap_ready = (ap_ctrl_status >> 3) & 0x1;
        
        if (ap_done) {
            xil_printf("[Info] FINN NPU completed (AP_DONE=1)\n");
            break;
        }
        
        // ctrl_regs->done 확인 (0x20)
        u32 done_reg = Xil_In32(FINN_BASE + FINN_CTRL_REGS_O_0);
        if (done_reg & 0x1) {
            xil_printf("[Info] FINN NPU completed (CTRL_REGS_O_0 done=1)\n");
            break;
        }
        
        timeout++;
        if (timeout % 10000000 == 0) {
            xil_printf("[Debug] Waiting... AP_CTRL: 0x%08X (DONE=%d IDLE=%d READY=%d), CTRL_REGS_O_0: 0x%08X\n", 
                       ap_ctrl_status, ap_done, ap_idle, ap_ready, done_reg);
            
            // DMA 상태 확인
            u32 dma_mm2s_sr = XAxiDma_ReadReg(DmaOut.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            u32 dma_s2mm_sr = XAxiDma_ReadReg(DmaOut.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
            xil_printf("[Debug] DMA Status - MM2S: 0x%08X, S2MM: 0x%08X\n", dma_mm2s_sr, dma_s2mm_sr);
        }
        
        if (timeout > 100000000) {
            xil_printf("[WARN] FINN NPU timeout after %d iterations\n", timeout);
            u32 final_ap_ctrl = Xil_In32(FINN_BASE + FINN_AP_CTRL);
            u32 final_done = Xil_In32(FINN_BASE + FINN_CTRL_REGS_O_0);
            xil_printf("[Debug] Final AP_CTRL: 0x%08X, Final CTRL_REGS_O_0: 0x%08X\n", 
                       final_ap_ctrl, final_done);
            
            // DMA 최종 상태
            u32 dma_mm2s_sr = XAxiDma_ReadReg(DmaOut.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            u32 dma_s2mm_sr = XAxiDma_ReadReg(DmaOut.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
            xil_printf("[Debug] Final DMA Status - MM2S: 0x%08X, S2MM: 0x%08X\n", dma_mm2s_sr, dma_s2mm_sr);
            break;
        }
    }
    
    // DMA S2MM 완료 대기
    xil_printf("[Info] Waiting for DMA S2MM to finish...\n");
    while (XAxiDma_Busy(&DmaOut, XAXIDMA_DEVICE_TO_DMA)) {
        // Busy 상태면 대기
    }
    xil_printf("[Info] DMA S2MM transfer done.\n");
    
    // 결과 캐시 무효화
    Xil_DCacheInvalidateRange((UINTPTR)finn_output, FINN_OUTPUT_BYTES);
    
    xil_printf("[Info] FINN NPU processing done.\n");
    return XST_SUCCESS;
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

    xil_printf("\n==== Motion Estimation Multi-Frame Test ====\n");
    xil_printf("[Info] Processing %d frame pairs\n", num_frames);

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
        init_dma(&DmaRef, DMA_REF_ID) != XST_SUCCESS ||
        init_dma(&DmaOut, DMA_OUT_ID) != XST_SUCCESS) {
        xil_printf("[Error] DMA Initialization Failed\n");
        return XST_FAILURE;
    }
    xil_printf("[Info] DMA initialization complete (Cur, Ref, Out)\n");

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
        // 4. Motion Estimation 결과만으로 출력 프레임 생성
        // ---------------------------------------------------------
        xil_printf("\n==== Creating Output Frame from Motion Estimation ====\n");
        
        // Motion Compensated Frame 생성 (Reference Frame + Motion Vectors)
        create_motion_compensated_frame(result_buf, ref_frame_storage, motion_compensated_frame);
        
        // Motion Estimation만 거친 결과 출력 (비교용)
        // print_full_frame_simple(motion_compensated_frame, "Motion Compensated Frame");
        
        // 비교를 위해 원본 Current Frame도 출력 (선택적)
        // print_full_frame_simple(cur_data_buffer, "Original Current Frame");
        
        // ---------------------------------------------------------
        // 5. Motion Estimation 결과 활용: FINN NPU 실행
        // ---------------------------------------------------------
        xil_printf("\n==== Preparing FINN NPU Input ====\n");
        
        // Motion Estimation 결과를 사용하여 FINN NPU 입력 데이터 준비
        prepare_finn_input(result_buf, cur_data_buffer, ref_frame_storage, finn_input_buffer);
        xil_printf("[Info] FINN NPU input prepared: %d bytes\n", FINN_INPUT_BYTES);
        
        // FINN NPU 실행
        status = run_finn_npu(finn_input_buffer, finn_output_buffer);
        if (status != XST_SUCCESS) {
            xil_printf("[Error] FINN NPU processing failed for frame %d\n", frame_idx + 1);
            return XST_FAILURE;
        }
        
        // FINN NPU 결과 확인
        xil_printf("\n==== FINN NPU Output Analysis ====\n");
        xil_printf("Output size: %d bytes (%d blocks × %d pixels)\n", 
                   FINN_OUTPUT_BYTES, OUT_BLOCKS, FINN_BLOCK_PIXELS);
        
        // 디버깅: FINN NPU 출력 버퍼의 실제 데이터 확인
        xil_printf("[Debug] First 50 output values: ");
        for (int i = 0; i < 50 && i < FINN_OUTPUT_BYTES; i++) {
            xil_printf("%d ", finn_output_buffer[i]);
        }
        xil_printf("\n");
        
        // 통계: 0이 아닌 값의 개수 확인
        int non_zero_count = 0;
        int zero_count = 0;
        uint8_t min_val = 255, max_val = 0;
        for (int i = 0; i < FINN_OUTPUT_BYTES; i++) {
            if (finn_output_buffer[i] == 0) {
                zero_count++;
            } else {
                non_zero_count++;
            }
            if (finn_output_buffer[i] < min_val) min_val = finn_output_buffer[i];
            if (finn_output_buffer[i] > max_val) max_val = finn_output_buffer[i];
        }
        xil_printf("[Debug] Output statistics: Zero=%d, Non-zero=%d, Min=%d, Max=%d\n",
                   zero_count, non_zero_count, min_val, max_val);
        
        // FINN NPU 출력이 유효한지 확인 (모두 0이거나 이상한 값이면 문제)
        if (non_zero_count == 0) {
            xil_printf("[WARN] FINN NPU output is all zeros! NPU may not have processed correctly.\n");
            xil_printf("[WARN] Falling back to Motion Compensated Frame instead.\n");
            // Motion Compensated Frame 사용
            print_full_frame_simple(motion_compensated_frame, "Motion Compensated Frame (Fallback)");
            return XST_SUCCESS;  // 에러는 아니지만 FINN NPU 결과를 사용하지 않음
        }
        
        // FINN NPU 출력을 전체 프레임으로 재구성하여 출력
        // FINN NPU 출력은 블록 단위이므로 전체 프레임으로 재구성
        uint8_t finn_output_frame[PIXELS];
        memset(finn_output_frame, 0, PIXELS);  // 초기화
        int finn_idx = 0;
        for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
            for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
                for (int y = 0; y < BLOCK_SIZE; y++) {
                    for (int x = 0; x < BLOCK_SIZE; x++) {
                        int frame_idx = (by + y) * IMG_W + (bx + x);
                        if (finn_idx < FINN_OUTPUT_BYTES) {
                            finn_output_frame[frame_idx] = finn_output_buffer[finn_idx++];
                        } else {
                            xil_printf("[WARN] FINN output buffer exhausted at block (%d, %d)\n", bx/BLOCK_SIZE, by/BLOCK_SIZE);
                            finn_output_frame[frame_idx] = 0;  // 패딩
                        }
                    }
                }
            }
        }
        
        // 재구성 후 통계 확인
        uint8_t recon_min = 255, recon_max = 0;
        int recon_non_zero = 0, recon_zero = 0;
        for (int i = 0; i < PIXELS; i++) {
            if (finn_output_frame[i] == 0) recon_zero++;
            else recon_non_zero++;
            if (finn_output_frame[i] < recon_min) recon_min = finn_output_frame[i];
            if (finn_output_frame[i] > recon_max) recon_max = finn_output_frame[i];
        }
        xil_printf("[Debug] Reconstructed frame stats: Zero=%d, Non-zero=%d, Min=%d, Max=%d\n",
                   recon_zero, recon_non_zero, recon_min, recon_max);
        
        // 블록별 출력 확인 (처음 5개 블록)
        xil_printf("[Debug] First 5 blocks output (first pixel of each block):\n");
        for (int b = 0; b < 5 && b < OUT_BLOCKS; b++) {
            int block_start_idx = b * FINN_BLOCK_PIXELS;
            xil_printf("  Block %d: first 10 pixels = ", b);
            for (int p = 0; p < 10 && p < FINN_BLOCK_PIXELS; p++) {
                xil_printf("%d ", finn_output_buffer[block_start_idx + p]);
            }
            xil_printf("\n");
        }
        
        // 재구성된 프레임의 처음 5개 블록 확인
        xil_printf("[Debug] Reconstructed frame first 5 blocks (first pixel of each block):\n");
        for (int by = 0; by < 5 * BLOCK_SIZE && by < IMG_H; by += BLOCK_SIZE) {
            for (int bx = 0; bx < BLOCK_SIZE && bx < IMG_W; bx += BLOCK_SIZE) {
                int frame_idx = by * IMG_W + bx;
                xil_printf("  Block at (%d,%d): first pixel = %d\n", bx, by, finn_output_frame[frame_idx]);
            }
        }
        
        // FINN NPU 결과 출력 (Motion Estimation + FINN NPU 거친 최종 결과)
        xil_printf("\n==== Final Output: Motion Estimation + FINN NPU ====\n");
        print_full_frame_simple(finn_output_frame, "FINN NPU Output Frame");
        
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
