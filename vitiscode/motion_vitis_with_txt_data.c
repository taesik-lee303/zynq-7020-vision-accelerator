#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xaxidma.h"
#include <string.h>
// usleep 대신 simple_delay_us 사용하므로 unistd.h 제거 가능
// #include <unistd.h>

// ================================================
// Motion Estimation Control Base Address
// ================================================
#ifdef XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
// 일반적인 HLS IP 이름 (motion_estimation_top_0) 사용 시
#define ME_BASE   XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#elif defined(XPAR_XMOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR)
// 일부 플랫폼에서는 접두사에 X 가 붙는 경우가 있음 (XMOTION_ESTIMATION_TOP_0)
#define ME_BASE   XPAR_XMOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR
#else
#error "Motion Estimation IP base address macro not defined in xparameters.h"
#endif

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
// 참고: ap_continue는 하드웨어에서 Constant IP (Value=1)로 연결되어 있으므로
//       코드에서 제어할 필요 없음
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
// DMA_OUT_ID는 FINN NPU 전용이므로 Motion Estimation 코드에서는 사용하지 않음
// FINN NPU를 사용하는 경우 별도로 정의 필요
// #define DMA_OUT_ID   XPAR_AXI_DMA_OUT_DEVICE_ID

// ================================================
// Image sizes
// ================================================
#define IMG_W 320
#define IMG_H 240
#define PIXELS (IMG_W * IMG_H)
#define OUT_BLOCKS 300
#define OUT_SIZE   (OUT_BLOCKS * 4)

// Motion Estimation IP 파라미터 (HLS 코드와 일치해야 함)
#define BLOCK_SIZE 16
#define SEARCH_RANGE 4
#define SEARCH_WIN (2*SEARCH_RANGE + BLOCK_SIZE)  // 24

// IP가 필요한 데이터량 계산
// 각 블록마다:
//   - Current Block: BLOCK_SIZE x BLOCK_SIZE = 256 픽셀
//   - Reference Search Window: SEARCH_WIN x SEARCH_WIN = 576 픽셀
// 총 300 블록:
//   - Current 총 필요량: 300 * 256 = 76,800 bytes (PIXELS와 일치)
//   - Reference 총 필요량: 300 * 576 = 172,800 bytes (PIXELS보다 큼!)
#define REF_PIXELS_PER_BLOCK (SEARCH_WIN * SEARCH_WIN)  // 576
#define TOTAL_REF_PIXELS_NEEDED (OUT_BLOCKS * REF_PIXELS_PER_BLOCK)  // 172,800
#define TOTAL_REF_BYTES_NEEDED TOTAL_REF_PIXELS_NEEDED  // 172,800

// ================================================
// Frame Data from Text Files
// ================================================
// 방법: 텍스트 파일을 헤더 파일로 변환하여 include
// 헤더 파일이 생성되었으므로 include
#include "cur_data.h"
#include "ref_data.h"

// ================================================
// Buffers
// ================================================
// 헤더 파일의 const 배열을 수정 가능한 배열로 복사
// DMA 전송을 위해서는 수정 가능한 메모리가 필요함
static uint8_t cur_data_buffer[PIXELS];
// Reference Frame 버퍼: IP가 필요한 만큼 확장
// IP는 각 블록마다 SEARCH_WIN x SEARCH_WIN 크기의 Reference Window를 읽음
// 총 300 블록 * 576 픽셀 = 172,800 bytes 필요
static uint8_t ref_data_buffer[TOTAL_REF_BYTES_NEEDED];  // 172,800 bytes
static uint32_t result_buf[OUT_BLOCKS];

XAxiDma DmaCur, DmaRef;
// DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 선언하지 않음
// FINN NPU를 사용하는 경우 별도로 선언 필요
// XAxiDma DmaOut;

// ================================================
// Simple Delay Function (usleep 대체)
// ================================================
void simple_delay_us(int microseconds)
{
    // 간단한 루프로 지연 구현 (정확도는 낮지만 동작함)
    // 주의: CPU 클럭에 따라 조정 필요
    volatile int count = microseconds * 100;  // 대략적인 값
    for (volatile int i = 0; i < count; i++) {
        // 빈 루프
    }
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
    while (!XAxiDma_ResetIsDone(dma)) {}
    
    // 추가 대기 (리셋 완료 후 안정화)
    simple_delay_us(100);

    return XST_SUCCESS;
}

// ================================================
// DMA 상태 확인 및 리셋 (필요시)
// ================================================
int check_and_reset_dma_channel(XAxiDma *dma, int is_mm2s)
{
    u32 status_reg;
    u32 offset;
    u32 cr_reg;
    u32 cr_offset;
    
    if (is_mm2s) {
        offset = XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET;
        cr_offset = XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET;
    } else {
        offset = XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET;
        cr_offset = XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET;
    }
    
    status_reg = XAxiDma_ReadReg(dma->RegBase, offset);
    xil_printf("  [DEBUG] DMA status before check: 0x%08X\n", status_reg);
    
    // 상태 레지스터가 0이 아니면 리셋 필요
    if (status_reg != 0x00000000) {
        xil_printf("  [WARN] DMA channel not idle (0x%08X), resetting...\n", status_reg);
        
        // Control Register 읽기
        cr_reg = XAxiDma_ReadReg(dma->RegBase, cr_offset);
        xil_printf("  [DEBUG] DMA CR before reset: 0x%08X\n", cr_reg);
        
        // 전체 DMA 리셋
        XAxiDma_Reset(dma);
        while (!XAxiDma_ResetIsDone(dma)) {}
        
        simple_delay_us(200);  // 리셋 후 충분한 대기
        
        // 리셋 후 상태 확인
        status_reg = XAxiDma_ReadReg(dma->RegBase, offset);
        xil_printf("  [DEBUG] DMA status after reset: 0x%08X\n", status_reg);
        
        // Control Register를 읽어서 RUNSTOP 비트 확인
        cr_reg = XAxiDma_ReadReg(dma->RegBase, cr_offset);
        xil_printf("  [DEBUG] DMA CR after reset: 0x%08X\n", cr_reg);
        
        // RUNSTOP 비트가 0이면 1로 설정 (Run 상태로 변경)
        // 이렇게 하면 halted 비트가 자동으로 클리어됨
        if (!(cr_reg & XAXIDMA_CR_RUNSTOP_MASK)) {
            xil_printf("  [DEBUG] Setting RUNSTOP bit to 1 (Run)...\n");
            cr_reg |= XAXIDMA_CR_RUNSTOP_MASK;
            XAxiDma_WriteReg(dma->RegBase, cr_offset, cr_reg);
            simple_delay_us(100);
            
            // 상태 확인
            status_reg = XAxiDma_ReadReg(dma->RegBase, offset);
            xil_printf("  [DEBUG] DMA status after RUNSTOP=1: 0x%08X\n", status_reg);
        }
        
        // IRQ 비트 클리어 (IRQ는 1을 쓰면 클리어됨)
        if (status_reg & XAXIDMA_IRQ_ALL_MASK) {
            xil_printf("  [DEBUG] Clearing IRQ bits...\n");
            XAxiDma_WriteReg(dma->RegBase, offset, status_reg & XAXIDMA_IRQ_ALL_MASK);
            simple_delay_us(50);
            
            status_reg = XAxiDma_ReadReg(dma->RegBase, offset);
            xil_printf("  [DEBUG] DMA status after IRQ clear: 0x%08X\n", status_reg);
        }
        
        // 최종 상태 확인 (halted 비트는 RUNSTOP=1이면 자동으로 클리어됨)
        if (status_reg & XAXIDMA_HALTED_MASK) {
            xil_printf("  [WARN] DMA still halted after RUNSTOP=1: 0x%08X\n", status_reg);
        } else {
            xil_printf("  [DEBUG] DMA channel is ready (halted cleared)\n");
        }
    } else {
        xil_printf("  [DEBUG] DMA channel is idle\n");
    }
    
    return XST_SUCCESS;
}

