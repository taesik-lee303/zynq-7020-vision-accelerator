#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include <unistd.h>     // usleep() 지원
#include <string.h>

// ================================================
// Motion Estimation Control Base Address
// ================================================
// xparameters.h에서 자동 생성된 Base Address 사용
#define ME_BASE   XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR

// 레지스터 오프셋 정의 (실제 HLS 생성 레지스터 맵)
#define ME_AP_CTRL          0x00  // ap_ctrl 레지스터 (start, done, idle, ready)
#define ME_CTRL_REGS_I_0    0x10  // ctrl_regs_i[31:0] (start, reset, threshold[19:0])
#define ME_CTRL_REGS_I_1    0x14  // ctrl_regs_i[63:32] (threshold[39:20], reserved)
#define ME_CTRL_REGS_I_2    0x18  // ctrl_regs_i[95:64] (block_cnt[31:0])
#define ME_CTRL_REGS_I_CTRL 0x1C  // ctrl_regs_i_CTRL
#define ME_CTRL_REGS_O_0    0x24  // ctrl_regs_o[31:0] (done, block_cnt[31:0])
#define ME_CTRL_REGS_O_1    0x28  // ctrl_regs_o[63:32] (reserved)
#define ME_CTRL_REGS_O_2    0x2C  // ctrl_regs_o[95:64] (reserved)
#define ME_CTRL_REGS_O_CTRL 0x30  // ctrl_regs_o_CTRL

// ap_ctrl 비트 마스크
#define ME_AP_START  (1 << 0)  // ap_start
#define ME_AP_DONE   (1 << 1)  // ap_done
#define ME_AP_IDLE   (1 << 2)  // ap_idle
#define ME_AP_READY  (1 << 3)  // ap_ready

// ctrl_regs_i 비트 마스크
#define ME_START     (1 << 0)  // start
#define ME_RESET     (1 << 1)  // reset

// ================================================
// DMA IDs (xparameters.h에서 자동 생성)
// ================================================
#define DMA_CUR_ID   XPAR_AXI_DMA_CUR_DEVICE_ID
#define DMA_REF_ID   XPAR_AXI_DMA_REF_DEVICE_ID
// 주의: Motion Estimation 결과는 axi_dma_cur의 S2MM 채널을 사용
// 블록 디자인에 별도의 axi_dma_out이 없으므로 DMA_CUR_ID 재사용
#define DMA_OUT_ID   XPAR_AXI_DMA_CUR_DEVICE_ID

// ================================================
// Image sizes
// ================================================
#define IMG_W 320
#define IMG_H 240
#define PIXELS (IMG_W * IMG_H)

// 출력 블록 수 (320×240 해상도 기준: 20×15 = 300 블록)
#define OUT_BLOCKS 300
#define OUT_SIZE   (OUT_BLOCKS * 4)  // 32bit per block

// ================================================
// File Data Loading
// ================================================
// 텍스트 파일에서 데이터를 읽어서 배열에 저장하는 함수
// 주의: Vitis에서 파일 I/O가 제한적일 수 있으므로,
// 대안으로 헤더 파일로 변환하여 include하는 방법도 가능합니다.

// 방법 1: 파일에서 읽기 (SD 카드나 파일 시스템이 있는 경우)
// 방법 2: 헤더 파일로 변환하여 include (권장)

// 임시로 텍스트 파일의 데이터를 직접 포함시키는 방법
// 실제로는 cur_data.txt와 ref_data.txt를 헤더 파일로 변환하여 include하는 것이 좋습니다.

// ================================================
// Buffers
// ================================================
static uint8_t cur_data[PIXELS];
static uint8_t ref_data[PIXELS];
static uint32_t result_buf[OUT_BLOCKS];

XAxiDma DmaCur, DmaRef, DmaOut;

