/*******************************************************
 * helloworld.c
 * PSNR / SSIM validation
 * cur_data (original) vs recon (reconstructed)
 *******************************************************/

#include <stdio.h>
#include <stdint.h>
#include <math.h>

#include "xparameters.h"
#include "xil_printf.h"

 /* =====================================================
  * Image parameters
  * ===================================================== */
#define IMG_W   320
#define IMG_H   240
#define PIXELS (IMG_W * IMG_H)

  /* =====================================================
   * Input data
   * ===================================================== */
#include "cur_data.h"
#include "recon.h"

   /* =====================================================
    * PSNR 계산
    * ===================================================== */
double compute_psnr(const uint8_t* orig, const uint8_t* recon)
{
    double mse = 0.0;

    for (int i = 0; i < PIXELS; i++) {
        int diff = (int)orig[i] - (int)recon[i];
        mse += (double)(diff * diff);
    }

    mse /= (double)PIXELS;

    if (mse == 0.0)
        return 99.99;

    return 10.0 * log10((255.0 * 255.0) / mse);
}

/* =====================================================
 * SSIM 계산 (Global SSIM)
 * ===================================================== */
double compute_ssim(const uint8_t* x, const uint8_t* y)
{
    double mean_x = 0.0, mean_y = 0.0;
    double var_x = 0.0, var_y = 0.0, cov_xy = 0.0;

    for (int i = 0; i < PIXELS; i++) {
        mean_x += x[i];
        mean_y += y[i];
    }
    mean_x /= PIXELS;
    mean_y /= PIXELS;

    for (int i = 0; i < PIXELS; i++) {
        double dx = x[i] - mean_x;
        double dy = y[i] - mean_y;
        var_x += dx * dx;
        var_y += dy * dy;
        cov_xy += dx * dy;
    }

    var_x /= PIXELS;
    var_y /= PIXELS;
    cov_xy /= PIXELS;

    /* SSIM constants (8-bit grayscale 기준) */
    const double C1 = (0.01 * 255) * (0.01 * 255);
    const double C2 = (0.03 * 255) * (0.03 * 255);

    double numerator =
        (2 * mean_x * mean_y + C1) *
        (2 * cov_xy + C2);

    double denominator =
        (mean_x * mean_x + mean_y * mean_y + C1) *
        (var_x + var_y + C2);

    return numerator / denominator;
}

/* =====================================================
 * MAIN
 * ===================================================== */
int main()
{
    xil_printf("\n==== PSNR / SSIM Validation (cur_data vs recon) ====\n");


    /* -------------------------------------------------
     * 2. PSNR
     * ------------------------------------------------- */
    double psnr = compute_psnr(cur_data, recon);

    /* -------------------------------------------------
     * 3. SSIM
     * ------------------------------------------------- */
    double ssim = compute_ssim(cur_data, recon);

    /* -------------------------------------------------
     * 4. Print result
     * ------------------------------------------------- */
    xil_printf("\n==== Quality Metrics Result ====\n");
    xil_printf("PSNR = %d.%02d dB\n",
        (int)psnr, (int)(psnr * 100) % 100);

    xil_printf("SSIM = %d.%04d\n",
        (int)ssim, (int)(ssim * 10000) % 10000);

    xil_printf("\n==== DONE ====\n");
    return 0;
}
