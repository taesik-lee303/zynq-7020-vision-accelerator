#include <stdio.h>
#include "xparameters.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include "xil_io.h"
#include "xtime_l.h"

/* =========================================================
 * Image parameters
 * ========================================================= */
#define WIDTH   320
#define HEIGHT  240
#define PIXELS  (WIDTH * HEIGHT)

 /* =========================================================
  * Motion Estimation IP (HW)
  * ========================================================= */
#define ME_BASE     XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#define ME_AP_CTRL  0x00

  /* =========================================================
   * DMA Device IDs (xparameters.h ±‚¡ÿ)
   * ========================================================= */
#define DMA_IN_ID   XPAR_AXIDMA_0_DEVICE_ID
#define DMA_OUT_ID  XPAR_AXIDMA_1_DEVICE_ID

XAxiDma DmaIn;
XAxiDma DmaOut;

/* =========================================================
 * Buffers
 * ========================================================= */
static unsigned char cur_buf[PIXELS]  __attribute__((aligned(64)));
static unsigned char out_buf[PIXELS]  __attribute__((aligned(64)));

/* =========================================================
 * ARM-only processing (dummy algorithm)
 * ========================================================= */
void arm_only_processing(unsigned char* in, unsigned char* out)
{
    for (int i = 0; i < PIXELS; i++) {
        out[i] = (in[i] + 5) >> 3;
    }
}

/* =========================================================
 * DMA init
 * ========================================================= */
int init_dma(XAxiDma* dma, int id)
{
    XAxiDma_Config* cfg = XAxiDma_LookupConfig(id);
    if (!cfg) return XST_FAILURE;

    if (XAxiDma_CfgInitialize(dma, cfg) != XST_SUCCESS)
        return XST_FAILURE;

    XAxiDma_IntrDisable(dma, XAXIDMA_IRQ_ALL_MASK,
        XAXIDMA_DMA_TO_DEVICE);
    XAxiDma_IntrDisable(dma, XAXIDMA_IRQ_ALL_MASK,
        XAXIDMA_DEVICE_TO_DMA);
    return XST_SUCCESS;
}

/* =========================================================
 * MAIN
 * ========================================================= */
int main()
{
    XTime t_start, t_end;
    double time_arm_ms, time_hw_ms;

    xil_printf("\n==== ARM-only vs ARM+HW Time Measurement ====\n");

    /* -----------------------------------------------------
     * Input initialization
     * ----------------------------------------------------- */
    for (int i = 0; i < PIXELS; i++)
        cur_buf[i] = i & 0xFF;

    Xil_DCacheFlushRange((UINTPTR)cur_buf, PIXELS);

    /* =====================================================
     * 1?? ARM-only measurement
     * ===================================================== */
    xil_printf("\n[1] ARM-only processing\n");

    XTime_GetTime(&t_start);

    arm_only_processing(cur_buf, out_buf);

    XTime_GetTime(&t_end);

    time_arm_ms =
        (double)(t_end - t_start) * 1000.0 / COUNTS_PER_SECOND;

    xil_printf("ARM-only Time = %d.%03d ms\n",
        (int)time_arm_ms,
        (int)(time_arm_ms * 1000) % 1000);

    /* -----------------------------------------------------
     * Cache maintenance before HW run
     * ----------------------------------------------------- */
    Xil_DCacheFlushRange((UINTPTR)cur_buf, PIXELS);
    Xil_DCacheInvalidateRange((UINTPTR)out_buf, PIXELS);

    /* =====================================================
     * DMA init (once)
     * ===================================================== */
    if (init_dma(&DmaIn, DMA_IN_ID) != XST_SUCCESS ||
        init_dma(&DmaOut, DMA_OUT_ID) != XST_SUCCESS)
    {
        xil_printf("DMA init failed\n");
        return -1;
    }

    /* =====================================================
     * 2?? ARM + HW measurement
     * ===================================================== */
    xil_printf("\n[2] ARM + HW processing\n");

    XTime_GetTime(&t_start);

    /* (1) Start S2MM first */
    XAxiDma_SimpleTransfer(
        &DmaOut,
        (UINTPTR)out_buf,
        PIXELS,
        XAXIDMA_DEVICE_TO_DMA
    );

    /* (2) Send input frame */
    XAxiDma_SimpleTransfer(
        &DmaIn,
        (UINTPTR)cur_buf,
        PIXELS,
        XAXIDMA_DMA_TO_DEVICE
    );

    /* (3) Start HW IP */
    Xil_Out32(ME_BASE + ME_AP_CTRL, 0x01);

    /* (4) Poll HW done */
    while ((Xil_In32(ME_BASE + ME_AP_CTRL) & 0x2) == 0);

    XTime_GetTime(&t_end);

    time_hw_ms =
        (double)(t_end - t_start) * 1000.0 / COUNTS_PER_SECOND;

    Xil_DCacheInvalidateRange((UINTPTR)out_buf, PIXELS);

    xil_printf("ARM + HW Time = %d.%03d ms\n",
        (int)time_hw_ms,
        (int)(time_hw_ms * 1000) % 1000);

    /* =====================================================
     * Speed-up
     * ===================================================== */
     //  xil_printf("\nSpeed-up = %.2f x\n", time_arm_ms / time_hw_ms);

    xil_printf("\n==== DONE ====\n");

    while (1);
    return 0;
}