// ================================================
// Motion Estimation IP 제어
// ================================================
void me_reset(void)
{
    xil_printf("  [DEBUG] Setting reset...\n");
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_RESET);
    xil_printf("  [DEBUG] Reset register written\n");
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    simple_delay_us(100);  // usleep 대신 simple_delay_us 사용
    xil_printf("  [DEBUG] Wait complete\n");
    
    xil_printf("  [DEBUG] Clearing reset...\n");
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, 0x0);
    xil_printf("  [DEBUG] Reset cleared\n");
    
    xil_printf("  [DEBUG] Waiting 100us...\n");
    simple_delay_us(100);  // usleep 대신 simple_delay_us 사용
    xil_printf("  [DEBUG] Wait complete\n");
    
    xil_printf("  [DEBUG] Reset complete.\n");
}

// IP 주소 테스트 함수
void test_ip_addresses(void)
{
    xil_printf("\n==== IP Address Test ====\n");
    xil_printf("xparameters.h ME_BASE: 0x%08X\n", ME_BASE);
    
    // DMA IP 주소 확인 (AXI 버스가 작동하는지 확인)
    xil_printf("\nChecking DMA IP addresses (to verify AXI bus is working):\n");
    // xparameters.h에서 직접 읽기
    uint32_t dma_cur_base = XPAR_AXI_DMA_CUR_BASEADDR;
    uint32_t dma_ref_base = XPAR_AXI_DMA_REF_BASEADDR;
    
    xil_printf("  DMA_CUR Base (from xparameters.h): 0x%08X\n", dma_cur_base);
    xil_printf("  DMA_REF Base (from xparameters.h): 0x%08X\n", dma_ref_base);
    
    if (dma_cur_base != 0) {
        uint32_t dma_cur_sr = Xil_In32(dma_cur_base + 0x04);  // MM2S_SR
        xil_printf("  DMA_CUR MM2S_SR read: 0x%08X", dma_cur_sr);
        if (dma_cur_sr != 0x00000000 && dma_cur_sr != 0xFFFFFFFF) {
            xil_printf(" <-- DMA accessible! AXI bus is working.");
        } else {
            xil_printf(" <-- DMA not accessible! AXI bus may not be working.");
        }
        xil_printf("\n");
    }
    
    if (dma_ref_base != 0) {
        uint32_t dma_ref_sr = Xil_In32(dma_ref_base + 0x04);  // MM2S_SR
        xil_printf("  DMA_REF MM2S_SR read: 0x%08X", dma_ref_sr);
        if (dma_ref_sr != 0x00000000 && dma_ref_sr != 0xFFFFFFFF) {
            xil_printf(" <-- DMA accessible! AXI bus is working.");
        } else {
            xil_printf(" <-- DMA not accessible! AXI bus may not be working.");
        }
        xil_printf("\n");
    }
    
    // Motion Estimation IP 주소 상세 확인
    xil_printf("\nMotion Estimation IP detailed check:\n");
    xil_printf("  Expected Base Address (Vivado): 0x40000000\n");
    xil_printf("  Code Base Address (xparameters.h): 0x%08X\n", ME_BASE);
    
    // 여러 레지스터 읽기 시도
    xil_printf("  Reading multiple registers:\n");
    for (int offset = 0; offset < 0x40; offset += 4) {
        uint32_t val = Xil_In32(ME_BASE + offset);
        if (val != 0x00000000 && val != 0xFFFFFFFF) {
            xil_printf("    Offset 0x%02X: 0x%08X <-- Non-zero value!\n", offset, val);
        }
    }
    
    // 여러 가능한 주소 테스트 (더 넓은 범위)
    xil_printf("\nScanning for Motion Estimation IP:\n");
    uint32_t test_addresses[] = {
        0x40000000,  // 현재 사용 중
        0x40400000,  // 다음 가능한 주소
        0x40800000,  // 또 다른 가능한 주소
        0x43C00000,  // 일반적인 HLS IP 주소 범위
        0x43C10000,  // 다음 가능한 주소
        0x43C20000,  // 또 다른 가능한 주소
        0x43C30000,  // 추가 가능한 주소
        0x43C40000,  // 추가 가능한 주소
        0x43C50000,  // 추가 가능한 주소
    };
    
    int found_ip = 0;
    for (int i = 0; i < 9; i++) {
        uint32_t addr = test_addresses[i];
        uint32_t ap_ctrl = Xil_In32(addr + ME_AP_CTRL);
        uint32_t ctrl_i_0 = Xil_In32(addr + ME_CTRL_REGS_I_0);
        
        xil_printf("  Address 0x%08X: AP_CTRL=0x%08X, CTRL_REGS_I_0=0x%08X", addr, ap_ctrl, ctrl_i_0);
        
        // 0xFFFFFFFF 또는 0x00000000이 아니면 IP가 있을 수 있음
        if (ap_ctrl != 0xFFFFFFFF && ap_ctrl != 0x00000000) {
            xil_printf(" <-- Possible IP!");
            found_ip = 1;
        }
        xil_printf("\n");
    }
    
    if (!found_ip) {
        xil_printf("\n[ERROR] Motion Estimation IP not found at any tested address!\n");
        xil_printf("[DEBUG] Possible causes:\n");
        xil_printf("  1. IP not included in bitstream\n");
        xil_printf("  2. AXI Interconnect not connected properly\n");
        xil_printf("  3. IP address range completely different\n");
        xil_printf("  4. IP in reset state (ap_rst_n = 0)\n");
        xil_printf("\n[ACTION REQUIRED]:\n");
        xil_printf("  1. Check Vivado Address Editor for motion_estimation_top_0\n");
        xil_printf("  2. Verify IP is in block design and connected\n");
        xil_printf("  3. Regenerate bitstream\n");
        xil_printf("  4. Export hardware with bitstream\n");
        xil_printf("  5. Update Vitis platform\n");
    }
    xil_printf("\n");
}