// ================================================
// Load Data from Text File
// ================================================
// 텍스트 파일 형식: static const uint8_t cur_data[76800] = { ... };
// 파일을 읽어서 배열에 저장하는 함수
int load_frame_data(const char* filename, uint8_t* data, int size)
{
    FILE *fp;
    char line[1024];
    int value;
    int count = 0;
    int in_array = 0;
    
    fp = fopen(filename, "r");
    if (fp == NULL) {
        xil_printf("Error: Cannot open file %s\n", filename);
        return -1;
    }
    
    xil_printf("Loading data from %s...\n", filename);
    
    while (fgets(line, sizeof(line), fp) != NULL && count < size) {
        // 주석 라인 건너뛰기
        if (line[0] == '/' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        
        // 배열 시작 확인
        if (strstr(line, "{") != NULL) {
            in_array = 1;
        }
        
        if (in_array) {
            // 숫자 추출 (쉼표로 구분된 값들)
            char *token = strtok(line, ",}");
            while (token != NULL && count < size) {
                // 공백 제거
                while (*token == ' ' || *token == '\t') token++;
                
                // 숫자 변환
                if (sscanf(token, "%d", &value) == 1) {
                    if (value >= 0 && value <= 255) {
                        data[count++] = (uint8_t)value;
                    }
                }
                token = strtok(NULL, ",}");
            }
        }
        
        // 배열 종료 확인
        if (strstr(line, "}") != NULL) {
            break;
        }
    }
    
    fclose(fp);
    
    xil_printf("Loaded %d bytes from %s\n", count, filename);
    
    if (count != size) {
        xil_printf("Warning: Expected %d bytes, got %d bytes\n", size, count);
        return -1;
    }
    
    return 0;
}

// ================================================
// DMA Status Debug Print
// ================================================
void print_dma_status(XAxiDma *dma, const char *name)
{
    u32 mm2s_sr = XAxiDma_ReadReg(dma->RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
    u32 s2mm_sr = XAxiDma_ReadReg(dma->RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
    
    xil_printf("\n[%s]\n", name);
    xil_printf("  MM2S_SR = 0x%08X\n", mm2s_sr);
    xil_printf("  S2MM_SR = 0x%08X\n", s2mm_sr);
    
    if (mm2s_sr & XAXIDMA_IRQ_IOC_MASK) xil_printf("  MM2S IOC IRQ\n");
    if (mm2s_sr & XAXIDMA_IRQ_DELAY_MASK) xil_printf("  MM2S DLY IRQ\n");
    if (mm2s_sr & XAXIDMA_IRQ_ERROR_MASK) xil_printf("  MM2S ERROR!\n");
    
    if (s2mm_sr & XAXIDMA_IRQ_IOC_MASK) xil_printf("  S2MM IOC IRQ\n");
    if (s2mm_sr & XAXIDMA_IRQ_DELAY_MASK) xil_printf("  S2MM DLY IRQ\n");
    if (s2mm_sr & XAXIDMA_IRQ_ERROR_MASK) xil_printf("  S2MM ERROR!\n");
}

// ================================================
// DMA Init
// ================================================
int init_dma(XAxiDma *dma, int id)
{
    XAxiDma_Config *cfg = XAxiDma_LookupConfig(id);
    if (!cfg) {
        xil_printf("DMA config lookup failed for ID %d\n", id);
        return XST_FAILURE;
    }

    if (XAxiDma_CfgInitialize(dma, cfg) != XST_SUCCESS) {
        xil_printf("DMA config initialize failed for ID %d\n", id);
        return XST_FAILURE;
    }

    // DMA Reset
    XAxiDma_Reset(dma);
    while (!XAxiDma_ResetIsDone(dma)) {
        // Reset 완료 대기
    }

    return XST_SUCCESS;
}

// ================================================
// Motion Estimation IP 제어 함수
// ================================================
void me_reset(void)
{
    xil_printf("  [DEBUG] Setting reset...\n");
    // Reset 설정
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_RESET);
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    usleep(100);  // Reset 지연
    
    xil_printf("  [DEBUG] Clearing reset...\n");
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, 0x0);  // Reset 해제
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    usleep(100);
    
    xil_printf("  [DEBUG] Reset complete.\n");
}

void me_start(uint32_t block_count)
{
    // 1. Control Input 설정
    // ctrl_regs_i[31:0]: start=1, reset=0, threshold=0
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_START);
    
    // ctrl_regs_i[95:64]: block_cnt
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_2, block_count);
    
    // 2. ap_start 설정 (ap_ctrl 레지스터)
    Xil_Out32(ME_BASE + ME_AP_CTRL, ME_AP_START);
}

int me_is_done(void)
{
    // ap_ctrl 레지스터에서 ap_done 확인
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    return (ap_ctrl & ME_AP_DONE) != 0;
}

int me_is_idle(void)
{
    // ap_ctrl 레지스터에서 ap_idle 확인
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    return (ap_ctrl & ME_AP_IDLE) != 0;
}

uint32_t me_get_block_count(void)
{
    // ctrl_regs_o[31:0]에서 block_cnt 읽기
    return Xil_In32(ME_BASE + ME_CTRL_REGS_O_0);
}

