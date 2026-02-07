/*
 * AES-128 Performance Benchmark (Final Corrected Version)
 */

#include <stdio.h>
#include <string.h>
#include "xil_printf.h"
#include "xil_io.h"
#include "xparameters.h"
#include "aes.h" 

//==============================================================================
// CONFIGURATION
//==============================================================================
#define AES_BASE        XPAR_AES128_AXI_TOP_0_BASEADDR
#define NUM_BLOCKS      1000
#define NUM_ITERATIONS  100

// Hardcode tần số timer 333MHz cho Zynq-7000
#define TIMER_FREQ_HZ   333333333

//==============================================================================
// GLOBAL TIMER (Thay thế XTime)
//==============================================================================
#define GLOBAL_TMR_BASE 0xF8F00200
#define GTIMER_LOWER    0x00
#define GTIMER_UPPER    0x04
#define GTIMER_CTRL     0x08

u64 get_time_cycles(void) {
    u32 low, high;
    low = Xil_In32(GLOBAL_TMR_BASE + GTIMER_LOWER);
    high = Xil_In32(GLOBAL_TMR_BASE + GTIMER_UPPER);
    return ((u64)high << 32) | low;
}

void init_global_timer(void) {
    Xil_Out32(GLOBAL_TMR_BASE + GTIMER_CTRL, 0x01);
}

// Hàm in số thực giả lập (Vì xil_printf không hỗ trợ %f)
void print_float(float val) {
    int integer_part = (int)val;
    int decimal_part = (int)((val - integer_part) * 100); // Lấy 2 số sau dấu phẩy
    if (decimal_part < 0) decimal_part = -decimal_part;
    xil_printf("%d.%02d", integer_part, decimal_part);
}

//==============================================================================
// HELPER FUNCTIONS
//==============================================================================
#define AES_WRITE(offset, val)  Xil_Out32(AES_BASE + (offset), (val))
#define AES_READ(offset)        Xil_In32(AES_BASE + (offset))

