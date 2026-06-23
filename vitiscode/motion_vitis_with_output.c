#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include <unistd.h>
#include <string.h>

// ================================================
// Motion Estimation Control Base Address
// ================================================
#define ME_BASE   XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR

// 레지스터 오프셋 정의
#define ME_AP_CTRL          0x00
#define ME_CTRL_REGS_I_0    0x10
#define ME_CTRL_REGS_I_1    0x14
#define ME_CTRL_REGS_I_2    0x18
#define ME_CTRL_REGS_I_CTRL 0x1C
#define ME_CTRL_REGS_O_0    0x24
#define ME_CTRL_REGS_O_1    0x28
#define ME_CTRL_REGS_O_2    0x2C
#define ME_CTRL_REGS_O_CTRL 0x30

// ap_ctrl 비트 마스크
#define ME_AP_START  (1 << 0)
#define ME_AP_DONE   (1 << 1)
#define ME_AP_IDLE   (1 << 2)
#define ME_AP_READY  (1 << 3)

// ctrl_regs_i 비트 마스크
#define ME_START     (1 << 0)
#define ME_RESET     (1 << 1)

// ================================================
// DMA IDs
// ================================================
#define DMA_CUR_ID   XPAR_AXI_DMA_CUR_DEVICE_ID
#define DMA_REF_ID   XPAR_AXI_DMA_REF_DEVICE_ID
#define DMA_OUT_ID   XPAR_AXI_DMA_CUR_DEVICE_ID

// ================================================
// Image sizes
// ================================================
#define IMG_W 320
#define IMG_H 240
#define PIXELS (IMG_W * IMG_H)
#define OUT_BLOCKS 300
#define OUT_SIZE   (OUT_BLOCKS * 4)

// 블록 크기 (16x16)
#define BLOCK_SIZE 16
#define BLOCKS_X (IMG_W / BLOCK_SIZE)  // 20
#define BLOCKS_Y (IMG_H / BLOCK_SIZE)  // 15

// ================================================
// Frame Data from Text Files
// ================================================
#include "cur_data.h"
#include "ref_data.h"

// ================================================
// Buffers
// ================================================
// result_buf: 각 블록의 Motion Vector (32bit per block)
// 형식: [MV_X(16bit) | MV_Y(16bit)]
static uint32_t result_buf[OUT_BLOCKS];

XAxiDma DmaCur, DmaRef, DmaOut;

// ================================================
// Motion Vector 구조체
// ================================================
typedef struct {
    int16_t x;  // Motion Vector X (-128 ~ +127)
    int16_t y;  // Motion Vector Y (-128 ~ +127)
} motion_vector_t;

// ================================================
// 결과 출력 함수
// ================================================
void print_motion_vectors(uint32_t* results, int num_blocks)
{
    xil_printf("\n==== Motion Vectors ====\n");
    xil_printf("Format: Block[Y][X] = (MV_X, MV_Y)\n");
    xil_printf("Total blocks: %d (%dx%d)\n\n", num_blocks, BLOCKS_X, BLOCKS_Y);
    
    // 블록별로 출력
    for (int by = 0; by < BLOCKS_Y; by++) {
        for (int bx = 0; bx < BLOCKS_X; bx++) {
            int idx = by * BLOCKS_X + bx;
            if (idx >= num_blocks) break;
            
            uint32_t mv_data = results[idx];
            // Motion Vector 추출 (16bit signed)
            int16_t mv_x = (int16_t)(mv_data & 0xFFFF);
            int16_t mv_y = (int16_t)((mv_data >> 16) & 0xFFFF);
            
            xil_printf("Block[%2d][%2d] = (%4d, %4d)  ", by, bx, mv_x, mv_y);
            
            // 한 줄에 5개씩 출력
            if ((bx + 1) % 5 == 0) {
                xil_printf("\n");
            }
        }
        xil_printf("\n");
    }
}

void print_motion_vectors_summary(uint32_t* results, int num_blocks)
{
    xil_printf("\n==== Motion Vectors Summary ====\n");
    
    int16_t min_x = 127, max_x = -128;
    int16_t min_y = 127, max_y = -128;
    int zero_mv_count = 0;
    
    for (int i = 0; i < num_blocks; i++) {
        uint32_t mv_data = results[i];
        int16_t mv_x = (int16_t)(mv_data & 0xFFFF);
        int16_t mv_y = (int16_t)((mv_data >> 16) & 0xFFFF);
        
        if (mv_x < min_x) min_x = mv_x;
        if (mv_x > max_x) max_x = mv_x;
        if (mv_y < min_y) min_y = mv_y;
        if (mv_y > max_y) max_y = mv_y;
        
        if (mv_x == 0 && mv_y == 0) {
            zero_mv_count++;
        }
    }
    
    xil_printf("MV_X range: [%d, %d]\n", min_x, max_x);
    xil_printf("MV_Y range: [%d, %d]\n", min_y, max_y);
    xil_printf("Zero motion vectors: %d / %d (%.1f%%)\n", 
                zero_mv_count, num_blocks, 
                (float)zero_mv_count * 100.0f / num_blocks);
}

