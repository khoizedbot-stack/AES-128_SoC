/*
 * AES-128 DETAILED Benchmark
 * Đo chi tiết từng phần: Write Key, Write PT, Polling, Read CT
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
#define NUM_ITERATIONS  100
#define NUM_BLOCKS      1000

#define TIMER_FREQ_HZ   333333333.0f

//==============================================================================
// GLOBAL TIMER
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

void print_float(float val) {
    int integer_part = (int)val;
    int decimal_part = (int)((val - integer_part) * 100);
    if (decimal_part < 0) decimal_part = -decimal_part;
    xil_printf("%d.%02d", integer_part, decimal_part);
}

//==============================================================================
// HELPER MACROS
//==============================================================================
#define AES_WRITE(offset, val)  Xil_Out32(AES_BASE + (offset), (val))
#define AES_READ(offset)        Xil_In32(AES_BASE + (offset))

u32 pack_u32(u8 *bytes) {
    return (bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
}

void unpack_u32(u32 val, u8 *bytes) {
    bytes[0] = (val >> 24) & 0xFF;
    bytes[1] = (val >> 16) & 0xFF;
    bytes[2] = (val >> 8) & 0xFF;
    bytes[3] = val & 0xFF;
}

//==============================================================================
// DETAILED MEASUREMENT FUNCTIONS
//==============================================================================

// Chỉ ghi Key (4 AXI writes)
void write_key(u8 *key) {
    AES_WRITE(0x14, pack_u32(&key[0]));
    AES_WRITE(0x10, pack_u32(&key[4]));
    AES_WRITE(0x0C, pack_u32(&key[8]));
    AES_WRITE(0x08, pack_u32(&key[12]));
}

// Chỉ ghi Plaintext (4 AXI writes)
void write_plaintext(u8 *pt) {
    AES_WRITE(0x24, pack_u32(&pt[0]));
    AES_WRITE(0x20, pack_u32(&pt[4]));
    AES_WRITE(0x1C, pack_u32(&pt[8]));
    AES_WRITE(0x18, pack_u32(&pt[12]));
}

// Chỉ gửi START (1 AXI write)
void send_start(void) {
    AES_WRITE(0x00, 0x01);
}

// Polling chờ done - đếm số lần poll
int poll_done(void) {
    u32 status;
    int poll_count = 0;
    do {
        status = AES_READ(0x04);
        poll_count++;
    } while ((status & 0x02) == 0);
    return poll_count;
}

// Chỉ đọc Ciphertext (4 AXI reads)
void read_ciphertext(u8 *ct) {
    u32 t;
    t = AES_READ(0x34); unpack_u32(t, &ct[0]);
    t = AES_READ(0x30); unpack_u32(t, &ct[4]);
    t = AES_READ(0x2C); unpack_u32(t, &ct[8]);
    t = AES_READ(0x28); unpack_u32(t, &ct[12]);
}

//==============================================================================
// OPTIMIZED VERSION - Không polling, dùng NOP delay
//==============================================================================

// Delay bằng NOP instructions
static inline void nop_delay(int count) {
    for (volatile int i = 0; i < count; i++) {
        __asm__ __volatile__("nop");
    }
}

// Version tối ưu: Không polling, chỉ delay cố định
// AES core = 13 cycles @ 100MHz = 130ns
// CPU @ 666MHz → ~87 CPU cycles
// Thêm margin → ~100-150 NOP là đủ
void aes128_encrypt_hw_optimized(u8 *pt, u8 *ct) {
    // 1. Ghi Plaintext
    AES_WRITE(0x24, pack_u32(&pt[0]));
    AES_WRITE(0x20, pack_u32(&pt[4]));
    AES_WRITE(0x1C, pack_u32(&pt[8]));
    AES_WRITE(0x18, pack_u32(&pt[12]));
    
    // 2. Start
    AES_WRITE(0x00, 0x01);
    
    // 3. Delay thay vì polling (AES = 13 cycles @ 100MHz)
    // Mỗi NOP ~ 1-3 CPU cycles, cần khoảng 50-100 NOP
    nop_delay(100);
    
    // 4. Đọc Ciphertext (không cần check done)
    u32 t;
    t = AES_READ(0x34); unpack_u32(t, &ct[0]);
    t = AES_READ(0x30); unpack_u32(t, &ct[4]);
    t = AES_READ(0x2C); unpack_u32(t, &ct[8]);
    t = AES_READ(0x28); unpack_u32(t, &ct[12]);
}

// Version cực nhanh: Bỏ luôn đọc CT (chỉ benchmark throughput)
void aes128_encrypt_hw_fastest(u8 *pt) {
    AES_WRITE(0x24, pack_u32(&pt[0]));
    AES_WRITE(0x20, pack_u32(&pt[4]));
    AES_WRITE(0x1C, pack_u32(&pt[8]));
    AES_WRITE(0x18, pack_u32(&pt[12]));
    AES_WRITE(0x00, 0x01);
    nop_delay(100);
}

//==============================================================================
// MAIN
//==============================================================================
int main() {
    u64 t_start, t_end;
    u64 cycles_write_key, cycles_write_pt, cycles_start;
    u64 cycles_polling, cycles_read_ct;
    u64 cycles_total_polling, cycles_total_optimized;
    int poll_count;
    
    init_global_timer();
    
    u8 key[16] = {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
                  0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f};
    u8 pt[16]  = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
                  0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
    u8 ct[16];

    xil_printf("\r\n");
    xil_printf("============================================================\r\n");
    xil_printf("  AES-128 DETAILED BENCHMARK\r\n");
    xil_printf("============================================================\r\n");

    //==========================================================================
    // 1. ĐO TỪNG PHẦN RIÊNG LẺ
    //==========================================================================
    xil_printf("\r\n--- PHASE BREAKDOWN (Average of %d iterations) ---\r\n", NUM_ITERATIONS);
    
    // Ghi Key trước 1 lần
    write_key(key);
    
    // Đo Write Plaintext (4 AXI writes)
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) write_plaintext(pt);
    t_end = get_time_cycles();
    cycles_write_pt = (t_end - t_start) / NUM_ITERATIONS;
    
    // Đo Send Start (1 AXI write) + Polling
    int total_polls = 0;
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) {
        send_start();
        total_polls += poll_done();
    }
    t_end = get_time_cycles();
    cycles_polling = (t_end - t_start) / NUM_ITERATIONS;
    poll_count = total_polls / NUM_ITERATIONS;
    
    // Đo Read Ciphertext (4 AXI reads)
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) read_ciphertext(ct);
    t_end = get_time_cycles();
    cycles_read_ct = (t_end - t_start) / NUM_ITERATIONS;
    
    // Đo Write Key riêng (4 AXI writes)
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) write_key(key);
    t_end = get_time_cycles();
    cycles_write_key = (t_end - t_start) / NUM_ITERATIONS;
    
    // In kết quả
    xil_printf("\r\n");
    xil_printf("  +---------------------------+----------+\r\n");
    xil_printf("  | Phase                     | Cycles   |\r\n");
    xil_printf("  +---------------------------+----------+\r\n");
    xil_printf("  | Write Key (4 AXI writes)  | %8d |\r\n", (int)cycles_write_key);
    xil_printf("  | Write PT  (4 AXI writes)  | %8d |\r\n", (int)cycles_write_pt);
    xil_printf("  | Start + Polling           | %8d |\r\n", (int)cycles_polling);
    xil_printf("  |   (Poll count: %d)                   |\r\n", poll_count);
    xil_printf("  | Read CT   (4 AXI reads)   | %8d |\r\n", (int)cycles_read_ct);
    xil_printf("  +---------------------------+----------+\r\n");
    xil_printf("  | TOTAL (no key reload)     | %8d |\r\n", 
               (int)(cycles_write_pt + cycles_polling + cycles_read_ct));
    xil_printf("  +---------------------------+----------+\r\n");
    
    xil_printf("\r\n  Note: AES core only needs 13 cycles @ 100MHz\r\n");
    xil_printf("        But each AXI transaction takes ~%d cycles!\r\n", 
               (int)(cycles_write_pt / 4));

    //==========================================================================
    // 2. SO SÁNH POLLING VS OPTIMIZED (NOP DELAY)
    //==========================================================================
    xil_printf("\r\n--- POLLING vs OPTIMIZED (NOP DELAY) ---\r\n");
    
    // Version Polling
    write_key(key);
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) {
        write_plaintext(pt);
        send_start();
        poll_done();
        read_ciphertext(ct);
    }
    t_end = get_time_cycles();
    cycles_total_polling = (t_end - t_start) / NUM_ITERATIONS;
    
    // Version Optimized (NOP delay)
    t_start = get_time_cycles();
    for(int i=0; i<NUM_ITERATIONS; i++) {
        aes128_encrypt_hw_optimized(pt, ct);
    }
    t_end = get_time_cycles();
    cycles_total_optimized = (t_end - t_start) / NUM_ITERATIONS;
    
    // Verify correctness
    aes128_encrypt_hw_optimized(pt, ct);
    u8 expected[16] = {0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,
                       0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a};
    int correct = (memcmp(ct, expected, 16) == 0);
    
    xil_printf("\r\n");
    xil_printf("  Polling version:   %d cycles (", (int)cycles_total_polling);
    print_float((float)cycles_total_polling * 1000000.0f / TIMER_FREQ_HZ);
    xil_printf(" us)\r\n");
    
    xil_printf("  Optimized version: %d cycles (", (int)cycles_total_optimized);
    print_float((float)cycles_total_optimized * 1000000.0f / TIMER_FREQ_HZ);
    xil_printf(" us)\r\n");
    
    xil_printf("  Speedup: ");
    print_float((float)cycles_total_polling / cycles_total_optimized);
    xil_printf("x\r\n");
    
    xil_printf("  Correctness: %s\r\n", correct ? "PASS" : "FAIL");

    //==========================================================================
    // 3. THROUGHPUT COMPARISON
    //==========================================================================
    xil_printf("\r\n--- THROUGHPUT (%d blocks) ---\r\n", NUM_BLOCKS);
    
    float time_sec, throughput;
    
    // Polling version
    write_key(key);
    t_start = get_time_cycles();
    for(int i=0; i<NUM_BLOCKS; i++) {
        write_plaintext(pt);
        send_start();
        poll_done();
        // Skip read CT for throughput test
    }
    t_end = get_time_cycles();
    time_sec = (float)(t_end - t_start) / TIMER_FREQ_HZ;
    throughput = (NUM_BLOCKS * 16.0f) / (time_sec * 1024 * 1024);
    xil_printf("  Polling (no read):   ");
    print_float(throughput);
    xil_printf(" MB/s\r\n");
    
    // Optimized version (NOP delay, no read)
    t_start = get_time_cycles();
    for(int i=0; i<NUM_BLOCKS; i++) {
        aes128_encrypt_hw_fastest(pt);
    }
    t_end = get_time_cycles();
    time_sec = (float)(t_end - t_start) / TIMER_FREQ_HZ;
    throughput = (NUM_BLOCKS * 16.0f) / (time_sec * 1024 * 1024);
    xil_printf("  Optimized (NOP):     ");
    print_float(throughput);
    xil_printf(" MB/s\r\n");
    
    // Full version with read
    t_start = get_time_cycles();
    for(int i=0; i<NUM_BLOCKS; i++) {
        aes128_encrypt_hw_optimized(pt, ct);
    }
    t_end = get_time_cycles();
    time_sec = (float)(t_end - t_start) / TIMER_FREQ_HZ;
    throughput = (NUM_BLOCKS * 16.0f) / (time_sec * 1024 * 1024);
    xil_printf("  Optimized (w/read):  ");
    print_float(throughput);
    xil_printf(" MB/s\r\n");

    //==========================================================================
    // 4. THEORETICAL MAX
    //==========================================================================
    xil_printf("\r\n--- THEORETICAL ANALYSIS ---\r\n");
    xil_printf("  AES Core: 13 cycles @ 100MHz = 130ns/block\r\n");
    xil_printf("  Theoretical max: %.0f MB/s\r\n", 16.0f / (130e-9f * 1024 * 1024));
    xil_printf("\r\n");
    xil_printf("  Bottleneck: AXI bus transactions!\r\n");
    xil_printf("  Each AXI read/write ~ %d CPU cycles\r\n", (int)(cycles_write_pt/4));
    xil_printf("  Solution: Use DMA for bulk transfers\r\n");
    
    xil_printf("\r\n============================================================\r\n");
    xil_printf("  BENCHMARK COMPLETE\r\n");
    xil_printf("============================================================\r\n");

    return 0;
}