// ================================================
// MAIN
// ================================================
int main()
{
    xil_printf("\n==== Motion Estimation with File Data ====\n");

    // -----------------------
    // Load Frame Data from Files
    // -----------------------
    xil_printf("Loading frame data from files...\n");
    
    // 방법 1: 파일에서 읽기 (파일 시스템이 있는 경우)
    // 주의: Vitis에서 파일 경로는 SD 카드나 플래시 메모리 경로를 사용해야 할 수 있습니다.
    // 예: "/mnt/sd/cur_data.txt" 또는 "0:/cur_data.txt"
    
    // SD 카드나 파일 시스템 경로로 수정 필요
    const char* cur_file = "/mnt/sd/cur_data.txt";  // 또는 실제 경로
    const char* ref_file = "/mnt/sd/ref_data.txt";  // 또는 실제 경로
    
    // 파일에서 데이터 로드 시도
    if (load_frame_data(cur_file, cur_data, PIXELS) != 0) {
        xil_printf("Warning: Failed to load cur_data.txt, using default values\n");
        // 기본값으로 채우기
        for (int i = 0; i < PIXELS; i++) {
            cur_data[i] = 100;
        }
    }
    
    if (load_frame_data(ref_file, ref_data, PIXELS) != 0) {
        xil_printf("Warning: Failed to load ref_data.txt, using default values\n");
        // 기본값으로 채우기
        for (int i = 0; i < PIXELS; i++) {
            ref_data[i] = 120;
        }
    }
    
    xil_printf("Frame data loaded successfully.\n");
    xil_printf("  cur_data[0-9]: ");
    for (int i = 0; i < 10; i++) {
        xil_printf("%d ", cur_data[i]);
    }
    xil_printf("\n");
    
    xil_printf("  ref_data[0-9]: ");
    for (int i = 0; i < 10; i++) {
        xil_printf("%d ", ref_data[i]);
    }
    xil_printf("\n");

    // 캐시 플러시 (DMA 전송 전)
    Xil_DCacheFlushRange((UINTPTR)cur_data, PIXELS);
    Xil_DCacheFlushRange((UINTPTR)ref_data, PIXELS);
    Xil_DCacheInvalidateRange((UINTPTR)result_buf, OUT_SIZE);

    // -----------------------
    // Initialize DMA
    // -----------------------
    xil_printf("Initializing DMA...\n");
    if (init_dma(&DmaCur, DMA_CUR_ID)) { 
        xil_printf("CUR DMA init failed\n"); 
        return -1; 
    }
    xil_printf("  [DEBUG] CUR DMA init OK\n");
    
    if (init_dma(&DmaRef, DMA_REF_ID)) { 
        xil_printf("REF DMA init failed\n"); 
        return -1; 
    }
    xil_printf("  [DEBUG] REF DMA init OK\n");
    
    if (init_dma(&DmaOut, DMA_OUT_ID)) { 
        xil_printf("OUT DMA init failed\n"); 
        return -1; 
    }
    xil_printf("  [DEBUG] OUT DMA init OK\n");

    xil_printf("DMA init complete.\n");

    print_dma_status(&DmaCur, "DMA_CUR initial");
    print_dma_status(&DmaRef, "DMA_REF initial");
    print_dma_status(&DmaOut, "DMA_OUT initial");

    // -----------------------
    // Motion Estimation IP Reset
    // -----------------------
    xil_printf("Resetting Motion Estimation IP...\n");
    me_reset();

    // -----------------------
    // OUT DMA (S2MM) - 결과 수신 준비
    // -----------------------
    xil_printf("Starting OUT DMA (S2MM)...\n");
    if (XAxiDma_SimpleTransfer(&DmaOut, (UINTPTR)result_buf, OUT_SIZE, XAXIDMA_DEVICE_TO_DMA) != XST_SUCCESS) {
        xil_printf("OUT S2MM FAILED\n");
        return -1;
    }

    // -----------------------
    // CUR DMA (MM2S) - Current Frame 전송
    // -----------------------
    xil_printf("Starting CUR DMA (MM2S)...\n");
    if (XAxiDma_SimpleTransfer(&DmaCur, (UINTPTR)cur_data, PIXELS, XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
        xil_printf("CUR MM2S FAILED\n");
        return -1;
    }

    // -----------------------
    // REF DMA (MM2S) - Reference Frame 전송
    // -----------------------
    xil_printf("Starting REF DMA (MM2S)...\n");
    if (XAxiDma_SimpleTransfer(&DmaRef, (UINTPTR)ref_data, PIXELS, XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
        xil_printf("REF MM2S FAILED\n");
        return -1;
    }

    xil_printf("All MM2S + S2MM Started.\n");

    print_dma_status(&DmaCur, "DMA_CUR running");
    print_dma_status(&DmaRef, "DMA_REF running");
    print_dma_status(&DmaOut, "DMA_OUT running");

    // -----------------------
    // Start Motion Estimation IP
    // -----------------------
    xil_printf("Starting Motion Estimation IP...\n");
    me_start(OUT_BLOCKS);  // block_count 전달

    // -----------------------
    // Wait for completion
    // -----------------------
    xil_printf("Waiting for Motion Estimation completion...\n");
    int timeout = 0;
    while (!me_is_done()) {
        timeout++;
        if (timeout > 1000000) {  // 타임아웃 (약 1초)
            xil_printf("Timeout: Motion Estimation did not complete\n");
            break;
        }
    }

    xil_printf("Motion Estimation DONE!\n\n");

    print_dma_status(&DmaCur, "DMA_CUR final");
    print_dma_status(&DmaRef, "DMA_REF final");
    print_dma_status(&DmaOut, "DMA_OUT final");

    // 캐시 무효화 (DMA 수신 후)
    Xil_DCacheInvalidateRange((UINTPTR)result_buf, OUT_SIZE);

    // -----------------------
    // Print results
    // -----------------------
    uint32_t block_count = me_get_block_count();
    xil_printf("Block Count = %d\n", block_count);

    xil_printf("\nFirst 10 results:\n");
    for (int i = 0; i < 10; i++) {
        xil_printf("Result[%d] = 0x%08X\n", i, result_buf[i]);
    }

    xil_printf("\n==== Motion Estimation Complete ====\n");

    return 0;
}