void me_start(uint32_t block_count)
{
    xil_printf("  [DEBUG] Starting Motion Estimation IP...\n");
    xil_printf("  [DEBUG] Block count: %d\n", block_count);
    
    // ============================================
    // ap_ctrl (AXI4-Lite) 인터페이스 기반 제어
    // ============================================
    // - ap_start / ap_done / ap_idle / ap_ready 비트는
    //   ME_AP_CTRL(0x00) 레지스터에 매핑되어 있음.
    // - ctrl_regs->start/done 등은 별도의 AXI4-Lite 레지스터
    //   (ME_CTRL_REGS_I_0, ME_CTRL_REGS_I_2 등)에 매핑됨.
    
    // 0. 초기 상태 확인
    uint32_t ap_ctrl_init = Xil_In32(ME_BASE + ME_AP_CTRL);
    xil_printf("  [DEBUG] AP_CTRL initial: 0x%08X\n", ap_ctrl_init);
    xil_printf("  [DEBUG] AP_START: %d, AP_DONE: %d, AP_IDLE: %d, AP_READY: %d\n",
               (ap_ctrl_init & ME_AP_START) ? 1 : 0,
               (ap_ctrl_init & ME_AP_DONE) ? 1 : 0,
               (ap_ctrl_init & ME_AP_IDLE) ? 1 : 0,
               (ap_ctrl_init & ME_AP_READY) ? 1 : 0);
    
    // IP가 응답하는지 확인 (모든 비트가 0이면 문제)
    if (ap_ctrl_init == 0x00000000) {
        xil_printf("  [WARN] AP_CTRL is all zeros - IP may not be responding\n");
        xil_printf("  [DEBUG] Checking if IP base address is correct...\n");
        xil_printf("  [DEBUG] ME_BASE: 0x%08X\n", ME_BASE);
        
        // 다른 레지스터 읽기 테스트
        uint32_t test_reg = Xil_In32(ME_BASE + ME_CTRL_REGS_I_0);
        xil_printf("  [DEBUG] CTRL_REGS_I_0 read test: 0x%08X\n", test_reg);
        
        if (test_reg == 0xFFFFFFFF || test_reg == 0x00000000) {
            xil_printf("  [ERROR] IP may not be accessible at this address!\n");
            xil_printf("  [DEBUG] Running address scan to find correct IP address...\n");
            
            // 주소 스캔 실행
            test_ip_addresses();
            
            xil_printf("  [ERROR] Please check:\n");
            xil_printf("    1. Vivado Address Editor: motion_estimation_top_0 Base Address\n");
            xil_printf("    2. Vitis xparameters.h: XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR\n");
            xil_printf("    3. These addresses must match!\n");
            return;
        }
    }
    
    // AP_IDLE 또는 AP_READY 확인 (IP가 준비되었는지)
    if (!(ap_ctrl_init & ME_AP_IDLE) && !(ap_ctrl_init & ME_AP_READY)) {
        xil_printf("  [WARN] IP may not be idle/ready, waiting...\n");
        int ready_timeout = 0;
        while (ready_timeout < 10000) {
            ap_ctrl_init = Xil_In32(ME_BASE + ME_AP_CTRL);
            if ((ap_ctrl_init & ME_AP_IDLE) || (ap_ctrl_init & ME_AP_READY)) {
                xil_printf("  [DEBUG] IP is now idle/ready\n");
                break;
            }
            simple_delay_us(10);
            ready_timeout++;
        }
    }
    
    // 1. 먼저 block_count 설정
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_2, block_count);
    simple_delay_us(100);
    
    // 2. ctrl_regs_i_0에 start=1 설정 (reset=0)
    //    중요: HLS IP는 ctrl_regs->start를 먼저 확인함
    //    ctrl_regs->start가 0이면 IP가 바로 리턴함
    Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_START);
    simple_delay_us(100);
    
    // 3. 레지스터 값 확인 및 검증
    uint32_t ctrl_i_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_0);
    uint32_t ctrl_i_2 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_2);
    xil_printf("  [DEBUG] CTRL_REGS_I_0: 0x%08X\n", ctrl_i_0);
    xil_printf("  [DEBUG] CTRL_REGS_I_2: 0x%08X\n", ctrl_i_2);
    
    if (!(ctrl_i_0 & ME_START)) {
        xil_printf("  [ERROR] CTRL_REGS_I_0 start bit not set!\n");
        xil_printf("  [DEBUG] Retrying CTRL_REGS_I_0 write...\n");
        Xil_Out32(ME_BASE + ME_CTRL_REGS_I_0, ME_START);
        simple_delay_us(100);
        ctrl_i_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_0);
        xil_printf("  [DEBUG] CTRL_REGS_I_0 after retry: 0x%08X\n", ctrl_i_0);
        
        if (!(ctrl_i_0 & ME_START)) {
            xil_printf("  [ERROR] CTRL_REGS_I_0 start bit still not set!\n");
            return;
        }
    }
    
    // 4. ap_start 설정 (AXI4-Lite 레지스터를 통해 제어)
    
    uint32_t ap_ctrl_before = Xil_In32(ME_BASE + ME_AP_CTRL);
    xil_printf("  [DEBUG] AP_CTRL before start: 0x%08X\n", ap_ctrl_before);
    
    // 방법 1: OR 연산으로 ap_start 비트 설정
    Xil_Out32(ME_BASE + ME_AP_CTRL, ap_ctrl_before | ME_AP_START);
    simple_delay_us(100);
    
    uint32_t ap_ctrl_after = Xil_In32(ME_BASE + ME_AP_CTRL);
    xil_printf("  [DEBUG] AP_CTRL after OR write: 0x%08X\n", ap_ctrl_after);
    
    // ap_start가 설정되지 않았으면 다른 방법 시도 (방어적 코드)
    if (!(ap_ctrl_after & ME_AP_START)) {
        xil_printf("  [WARN] AP_START not set with OR method, trying direct write...\n");
        
        // 방법 2: 직접 1로 설정 (ap_start 비트만)
        Xil_Out32(ME_BASE + ME_AP_CTRL, 0x00000001);
        simple_delay_us(100);
        
        ap_ctrl_after = Xil_In32(ME_BASE + ME_AP_CTRL);
        xil_printf("  [DEBUG] AP_CTRL after direct write: 0x%08X\n", ap_ctrl_after);
        
        if (!(ap_ctrl_after & ME_AP_START)) {
            xil_printf("  [WARN] AP_START still not set, trying pulse method...\n");
            
            // 방법 3: Pulse 방식 (0으로 클리어 후 1로 설정)
            Xil_Out32(ME_BASE + ME_AP_CTRL, 0x00000000);
            simple_delay_us(10);
            Xil_Out32(ME_BASE + ME_AP_CTRL, 0x00000001);
            simple_delay_us(100);
            
            ap_ctrl_after = Xil_In32(ME_BASE + ME_AP_CTRL);
            xil_printf("  [DEBUG] AP_CTRL after pulse: 0x%08X\n", ap_ctrl_after);
        }
    }
    
    // 5. 최종 ap_ctrl 확인
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    xil_printf("  [DEBUG] AP_CTRL final: 0x%08X\n", ap_ctrl);
    xil_printf("  [DEBUG] AP_START: %d, AP_DONE: %d, AP_IDLE: %d, AP_READY: %d\n",
               (ap_ctrl & ME_AP_START) ? 1 : 0,
               (ap_ctrl & ME_AP_DONE) ? 1 : 0,
               (ap_ctrl & ME_AP_IDLE) ? 1 : 0,
               (ap_ctrl & ME_AP_READY) ? 1 : 0);
    
    // 최종 확인: ap_start가 설정되었는지
    if (!(ap_ctrl & ME_AP_START)) {
        xil_printf("  [ERROR] AP_START still not set after all attempts!\n");
        xil_printf("  [DEBUG] This may indicate:\n");
        xil_printf("          1. Bitstream not updated with latest IP\n");
        xil_printf("          2. IP base address incorrect\n");
        xil_printf("          3. ap_ctrl_chain hardware port not connected properly\n");
    } else {
        xil_printf("  [DEBUG] AP_START successfully set!\n");
    }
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
    
    // IP 주소 확인 (디버깅용)
    xil_printf("IP Base Address Check:\n");
    xil_printf("  ME_BASE (from xparameters.h): 0x%08X\n", ME_BASE);
    xil_printf("  Testing IP accessibility...\n");
    uint32_t test_ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    xil_printf("  AP_CTRL read: 0x%08X\n", test_ap_ctrl);
    if (test_ap_ctrl == 0x00000000 || test_ap_ctrl == 0xFFFFFFFF) {
        xil_printf("  [WARN] IP may not be accessible at this address!\n");
        xil_printf("  [INFO] Running address scan...\n");
        test_ip_addresses();
        xil_printf("  [ERROR] Please check:\n");
        xil_printf("    1. Vivado Address Editor: motion_estimation_top_0 Base Address\n");
        xil_printf("    2. Vitis xparameters.h: XPAR_MOTION_ESTIMATION_TOP_0_S_AXI_CTRL_BASEADDR\n");
        xil_printf("    3. These addresses must match!\n");
    } else {
        xil_printf("  [OK] IP appears to be accessible\n");
    }
    xil_printf("\n");

    // 헤더 파일의 const 배열을 수정 가능한 버퍼로 복사
    xil_printf("Copying frame data from header files...\n");
    xil_printf("  Current frame: %d bytes\n", PIXELS);
    xil_printf("  Reference frame: %d bytes (IP needs %d bytes)\n", PIXELS, TOTAL_REF_BYTES_NEEDED);
    
    // Current Frame 복사
    for (int i = 0; i < PIXELS; i++) {
        cur_data_buffer[i] = cur_data[i];
    }
    
    // Reference Frame 복사 및 확장
    // IP는 각 블록마다 SEARCH_WIN x SEARCH_WIN 크기의 Reference Window를 읽음
    // 각 블록의 위치에 맞는 Reference Window를 준비해야 함
    // 
    // 각 블록(by, bx)에 대해:
    //   Reference Window 위치: (bx - SEARCH_RANGE, by - SEARCH_RANGE)에서 시작하는 24x24 영역
    //   경계 처리: 음수 좌표는 0으로 클리핑, 범위 초과는 마지막 픽셀 반복
    xil_printf("  Preparing reference frame buffer for each block...\n");
    xil_printf("  Each block needs a 24x24 Reference Window\n");
    
    int ref_buffer_idx = 0;
    for (int by = 0; by < IMG_H; by += BLOCK_SIZE) {
        for (int bx = 0; bx < IMG_W; bx += BLOCK_SIZE) {
            // 각 블록의 Reference Window 시작 위치 계산
            int ref_start_x = bx - SEARCH_RANGE;  // -4, 12, 28, ...
            int ref_start_y = by - SEARCH_RANGE;  // -4, 12, 28, ...
            
            // Reference Window (24x24) 준비
            for (int wy = 0; wy < SEARCH_WIN; wy++) {
                for (int wx = 0; wx < SEARCH_WIN; wx++) {
                    // Reference Frame 내의 실제 좌표 계산
                    int ref_x = ref_start_x + wx;
                    int ref_y = ref_start_y + wy;
                    
                    // 경계 처리: 클리핑
                    if (ref_x < 0) ref_x = 0;
                    if (ref_x >= IMG_W) ref_x = IMG_W - 1;
                    if (ref_y < 0) ref_y = 0;
                    if (ref_y >= IMG_H) ref_y = IMG_H - 1;
                    
                    // Reference Frame에서 픽셀 읽기
                    int ref_idx = ref_y * IMG_W + ref_x;
                    ref_data_buffer[ref_buffer_idx++] = ref_data[ref_idx];
                }
            }
        }
    }
    
    xil_printf("  Reference frame buffer prepared: %d bytes (expected: %d)\n", 
               ref_buffer_idx, TOTAL_REF_BYTES_NEEDED);
    
    if (ref_buffer_idx != TOTAL_REF_BYTES_NEEDED) {
        xil_printf("  [ERROR] Reference buffer size mismatch!\n");
        xil_printf("    Prepared: %d bytes\n", ref_buffer_idx);
        xil_printf("    Expected: %d bytes\n", TOTAL_REF_BYTES_NEEDED);
    }
    
    // 텍스트 파일에서 데이터가 로드되었는지 확인
    xil_printf("Frame data from text files:\n");
    xil_printf("  cur_data_buffer[0-9]: ");
    for (int i = 0; i < 10; i++) {
        xil_printf("%d ", cur_data_buffer[i]);
    }
    xil_printf("\n");
    
    xil_printf("  ref_data_buffer[0-9]: ");
    for (int i = 0; i < 10; i++) {
        xil_printf("%d ", ref_data_buffer[i]);
    }
    xil_printf("\n");

    Xil_DCacheFlushRange((UINTPTR)cur_data_buffer, PIXELS);
    Xil_DCacheFlushRange((UINTPTR)ref_data_buffer, TOTAL_REF_BYTES_NEEDED);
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
    
    // DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 초기화하지 않음
    // FINN NPU를 사용하는 경우 별도로 초기화 필요
    
    xil_printf("DMA init complete.\n");

    print_dma_status(&DmaCur, "DMA_CUR initial");
    print_dma_status(&DmaRef, "DMA_REF initial");
    // DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 출력 불필요

    xil_printf("Resetting Motion Estimation IP...\n");
    me_reset();

    // DMA 채널 상태 확인 및 리셋 (필요시)
    // 블록 디자인 구조에 맞게:
    // - DmaCur: MM2S (Current Frame 입력) + S2MM (Motion Estimation 결과 출력)
    // - DmaRef: MM2S (Reference Frame 입력)
    // - DmaOut: FINN NPU 전용 (현재 Motion Estimation 코드에서는 사용 안 함)
    xil_printf("Checking DMA channels before transfer...\n");
    
    xil_printf("\n--- Checking DMA_CUR (MM2S) ---\n");
    check_and_reset_dma_channel(&DmaCur, 1);  // MM2S 채널 (Current Frame 입력)
    
    xil_printf("\n--- Checking DMA_CUR (S2MM) ---\n");
    check_and_reset_dma_channel(&DmaCur, 0);  // S2MM 채널 (Motion Estimation 결과 출력)
    
    xil_printf("\n--- Checking DMA_REF (MM2S) ---\n");
    check_and_reset_dma_channel(&DmaRef, 1);  // MM2S 채널 (Reference Frame 입력)
    
    xil_printf("\n--- Final DMA status before transfer ---\n");
    print_dma_status(&DmaCur, "DMA_CUR final check");
    print_dma_status(&DmaRef, "DMA_REF final check");
    // DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 확인 불필요

    // Motion Estimation 결과 수신을 위한 S2MM 시작
    // 블록 디자인 구조: motion_estimation_top_0/res_stream → axi_dma_cur/S_AXIS_S2MM
    xil_printf("\nStarting CUR DMA (S2MM) for Motion Estimation results...\n");
    xil_printf("  [DEBUG] Buffer address: 0x%08X\n", (UINTPTR)result_buf);
    xil_printf("  [DEBUG] Buffer size: %d bytes\n", OUT_SIZE);
    
    // 버퍼 주소 정렬 확인
    if ((UINTPTR)result_buf & 0x3) {
        xil_printf("  [WARN] Buffer address not 4-byte aligned: 0x%08X\n", (UINTPTR)result_buf);
    } else {
        xil_printf("  [DEBUG] Buffer address is 4-byte aligned\n");
    }
    
    // S2MM 채널 상태 확인 (DmaCur의 S2MM)
    u32 cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
    u32 cur_s2mm_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET);
    xil_printf("  [DEBUG] CUR S2MM_SR before transfer: 0x%08X\n", cur_s2mm_sr);
    xil_printf("  [DEBUG] CUR S2MM_CR before transfer: 0x%08X\n", cur_s2mm_cr);
    
    // DMA 설정 확인 (HasS2Mm 플래그 등)
    xil_printf("  [DEBUG] DmaCur.HasS2Mm: %d\n", DmaCur.HasS2Mm);
    xil_printf("  [DEBUG] DmaCur.HasMm2S: %d\n", DmaCur.HasMm2S);
    
    // 에러 비트가 있으면 상태 클리어
    if (cur_s2mm_sr & (XAXIDMA_ERR_ALL_MASK | XAXIDMA_IRQ_ALL_MASK)) {
        xil_printf("  [WARN] Clearing S2MM error/IRQ status: 0x%08X\n", cur_s2mm_sr);
        XAxiDma_WriteReg(DmaCur.RegBase,
                         XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET,
                         cur_s2mm_sr & (XAXIDMA_ERR_ALL_MASK | XAXIDMA_IRQ_ALL_MASK));
        cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] CUR S2MM_SR after clear: 0x%08X\n", cur_s2mm_sr);
    }
    
    // HALTED 상태이면 RUNSTOP=1로 변경
    if (cur_s2mm_sr & XAXIDMA_HALTED_MASK) {
        xil_printf("  [WARN] CUR S2MM channel halted, setting RUNSTOP=1...\n");
        cur_s2mm_cr |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaCur.RegBase,
                         XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET,
                         cur_s2mm_cr);
        simple_delay_us(100);
        
        cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] CUR S2MM_SR after RUNSTOP=1: 0x%08X\n", cur_s2mm_sr);
    }
    
    // XAxiDma_SimpleTransfer가 실패할 수 있으므로 레지스터 직접 쓰기 방식 사용
    // S2MM 채널 상태 확인
    cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
    
    // halted 상태로 만들기 (직접 레지스터 쓰기를 위해)
    if (!(cur_s2mm_sr & XAXIDMA_HALTED_MASK)) {
        xil_printf("  [DEBUG] Setting S2MM to halted state for direct register write...\n");
        cur_s2mm_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET);
        cur_s2mm_cr &= ~XAXIDMA_CR_RUNSTOP_MASK;  // Stop
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET, cur_s2mm_cr);
        simple_delay_us(200);
        
        cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] CUR S2MM_SR after halt: 0x%08X\n", cur_s2mm_sr);
    }
    
    // 직접 레지스터에 쓰기
    xil_printf("  [DEBUG] Using direct register write for S2MM...\n");
    
    // 목적지 주소 설정 (S2MM은 DESTADDR 사용)
    UINTPTR buff_addr = (UINTPTR)result_buf;
    XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_DESTADDR_OFFSET, 
                    (u32)(buff_addr & 0xFFFFFFFF));
    if (DmaCur.AddrWidth > 32) {
        // 64비트 주소의 상위 32비트 추출
        u64 addr_64 = (u64)buff_addr;
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_DESTADDR_MSB_OFFSET,
                        (u32)((addr_64 >> 32) & 0xFFFFFFFF));
    }
    
    // Control Register에 RUNSTOP 설정 (전송 시작)
    cur_s2mm_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET);
    cur_s2mm_cr |= XAXIDMA_CR_RUNSTOP_MASK;
    XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET, cur_s2mm_cr);
    
    // BTT (Bytes To Transfer) 레지스터에 길이 쓰기 (이것이 전송을 시작함)
    XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_BUFFLEN_OFFSET, OUT_SIZE);
    
    xil_printf("  [DEBUG] Direct register write complete\n");
    
    // 상태 확인
    simple_delay_us(100);
    cur_s2mm_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
    xil_printf("  [DEBUG] CUR S2MM_SR after direct write: 0x%08X\n", cur_s2mm_sr);
    
    if (cur_s2mm_sr & XAXIDMA_HALTED_MASK) {
        xil_printf("  [WARN] Still halted after direct write, but transfer may have started\n");
    }
    
    xil_printf("  [DEBUG] CUR S2MM started OK (direct register write)\n");

    xil_printf("Starting CUR DMA (MM2S)...\n");
    xil_printf("  [DEBUG] Buffer address: 0x%08X\n", (UINTPTR)cur_data_buffer);
    xil_printf("  [DEBUG] Buffer size: %d bytes\n", PIXELS);
    
    // 버퍼 주소 정렬 확인
    if ((UINTPTR)cur_data_buffer & 0x3) {
        xil_printf("  [WARN] Buffer address not 4-byte aligned: 0x%08X\n", (UINTPTR)cur_data_buffer);
    } else {
        xil_printf("  [DEBUG] Buffer address is 4-byte aligned\n");
    }
    
    // MM2S 채널 상태 최종 확인 및 필요시 클리어
    u32 mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
    u32 mm2s_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
    xil_printf("  [DEBUG] MM2S_SR before transfer: 0x%08X\n", mm2s_sr);
    xil_printf("  [DEBUG] MM2S_CR before transfer: 0x%08X\n", mm2s_cr);
    
    // halted 상태이면 클리어
    if (mm2s_sr & XAXIDMA_HALTED_MASK) {
        xil_printf("  [WARN] MM2S channel is halted, clearing...\n");
        mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
        simple_delay_us(100);
        
        mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] MM2S_SR after clear: 0x%08X\n", mm2s_sr);
    }
    
    // DMA 설정 확인
    xil_printf("  [DEBUG] DmaCur.HasMm2S: %d\n", DmaCur.HasMm2S);
    xil_printf("  [DEBUG] DmaCur.HasS2Mm: %d\n", DmaCur.HasS2Mm);
    
    // Busy 상태 확인 및 처리
    if (XAxiDma_Busy(&DmaCur, XAXIDMA_DMA_TO_DEVICE)) {
        xil_printf("  [WARN] DMA is busy before transfer!\n");
        xil_printf("  [DEBUG] Checking IDLE bit in status register...\n");
        
        // 상태 레지스터에서 IDLE 비트 확인
        u32 idle_check = mm2s_sr & XAXIDMA_IDLE_MASK;
        xil_printf("  [DEBUG] IDLE bit (bit 1): %d (0=busy, 1=idle)\n", idle_check ? 1 : 0);
        
        // IDLE 비트가 0이면 busy 상태
        // 이 경우 DMA를 리셋하고 다시 시작
        if (!idle_check) {
            xil_printf("  [WARN] DMA is not idle, resetting MM2S channel...\n");
            
            // Control Register에서 RUNSTOP 비트를 0으로 설정 (Stop)
            mm2s_cr &= ~XAXIDMA_CR_RUNSTOP_MASK;
            XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
            simple_delay_us(200);
            
            // 다시 RUNSTOP 비트를 1로 설정 (Run)
            mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
            XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
            simple_delay_us(200);
            
            // 상태 확인
            mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            idle_check = mm2s_sr & XAXIDMA_IDLE_MASK;
            xil_printf("  [DEBUG] MM2S_SR after reset: 0x%08X\n", mm2s_sr);
            xil_printf("  [DEBUG] IDLE bit after reset: %d\n", idle_check ? 1 : 0);
            
            if (!idle_check) {
                xil_printf("  [ERROR] DMA still busy after reset, attempting full reset...\n");
                
                // 완전한 DMA 재초기화
                XAxiDma_Reset(&DmaCur);
                while (!XAxiDma_ResetIsDone(&DmaCur)) {}
                simple_delay_us(500);
                
                // RUNSTOP 설정
                mm2s_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
                mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
                XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
                simple_delay_us(500);
                
                // IDLE 비트가 설정될 때까지 대기 (최대 100ms)
                int wait_count = 0;
                while (wait_count < 1000) {
                    mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
                    idle_check = mm2s_sr & XAXIDMA_IDLE_MASK;
                    if (idle_check) {
                        xil_printf("  [DEBUG] IDLE bit set after %d iterations\n", wait_count);
                        break;
                    }
                    simple_delay_us(100);
                    wait_count++;
                }
                
                mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
                xil_printf("  [DEBUG] MM2S_SR after full reset: 0x%08X\n", mm2s_sr);
                xil_printf("  [DEBUG] IDLE bit after wait: %d\n", (mm2s_sr & XAXIDMA_IDLE_MASK) ? 1 : 0);
                
                // 여전히 IDLE이 아니면 halted 상태로 만들고 전송 시도
                // XAxiDma_SimpleTransfer는 halted 상태일 때 Busy 체크를 건너뜀
                if (!(mm2s_sr & XAXIDMA_IDLE_MASK)) {
                    xil_printf("  [WARN] IDLE bit still not set, forcing halted state...\n");
                    
                    // RUNSTOP 비트를 0으로 설정하여 halted 상태로 만들기
                    mm2s_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
                    mm2s_cr &= ~XAXIDMA_CR_RUNSTOP_MASK;  // Stop
                    XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
                    simple_delay_us(200);
                    
                    // 상태 확인 (halted 비트가 1이어야 함)
                    mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
                    xil_printf("  [DEBUG] MM2S_SR after forced halt: 0x%08X\n", mm2s_sr);
                    xil_printf("  [DEBUG] Halted bit: %d\n", (mm2s_sr & XAXIDMA_HALTED_MASK) ? 1 : 0);
                    
                    // XAxiDma_SimpleTransfer가 halted 상태에서 RUNSTOP을 자동으로 설정하므로
                    // 이 상태로 전송을 시도할 수 있음
                }
            }
        }
    }
    
    // 전송 시도
    // halted 상태이면 직접 레지스터에 쓰기 방식 사용
    mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
    
    if (mm2s_sr & XAXIDMA_HALTED_MASK) {
        // halted 상태이면 직접 레지스터에 쓰기
        xil_printf("  [DEBUG] Using direct register write (halted state)...\n");
        
        // 소스 주소 설정
        UINTPTR buff_addr = (UINTPTR)cur_data_buffer;
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SRCADDR_OFFSET, 
                        (u32)(buff_addr & 0xFFFFFFFF));
        if (DmaCur.AddrWidth > 32) {
            // 64비트 주소의 상위 32비트 추출 (64비트 타입으로 캐스팅 후 시프트)
            u64 addr_64 = (u64)buff_addr;
            XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SRCADDR_MSB_OFFSET,
                            (u32)((addr_64 >> 32) & 0xFFFFFFFF));
        }
        
        // Control Register에 RUNSTOP 설정 (전송 시작)
        mm2s_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
        mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, mm2s_cr);
        
        // BTT (Bytes To Transfer) 레지스터에 길이 쓰기 (이것이 전송을 시작함)
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_BUFFLEN_OFFSET, PIXELS);
        
        xil_printf("  [DEBUG] Direct register write complete\n");
        
        // 상태 확인
        simple_delay_us(100);
        mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] MM2S_SR after direct write: 0x%08X\n", mm2s_sr);
        
        if (mm2s_sr & XAXIDMA_HALTED_MASK) {
            xil_printf("  [ERROR] Still halted after direct write!\n");
            return -1;
        }
        
        xil_printf("  [DEBUG] CUR MM2S started OK (direct register write)\n");
    } else {
        // 정상 상태이면 XAxiDma_SimpleTransfer 사용
        if (XAxiDma_SimpleTransfer(&DmaCur, (UINTPTR)cur_data_buffer, PIXELS,
                                   XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
            xil_printf("CUR MM2S FAILED\n");
            print_dma_status(&DmaCur, "DMA_CUR after MM2S fail");
            
            // 실패 원인 추가 확인
            mm2s_sr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            mm2s_cr = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
            xil_printf("  [DEBUG] MM2S_SR after fail: 0x%08X\n", mm2s_sr);
            xil_printf("  [DEBUG] MM2S_CR after fail: 0x%08X\n", mm2s_cr);
            
            return -1;
        }
        xil_printf("  [DEBUG] CUR MM2S started OK\n");
    }

    xil_printf("Starting REF DMA (MM2S)...\n");
    xil_printf("  [DEBUG] Buffer address: 0x%08X\n", (UINTPTR)ref_data_buffer);
    xil_printf("  [DEBUG] Buffer size: %d bytes (IP needs %d bytes)\n", TOTAL_REF_BYTES_NEEDED, TOTAL_REF_BYTES_NEEDED);
    
    // 버퍼 주소 정렬 확인
    if ((UINTPTR)ref_data_buffer & 0x3) {
        xil_printf("  [WARN] Buffer address not 4-byte aligned: 0x%08X\n", (UINTPTR)ref_data_buffer);
    } else {
        xil_printf("  [DEBUG] Buffer address is 4-byte aligned\n");
    }
    
    // MM2S 채널 상태 최종 확인 및 필요시 클리어
    u32 ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
    u32 ref_mm2s_cr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
    xil_printf("  [DEBUG] MM2S_SR before transfer: 0x%08X\n", ref_mm2s_sr);
    xil_printf("  [DEBUG] MM2S_CR before transfer: 0x%08X\n", ref_mm2s_cr);
    
    // halted 상태이면 클리어
    if (ref_mm2s_sr & XAXIDMA_HALTED_MASK) {
        xil_printf("  [WARN] MM2S channel is halted, clearing...\n");
        ref_mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, ref_mm2s_cr);
        simple_delay_us(100);
        
        ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] MM2S_SR after clear: 0x%08X\n", ref_mm2s_sr);
    }
    
    // DMA 설정 확인
    xil_printf("  [DEBUG] DmaRef.HasMm2S: %d\n", DmaRef.HasMm2S);
    xil_printf("  [DEBUG] DmaRef.HasS2Mm: %d\n", DmaRef.HasS2Mm);
    
    // Busy 상태 확인 및 처리
    if (XAxiDma_Busy(&DmaRef, XAXIDMA_DMA_TO_DEVICE)) {
        xil_printf("  [WARN] DMA is busy before transfer!\n");
        xil_printf("  [DEBUG] Checking IDLE bit in status register...\n");
        
        // 상태 레지스터에서 IDLE 비트 확인
        u32 ref_idle_check = ref_mm2s_sr & XAXIDMA_IDLE_MASK;
        xil_printf("  [DEBUG] IDLE bit (bit 1): %d (0=busy, 1=idle)\n", ref_idle_check ? 1 : 0);
        
        // IDLE 비트가 0이면 halted 상태로 만들고 직접 레지스터에 쓰기
        if (!ref_idle_check) {
            xil_printf("  [WARN] DMA is not idle, forcing halted state...\n");
            
            // RUNSTOP 비트를 0으로 설정하여 halted 상태로 만들기
            ref_mm2s_cr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
            ref_mm2s_cr &= ~XAXIDMA_CR_RUNSTOP_MASK;  // Stop
            XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, ref_mm2s_cr);
            simple_delay_us(200);
            
            // 상태 확인 (halted 비트가 1이어야 함)
            ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            xil_printf("  [DEBUG] MM2S_SR after forced halt: 0x%08X\n", ref_mm2s_sr);
            xil_printf("  [DEBUG] Halted bit: %d\n", (ref_mm2s_sr & XAXIDMA_HALTED_MASK) ? 1 : 0);
        }
    }
    
    // 전송 시도
    // halted 상태이면 직접 레지스터에 쓰기
    ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
    
    if (ref_mm2s_sr & XAXIDMA_HALTED_MASK) {
        // halted 상태이면 직접 레지스터에 쓰기
        xil_printf("  [DEBUG] Using direct register write (halted state)...\n");
        
        // 소스 주소 설정
        UINTPTR ref_buff_addr = (UINTPTR)ref_data_buffer;
        XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SRCADDR_OFFSET, 
                        (u32)(ref_buff_addr & 0xFFFFFFFF));
        if (DmaRef.AddrWidth > 32) {
            // 64비트 주소의 상위 32비트 추출 (64비트 타입으로 캐스팅 후 시프트)
            u64 addr_64 = (u64)ref_buff_addr;
            XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SRCADDR_MSB_OFFSET,
                            (u32)((addr_64 >> 32) & 0xFFFFFFFF));
        }
        
        // Control Register에 RUNSTOP 설정 (전송 시작)
        ref_mm2s_cr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
        ref_mm2s_cr |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET, ref_mm2s_cr);
        
        // BTT (Bytes To Transfer) 레지스터에 길이 쓰기 (이것이 전송을 시작함)
        // IP가 필요한 만큼 전송: 172,800 bytes
        XAxiDma_WriteReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_BUFFLEN_OFFSET, TOTAL_REF_BYTES_NEEDED);
        
        xil_printf("  [DEBUG] Direct register write complete\n");
        
        // 상태 확인
        simple_delay_us(100);
        ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] MM2S_SR after direct write: 0x%08X\n", ref_mm2s_sr);
        
        if (ref_mm2s_sr & XAXIDMA_HALTED_MASK) {
            xil_printf("  [ERROR] Still halted after direct write!\n");
            return -1;
        }
        
        xil_printf("  [DEBUG] REF MM2S started OK (direct register write)\n");
    } else {
        // 정상 상태이면 XAxiDma_SimpleTransfer 사용
        // IP가 필요한 만큼 전송: 172,800 bytes
        if (XAxiDma_SimpleTransfer(&DmaRef, (UINTPTR)ref_data_buffer, TOTAL_REF_BYTES_NEEDED,
                                   XAXIDMA_DMA_TO_DEVICE) != XST_SUCCESS) {
            xil_printf("REF MM2S FAILED\n");
            print_dma_status(&DmaRef, "DMA_REF after MM2S fail");
            
            // 실패 원인 추가 확인
            ref_mm2s_sr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_SR_OFFSET);
            ref_mm2s_cr = XAxiDma_ReadReg(DmaRef.RegBase, XAXIDMA_TX_OFFSET + XAXIDMA_CR_OFFSET);
            xil_printf("  [DEBUG] MM2S_SR after fail: 0x%08X\n", ref_mm2s_sr);
            xil_printf("  [DEBUG] MM2S_CR after fail: 0x%08X\n", ref_mm2s_cr);
            
            return -1;
        }
        xil_printf("  [DEBUG] REF MM2S started OK\n");
    }

    xil_printf("All MM2S + S2MM Started.\n");

    print_dma_status(&DmaCur, "DMA_CUR running");
    print_dma_status(&DmaRef, "DMA_REF running");
    // DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 출력 불필요

    // 중요: AXI4-Stream에서는 소비자(IP)가 데이터를 읽지 않으면 생산자(DMA)도 블로킹됨
    // 따라서 DMA 전송 완료를 기다리지 말고, IP를 먼저 시작해야 함
    // IP가 스트림을 읽기 시작하면 DMA가 전송을 계속함
    
    xil_printf("\n[INFO] Starting Motion Estimation IP immediately after DMA start\n");
    xil_printf("[INFO] IP will consume stream data, allowing DMA to complete transfer\n");
    
    // S2MM 채널이 halted 상태인지 확인 및 복구 (IP 시작 전에)
    uint32_t cur_s2mm_sr_check = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
    if (cur_s2mm_sr_check & XAXIDMA_HALTED_MASK) {
        xil_printf("  [WARN] S2MM channel is halted, clearing before IP start...\n");
        uint32_t cur_s2mm_cr_check = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET);
        cur_s2mm_cr_check |= XAXIDMA_CR_RUNSTOP_MASK;
        XAxiDma_WriteReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_CR_OFFSET, cur_s2mm_cr_check);
        simple_delay_us(200);
        
        cur_s2mm_sr_check = XAxiDma_ReadReg(DmaCur.RegBase, XAXIDMA_RX_OFFSET + XAXIDMA_SR_OFFSET);
        xil_printf("  [DEBUG] S2MM_SR after clear: 0x%08X\n", cur_s2mm_sr_check);
    }
    
    xil_printf("Starting Motion Estimation IP...\n");
    me_start(OUT_BLOCKS);
    
    simple_delay_us(1000);  // IP 시작 후 안정화 시간
    
    xil_printf("\nWaiting for Motion Estimation completion...\n");
    xil_printf("[INFO] IP is consuming stream data - DMA will transfer data as IP reads it\n");
    
    // Motion Estimation IP 상태 확인
    int timeout = 0;
    int check_interval = 0;
    while (!me_is_done()) {
        timeout++;
        check_interval++;
        
        // 주기적으로 상태 출력
        if (check_interval >= 100000) {
            uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
            uint32_t ctrl_i_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_0);
            uint32_t ctrl_i_2 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_2);
            uint32_t ctrl_o_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_O_0);
            uint32_t block_count = me_get_block_count();
            xil_printf("  [DEBUG] Timeout: %d\n", timeout);
            xil_printf("    AP_CTRL: 0x%08X (START:%d DONE:%d IDLE:%d READY:%d)\n",
                      ap_ctrl,
                      (ap_ctrl & ME_AP_START) ? 1 : 0,
                      (ap_ctrl & ME_AP_DONE) ? 1 : 0,
                      (ap_ctrl & ME_AP_IDLE) ? 1 : 0,
                      (ap_ctrl & ME_AP_READY) ? 1 : 0);
            xil_printf("    CTRL_REGS_I_0: 0x%08X\n", ctrl_i_0);
            xil_printf("    CTRL_REGS_I_2: 0x%08X\n", ctrl_i_2);
            xil_printf("    CTRL_REGS_O_0: 0x%08X\n", ctrl_o_0);
            xil_printf("    Block Count: %d\n", block_count);
            check_interval = 0;
        }
        
        if (timeout > 10000000) {  // 타임아웃 증가 (10배)
            xil_printf("Timeout: Motion Estimation did not complete after %d iterations\n", timeout);
            
            // 최종 상태 확인
            uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
            uint32_t ctrl_i_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_0);
            uint32_t ctrl_i_2 = Xil_In32(ME_BASE + ME_CTRL_REGS_I_2);
            uint32_t ctrl_o_0 = Xil_In32(ME_BASE + ME_CTRL_REGS_O_0);
            uint32_t block_count = me_get_block_count();
            xil_printf("  [DEBUG] Final AP_CTRL: 0x%08X\n", ap_ctrl);
            xil_printf("  [DEBUG] Final CTRL_REGS_I_0: 0x%08X\n", ctrl_i_0);
            xil_printf("  [DEBUG] Final CTRL_REGS_I_2: 0x%08X\n", ctrl_i_2);
            xil_printf("  [DEBUG] Final CTRL_REGS_O_0: 0x%08X\n", ctrl_o_0);
            xil_printf("  [DEBUG] Final Block Count: %d\n", block_count);
            xil_printf("  [DEBUG] AP_DONE: %d\n", (ap_ctrl & ME_AP_DONE) ? 1 : 0);
            xil_printf("  [DEBUG] AP_IDLE: %d\n", (ap_ctrl & ME_AP_IDLE) ? 1 : 0);
            xil_printf("  [DEBUG] AP_READY: %d\n", (ap_ctrl & ME_AP_READY) ? 1 : 0);
            
            break;
        }
    }

    // 완료 상태 확인
    uint32_t ap_ctrl = Xil_In32(ME_BASE + ME_AP_CTRL);
    if (ap_ctrl & ME_AP_DONE) {
        xil_printf("Motion Estimation DONE! (AP_DONE set)\n");
    } else {
        xil_printf("Motion Estimation may not be complete (AP_DONE not set)\n");
    }
    xil_printf("\n");

    print_dma_status(&DmaCur, "DMA_CUR final");
    print_dma_status(&DmaRef, "DMA_REF final");
    // DmaOut는 FINN NPU 전용이므로 Motion Estimation 코드에서는 출력 불필요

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
    xil_printf("\n==== Motion Vectors (Block[Y][X] = (MV_X, MV_Y)) ====\n");
    xil_printf("Total blocks: %d (%dx%d blocks)\n\n", OUT_BLOCKS, IMG_W/16, IMG_H/16);
    
    // 블록별로 출력 (16x16 블록 기준)
    int blocks_x = IMG_W / 16;  // 20
    int blocks_y = IMG_H / 16;  // 15
    
    for (int by = 0; by < blocks_y; by++) {
        for (int bx = 0; bx < blocks_x; bx++) {
            int idx = by * blocks_x + bx;
            if (idx >= OUT_BLOCKS) break;
            
            uint32_t mv_data = result_buf[idx];
            // Motion Vector 추출 (올바른 형식)
            // HLS 코드 형식: [31:12] SAD (20bit) | [11:6] MV_Y (6bit) | [5:0] MV_X (6bit)
            // Note: SAD는 통계 계산 부분에서만 사용됨
            int8_t mv_y = (int8_t)((mv_data >> 6) & 0x3F);  // 6bit signed MV_Y
            int8_t mv_x = (int8_t)(mv_data & 0x3F);         // 6bit signed MV_X
            
            // 6bit signed를 8bit signed로 확장 (sign extension)
            if (mv_y & 0x20) mv_y |= 0xC0;  // 음수 확장
            if (mv_x & 0x20) mv_x |= 0xC0;  // 음수 확장
            
            xil_printf("Block[%2d][%2d] = (%4d, %4d)  ", by, bx, mv_x, mv_y);
            
            // 한 줄에 5개씩 출력
            if ((bx + 1) % 5 == 0) {
                xil_printf("\n");
            }
        }
        xil_printf("\n");
    }

    // Motion Vector 통계
    xil_printf("\n==== Motion Vector Statistics ====\n");
    int8_t min_x = 31, max_x = -32;
    int8_t min_y = 31, max_y = -32;
    int zero_mv_count = 0;
    uint32_t total_sad = 0;
    uint32_t max_sad = 0;
    
    for (int i = 0; i < OUT_BLOCKS; i++) {
        uint32_t mv_data = result_buf[i];
        uint32_t sad = (mv_data >> 12) & 0xFFFFF;  // 20bit SAD
        int8_t mv_y = (int8_t)((mv_data >> 6) & 0x3F);  // 6bit signed
        int8_t mv_x = (int8_t)(mv_data & 0x3F);         // 6bit signed
        
        // Sign extension
        if (mv_y & 0x20) mv_y |= 0xC0;
        if (mv_x & 0x20) mv_x |= 0xC0;
        
        if (mv_x < min_x) min_x = mv_x;
        if (mv_x > max_x) max_x = mv_x;
        if (mv_y < min_y) min_y = mv_y;
        if (mv_y > max_y) max_y = mv_y;
        
        if (mv_x == 0 && mv_y == 0) {
            zero_mv_count++;
        }
        
        total_sad += sad;
        if (sad > max_sad) max_sad = sad;
    }
    
    xil_printf("MV_X range: [%d, %d]\n", min_x, max_x);
    xil_printf("MV_Y range: [%d, %d]\n", min_y, max_y);
    xil_printf("Zero motion vectors: %d / %d (%.1f%%)\n", 
                zero_mv_count, OUT_BLOCKS, 
                (float)zero_mv_count * 100.0f / OUT_BLOCKS);
    xil_printf("Average SAD: %u\n", total_sad / OUT_BLOCKS);
    xil_printf("Max SAD: %u\n", max_sad);

    // 전체 결과를 파일로 저장 (선택적)
    // -----------------------
    // 파일 시스템이 있는 경우에만 사용 가능
    // 예: SD 카드나 플래시 메모리
    // FILE *fp = fopen("/mnt/sd/motion_results.txt", "w");
    // if (fp != NULL) {
    //     fprintf(fp, "// Motion Estimation Results\n");
    //     fprintf(fp, "// Format: Block[Y][X] = (MV_X, MV_Y)\n");
    //     fprintf(fp, "static const uint32_t motion_vectors[%d] = {\n", OUT_BLOCKS);
    //     for (int i = 0; i < OUT_BLOCKS; i++) {
    //         fprintf(fp, "    0x%08X,\n", result_buf[i]);
    //     }
    //     fprintf(fp, "};\n");
    //     fclose(fp);
    //     xil_printf("Results saved to /mnt/sd/motion_results.txt\n");
    // }

    xil_printf("\n==== Motion Estimation Complete ====\n");

    return 0;
}