// Đóng gói 4 bytes thành 1 u32 (Big Endian) để gửi xuống HW
u32 pack_u32(u8 *bytes) {
    return (bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
}

// Bung 1 u32 thành 4 bytes
void unpack_u32(u32 val, u8 *bytes) {
    bytes[0] = (val >> 24) & 0xFF;
    bytes[1] = (val >> 16) & 0xFF;
    bytes[2] = (val >> 8) & 0xFF;
    bytes[3] = (val >> 0) & 0xFF;
}

//==============================================================================
// HARDWARE AES DRIVER
//==============================================================================
void aes128_encrypt_hw(u8 *key, u8 *pt, u8 *ct) {
    u32 status;
    
    // Ghi Key (Mỗi lần 4 byte) - Lưu ý thứ tự thanh ghi
    // Key bytes: 0-3 vào REG_3 (MSB), 12-15 vào REG_0 (LSB)
    // Dựa trên kết quả test trước, HW map REG_3 là cao nhất.
    // Chuẩn FIPS: Byte 0 là đầu tiên.
    
    // Cách map này phụ thuộc vào Verilog của bạn. 
    // Nếu kết quả bị ngược, ta chỉ cần đảo thứ tự ghi REG ở đây.
    AES_WRITE(0x14, pack_u32(&key[0]));  // Key[0..3]
    AES_WRITE(0x10, pack_u32(&key[4]));  // Key[4..7]
    AES_WRITE(0x0C, pack_u32(&key[8]));  // Key[8..11]
    AES_WRITE(0x08, pack_u32(&key[12])); // Key[12..15]
    
    // Ghi Plaintext
    AES_WRITE(0x24, pack_u32(&pt[0]));
    AES_WRITE(0x20, pack_u32(&pt[4]));
    AES_WRITE(0x1C, pack_u32(&pt[8]));
    AES_WRITE(0x18, pack_u32(&pt[12]));
    
    // Start
    AES_WRITE(0x00, 0x01);
    
    // Wait Done
    do { status = AES_READ(0x04); } while ((status & 0x02) == 0);
    
    // Đọc Ciphertext
    u32 t;
    t = AES_READ(0x34); unpack_u32(t, &ct[0]);
    t = AES_READ(0x30); unpack_u32(t, &ct[4]);
    t = AES_READ(0x2C); unpack_u32(t, &ct[8]);
    t = AES_READ(0x28); unpack_u32(t, &ct[12]);
}

// Chỉ ghi Plaintext (để test tốc độ)
void aes128_encrypt_hw_fast(u8 *pt, u8 *ct) {
    u32 status;
    AES_WRITE(0x24, pack_u32(&pt[0]));
    AES_WRITE(0x20, pack_u32(&pt[4]));
    AES_WRITE(0x1C, pack_u32(&pt[8]));
    AES_WRITE(0x18, pack_u32(&pt[12]));
    
    AES_WRITE(0x00, 0x01);
    
    do { status = AES_READ(0x04); } while ((status & 0x02) == 0);
    
    // Đọc (cần thiết để clear done flag nếu IP thiết kế kiểu đó)
    u32 temp = AES_READ(0x28); 
}

//==============================================================================
// MAIN
//==============================================================================
int main() {
    u64 t_start, t_end;
    u64 hw_cycles, sw_cycles;
    float hw_time_us, sw_time_us;
    
    init_global_timer();
    
    // DỮ LIỆU CHUẨN (Standard Test Vector)
    u8 key[16] = {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f};
    u8 pt[16]  = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
    u8 ct_hw[16], ct_sw[16];

    xil_printf("\r\n=== AES-128 BENCHMARK (FIXED) ===\r\n");

    // 1. VERIFY
    aes128_encrypt_hw(key, pt, ct_hw);
    aes128_encrypt_sw(key, pt, ct_sw);

    xil_printf("HW CT: ");
    for(int i=0; i<16; i++) xil_printf("%02X", ct_hw[i]);
    xil_printf("\r\n");
    
    xil_printf("SW CT: ");
    for(int i=0; i<16; i++) xil_printf("%02X", ct_sw[i]);
    xil_printf("\r\n");

    if (memcmp(ct_hw, ct_sw, 16) == 0) 
        xil_printf(">> SUCCESS: KET QUA KHOP NHAU!\r\n");
    else 
        xil_printf(">> FAIL: VAN BI LECH (Kiem tra lai code Verilog map thanh ghi)\r\n");

    // 2. LATENCY TEST
    xil_printf("\r\n--- Measuring Latency ---\r\n");
    
    // HW
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) aes128_encrypt_hw_fast(pt, ct_hw);
    t_end = get_time_cycles();
    hw_cycles = (t_end - t_start) / NUM_ITERATIONS;
    hw_time_us = (float)hw_cycles * 1000000.0f / TIMER_FREQ_HZ;

    // SW
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) aes128_encrypt_sw(key, pt, ct_sw);
    t_end = get_time_cycles();
    sw_cycles = (t_end - t_start) / NUM_ITERATIONS;
    sw_time_us = (float)sw_cycles * 1000000.0f / TIMER_FREQ_HZ;

    xil_printf("HW Cycles: %d | Time: ", (int)hw_cycles); print_float(hw_time_us); xil_printf(" us\r\n");
    xil_printf("SW Cycles: %d | Time: ", (int)sw_cycles); print_float(sw_time_us); xil_printf(" us\r\n");
    
    xil_printf("Speedup: "); print_float(sw_time_us/hw_time_us); xil_printf("x faster\r\n");

    // 3. THROUGHPUT TEST
    xil_printf("\r\n--- Measuring Throughput (%d blocks) ---\r\n", NUM_BLOCKS);
    
    // HW
    t_start = get_time_cycles();
    for(int i=0; i<NUM_BLOCKS; i++) aes128_encrypt_hw_fast(pt, ct_hw);
    t_end = get_time_cycles();
    float hw_total_time = (float)(t_end - t_start) / TIMER_FREQ_HZ; // seconds
    float hw_mb_s = (NUM_BLOCKS * 16.0f) / (hw_total_time * 1024 * 1024);

    // SW
    t_start = get_time_cycles();
    for(int i=0; i<NUM_BLOCKS; i++) aes128_encrypt_sw(key, pt, ct_sw);
    t_end = get_time_cycles();
    float sw_total_time = (float)(t_end - t_start) / TIMER_FREQ_HZ;
    float sw_mb_s = (NUM_BLOCKS * 16.0f) / (sw_total_time * 1024 * 1024);

    xil_printf("HW Throughput: "); print_float(hw_mb_s); xil_printf(" MB/s\r\n");
    xil_printf("SW Throughput: "); print_float(sw_mb_s); xil_printf(" MB/s\r\n");

    return 0;
}