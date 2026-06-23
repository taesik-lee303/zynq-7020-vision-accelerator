#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include <unistd.h>     // usleep() 지원
#include <string.h>

// ================================================
// Frame Data Headers
// ================================================
// 텍스트 파일을 헤더 파일로 변환하여 include
// 방법: cur_data.txt와 ref_data.txt를 .h 파일로 복사하고
// 배열 선언 부분만 남기고 include
// 예: #include "cur_data.h"
//     #include "ref_data.h"

// 임시로 직접 include (파일 경로는 프로젝트에 맞게 수정)
// #include "cur_data.h"
// #include "ref_data.h"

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

// ================================================
// Buffers
// ================================================
// 헤더 파일에서 데이터를 가져오는 경우:
// extern const uint8_t cur_data[PIXELS];
// extern const uint8_t ref_data[PIXELS];

// 또는 로컬 배열로 복사:
static uint8_t cur_data[PIXELS];
static uint8_t ref_data[PIXELS];
static uint32_t result_buf[OUT_BLOCKS];

XAxiDma DmaCur, DmaRef, DmaOut;

// ================================================
// Copy Data from Header File
// ================================================
// 헤더 파일의 const 배열을 로컬 배열로 복사하는 함수
// (필요한 경우에만 사용)
void copy_frame_data(const uint8_t* src, uint8_t* dst, int size)
{
    memcpy(dst, src, size);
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
    xil_printf("\n==== Motion Estimation with Header Data ====\n");

    // -----------------------
    // Load Frame Data from Headers
    // -----------------------
    xil_printf("Loading frame data from header files...\n");
    
    // 방법 1: 헤더 파일에서 직접 사용 (extern 선언 사용 시)
    // cur_data와 ref_data는 헤더 파일에서 정의됨
    
    // 방법 2: 헤더 파일의 데이터를 로컬 배열로 복사
    // copy_frame_data(extern_cur_data, cur_data, PIXELS);
    // copy_frame_data(extern_ref_data, ref_data, PIXELS);
    
    // 방법 3: 텍스트 파일을 헤더 파일로 변환하여 include
    // 현재는 임시로 기본값 사용
    // 실제 사용 시: cur_data.h와 ref_data.h를 생성하여 include
    
    // 임시: 기본값으로 채우기 (실제로는 헤더 파일에서 가져옴)
    for (int i = 0; i < PIXELS; i++) {
        cur_data[i] = 100;
        ref_data[i] = 120;
    }
    
    xil_printf("Frame data loaded.\n");
    xil_printf("  cur_data[0-9]: ");
    for (int i = 0; i < 10; i++) {
        xil_printf("%d ", cur_data[i]);
    }
    xil_printf("\n");

    Xil_DCacheFlushRange((UINTPTR)cur_data, PIXELS);
    Xil_DCacheFlushRange((UINTPTR)ref_data, PIXELS);
    Xil_DCacheInvalidateRange((UINTPTR)result_buf, OUT_SIZE);

    xil_printf("Initializing DMA...\n");
    if (init_dma(&DmaCur, DMA_CUR_ID)) return -1;
    xil_printf("  [DEBUG] CUR DMA init OK\n");
    
    if (init_dma(&DmaRef, DMA_REF_ID)) return -1;
    xil_printf("  [DEBUG] REF DMA init OK\n");
    
    if (init_dma(&DmaOut, DMA_OUT_ID)) return -1;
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

    xil_printf("Block Count = %d\n", me_get_block_count());

    xil_printf("\nFirst 10 results:\n");
    for (int i = 0; i < 10; i++)
        xil_printf("Result[%d] = 0x%08X\n", i, result_buf[i]);

    xil_printf("\n==== Motion Estimation Complete ====\n");

    return 0;
}