// ================================================
// 결과를 파일로 저장 (선택적)
// ================================================
int save_results_to_file(const char* filename, uint32_t* results, int num_blocks)
{
    FILE *fp;
    
    // 파일 시스템이 있는 경우에만 사용 가능
    // SD 카드나 플래시 메모리 경로 사용
    fp = fopen(filename, "w");
    if (fp == NULL) {
        xil_printf("Warning: Cannot open file %s for writing\n", filename);
        xil_printf("  (File system may not be available)\n");
        return -1;
    }
    
    fprintf(fp, "// Motion Estimation Results\n");
    fprintf(fp, "// Format: Block[Y][X] = (MV_X, MV_Y)\n");
    fprintf(fp, "// Total blocks: %d (%dx%d)\n\n", num_blocks, BLOCKS_X, BLOCKS_Y);
    
    fprintf(fp, "static const uint32_t motion_vectors[%d] = {\n", num_blocks);
    
    for (int by = 0; by < BLOCKS_Y; by++) {
        fprintf(fp, "    // Row %d\n", by);
        for (int bx = 0; bx < BLOCKS_X; bx++) {
            int idx = by * BLOCKS_X + bx;
            if (idx >= num_blocks) break;
            
            uint32_t mv_data = results[idx];
            int16_t mv_x = (int16_t)(mv_data & 0xFFFF);
            int16_t mv_y = (int16_t)((mv_data >> 16) & 0xFFFF);
            
            fprintf(fp, "    0x%08X,  // Block[%2d][%2d] = (%4d, %4d)\n", 
                    mv_data, by, bx, mv_x, mv_y);
        }
        fprintf(fp, "\n");
    }
    
    fprintf(fp, "};\n");
    fclose(fp);
    
    xil_printf("Results saved to %s\n", filename);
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

    XAxiDma_Reset(dma);
    while (!XAxiDma_ResetIsDone(dma)) {}

    return XST_SUCCESS;
}

// ================================================
// Motion Estimation IP 제어
// ================================================
void me_reset(void)
{
    xil_printf("  [DEBUG] Setting reset...\n");
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_RESET);
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    usleep(100);
    
    xil_printf("  [DEBUG] Clearing reset...\n");
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, 0x0);
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    usleep(100);
    
    xil_printf("  [DEBUG] Reset complete.\n");
}

void me_start(uint32_t block_count)
{
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_START);
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_2, block_count);
    Xil_Out32(ME_BASE + ME_AP_CTRL, ME_AP_START);
}

int me_is_done(void)
{
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    return (ap_ctrl & ME_AP_DONE) != 0;
}

int me_is_idle(void)
{
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    return (ap_ctrl & ME_AP_IDLE) != 0;
}

uint32_t me_get_block_count(void)
{
    return Xil_In32(ME_BASE + ME_CTRL_REGS_O_0);
}

// ================================================
// MAIN
// ================================================
int main()
{
    xil_printf("\n==== Motion Estimation with Text File Data ====\n");

    // 텍스트 파일에서 데이터가 로드되었는지 확인
    xil_printf("Frame data from text files:\n");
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

    Xil_DCacheFlushRange((UINTPTR)cur_data, PIXELS);
    Xil_DCacheFlushRange((UINTPTR)ref_data, PIXELS);
    Xil_DCacheInvalidateRange((UINTPTR)result_buf, OUT_SIZE);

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

    xil_printf("Resetting Motion Estimation IP...\n");
    me_reset();

    xil_printf("Starting OUT DMA (S2MM)...\n");
    if (XAxiDma_SimpleTransfer(&DmaOut, (UINTPTR)result_buf, OUT_SIZE,
                               XAXIDMA_DEVICE_TO_DMA) != XST_SUCCESS) {
        xil_printf("OUT S2MM FAILED\n");
        return -1;
    }

    xil_printf("Starting CUR DMA (MM2S)...\n");
    if (XAxiDma_SimpleTransfer(&DmaCur, (UINTPTR)cur_data, PIXELS,
                               XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
        xil_printf("CUR MM2S FAILED\n");
        return -1;
    }

    xil_printf("Starting REF DMA (MM2S)...\n");
    if (XAxiDma_SimpleTransfer(&DmaRef, (UINTPTR)ref_data, PIXELS,
                               XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
        xil_printf("REF MM2S FAILED\n");
        return -1;
    }

    xil_printf("All MM2S + S2MM Started.\n");

    print_dma_status(&DmaCur, "DMA_CUR running");
    print_dma_status(&DmaRef, "DMA_REF running");
    print_dma_status(&DmaOut, "DMA_OUT running");

    xil_printf("Starting Motion Estimation IP...\n");
    me_start(OUT_BLOCKS);

    xil_printf("Waiting for Motion Estimation completion...\n");
    int timeout = 0;
    while (!me_is_done()) {
        timeout++;
        if (timeout > 1000000) {
            xil_printf("Timeout: Motion Estimation did not complete\n");
            break;
        }
    }

    xil_printf("Motion Estimation DONE!\n\n");

    print_dma_status(&DmaCur, "DMA_CUR final");
    print_dma_status(&DmaRef, "DMA_REF final");
    print_dma_status(&DmaOut, "DMA_OUT final");

    Xil_DCacheInvalidateRange((UINTPTR)result_buf, OUT_SIZE);

    // -----------------------
    // Print Results
    // -----------------------
    uint32_t block_count = me_get_block_count();
    xil_printf("\n==== Results ====\n");
    xil_printf("Block Count = %d\n", block_count);

    // Raw 데이터 출력 (처음 10개)
    xil_printf("\nFirst 10 raw results (hex):\n");
    for (int i = 0; i < 10 && i < OUT_BLOCKS; i++) {
        xil_printf("  result_buf[%d] = 0x%08X\n", i, result_buf[i]);
    }

    // Motion Vector 상세 출력
    print_motion_vectors(result_buf, OUT_BLOCKS);
    
    // Motion Vector 요약 출력
    print_motion_vectors_summary(result_buf, OUT_BLOCKS);

    // -----------------------
    // Save Results to File (선택적)
    // -----------------------
    // 파일 시스템이 있는 경우에만 사용 가능
    // save_results_to_file("/mnt/sd/motion_results.txt", result_buf, OUT_BLOCKS);

    xil_printf("\n==== Motion Estimation Complete ====\n");

    return 0;
}

