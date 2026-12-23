// ARM7: sound + shared input. Talks to the ARM9 through a ring buffer in main RAM.
#include "hw.h"
#define REG_SOUNDCNT  R16(0x04000500)
#define REG_SOUNDBIAS R16(0x04000508)
#define REG_POWCNT2   R16(0x04000304)
#define REG_SPICNT    R16(0x040001C0)
#define REG_SPIDATA   R16(0x040001C2)
#define REG_EXTKEYIN  R16(0x04000136)
#define CH_CNT(c)  R32(0x04000400 + (c)*16)
#define CH_SAD(c)  R32(0x04000404 + (c)*16)
#define CH_TMR(c)  R16(0x04000408 + (c)*16)
#define CH_PNT(c)  R16(0x0400040A + (c)*16)
#define CH_LEN(c)  R32(0x0400040C + (c)*16)

// Real playback position: timer 2 ticks once per sample (same rate as the sound channels), timer 3 counts its overflows.
#define TM2_L R16(0x04000108)
#define TM2_H R16(0x0400010A)
#define TM3_L R16(0x0400010C)
#define TM3_H R16(0x0400010E)
static u32 played_total, played_last; static int clock_on;
static void clock_start(u32 timer) {                    // timer = the sound channel reload value (0x10000 - div); ARM7 timers run at twice the sound clock
    TM2_H = 0; TM3_H = 0; played_total = 0; played_last = 0;
    u32 div = 0x10000 - (timer & 0xFFFF);
    TM2_L = (u16)(0x10000 - 2 * div); TM3_L = 0;
    TM3_H = 0x84; TM2_H = 0x80; clock_on = 1;           // TM3: enable + count-up (cascade); TM2: enable, F/1
}
static void clock_update(void) {
    if (!clock_on) return;
    u32 c = TM3_L; played_total += (c - played_last) & 0xFFFF; played_last = c;
    MBOX[MB_PLAYED] = played_total;
}
static void spi_wait(void) { while (REG_SPICNT & 0x80) ; }
static void pm_write(u8 reg, u8 val) {
    spi_wait(); REG_SPICNT = 0x8000 | 0x0800 | 0x0002; REG_SPIDATA = reg;
    spi_wait(); REG_SPICNT = 0x8000 | 0x0002;          REG_SPIDATA = val; spi_wait();
}
static u8 pm_read(u8 reg) {
    spi_wait(); REG_SPICNT = 0x8000 | 0x0800 | 0x0002; REG_SPIDATA = reg | 0x80;
    spi_wait(); REG_SPICNT = 0x8000 | 0x0002;          REG_SPIDATA = 0; spi_wait();
    return REG_SPIDATA & 0xFF;
}

// ---- touch screen (TSC over SPI). Returns the pixel position using the calibration copied to main RAM by the firmware.
static u16 tsc_read(u32 cmd) {
    spi_wait(); REG_SPICNT = 0x8000 | 0x0800 | 0x0200 | 0x0001; REG_SPIDATA = cmd;
    spi_wait(); REG_SPIDATA = 0; spi_wait(); u16 hi = REG_SPIDATA;
    REG_SPICNT = 0x8000 | 0x0200 | 0x0001; REG_SPIDATA = 0; spi_wait(); u16 lo = REG_SPIDATA;
    return ((hi & 0x7F) << 5) | (lo >> 3);
}
static int sdiv(int n, int d) {                       // the ARM7 has no divide instruction: shift-subtract
    int neg = 0; if (n < 0) { n = -n; neg ^= 1; } if (d < 0) { d = -d; neg ^= 1; }
    unsigned q = 0, r = 0;
    for (int i = 31; i >= 0; i--) { r = (r << 1) | (((unsigned)n >> i) & 1); if (r >= (unsigned)d) { r -= d; q |= 1u << i; } }
    return neg ? -(int)q : (int)q;
}
static int cal(int adc, int a1, int p1, int a2, int p2, int lo, int hi) {
    int v = (a2 != a1) ? p1 + sdiv((adc - a1) * (p2 - p1), a2 - a1) : lo;
    return v < lo ? lo : v > hi ? hi : v;
}
static u32 touch_poll(void) {
    if (REG_EXTKEYIN & 0x40) return 0;                              // bit 6 = 0 while the pen is down
    int x = 0, y = 0, n = 0;
    for (int i = 0; i < 3; i++) { int rx = tsc_read(0xD1), ry = tsc_read(0x91); if (rx > 0 && ry > 0 && rx < 4095 && ry < 4095) { x += rx; y += ry; n++; } }
    if (!n) return 0;
    x = sdiv(x, n); y = sdiv(y, n);
    volatile u16 *pd = (volatile u16*)0x027FFCD8; volatile u8 *pb = (volatile u8*)0x027FFCDC;   // firmware user settings: touch calibration
    int ax1 = (s16)pd[0], ay1 = (s16)pd[1], ax2 = (s16)pd[3], ay2 = (s16)pd[4];
    int px1 = pb[0], py1 = pb[1], px2 = pb[6], py2 = pb[7];
    if (ax1 == ax2 || ay1 == ay2 || px1 == px2) { ax1 = 0x200; ay1 = 0x200; px1 = 32; py1 = 32; ax2 = 0xE00; ay2 = 0xE00; px2 = 224; py2 = 160; }
    return 0x80000000u | (cal(x, ax1, px1, ax2, px2, 0, 255) << 8) | cal(y, ay1, py1, ay2, py2, 0, 191);
}

// ---- command handler (entries are 8 words: cmd, a, b, c, d, e)
static void handle(u32 cmd, u32 a, u32 b, u32 c, u32 d, u32 e) {
    switch (cmd) {
    case CMD_STREAM:          // a = left ring, b = right ring, c = words per ring, d = timer, e = volume
        CH_CNT(0) = 0; CH_CNT(1) = 0;
        CH_SAD(0) = a; CH_TMR(0) = (u16)d; CH_PNT(0) = 0; CH_LEN(0) = c;
        CH_SAD(1) = b; CH_TMR(1) = (u16)d; CH_PNT(1) = 0; CH_LEN(1) = c;
        CH_CNT(0) = 0x80000000u | (1u << 29) | (1u << 27) | (0u << 16)   | (e & 0x7F);
        CH_CNT(1) = 0x80000000u | (1u << 29) | (1u << 27) | (127u << 16) | (e & 0x7F);
        clock_start(d); MBOX[MB_PLAYED] = 0; MBOX[MB_ACK] = MBOX[MB_ACK] + 1;
        break;
    case CMD_STOP: CH_CNT(0) = 0; CH_CNT(1) = 0; clock_update(); TM2_H = 0; TM3_H = 0; clock_on = 0; break;
    case CMD_VOL:             // a = music volume 0..127 (running stream)
        if (CH_CNT(0) & 0x80000000u) CH_CNT(0) = (CH_CNT(0) & ~0x7Fu) | (a & 0x7F);
        if (CH_CNT(1) & 0x80000000u) CH_CNT(1) = (CH_CNT(1) & ~0x7Fu) | (a & 0x7F);
        break;
    case CMD_SFX: {           // a = left, b = right (0 = mono), c = words, d = timer, e = volume | channel << 8
        int ch = (e >> 8) & 15, vol = e & 0x7F;
        CH_CNT(ch) = 0; CH_SAD(ch) = a; CH_TMR(ch) = (u16)d; CH_PNT(ch) = 0; CH_LEN(ch) = c;
        if (b) {
            CH_CNT(ch + 1) = 0; CH_SAD(ch + 1) = b; CH_TMR(ch + 1) = (u16)d; CH_PNT(ch + 1) = 0; CH_LEN(ch + 1) = c;
            CH_CNT(ch)     = 0x80000000u | (2u << 27) | (0u << 16)   | vol;
            CH_CNT(ch + 1) = 0x80000000u | (2u << 27) | (127u << 16) | vol;
        } else CH_CNT(ch) = 0x80000000u | (2u << 27) | (64u << 16) | vol;
        break; }
    }
}

int main(void) {
    REG_POWCNT2 |= 1;
    pm_write(0, (pm_read(0) | 1) & ~2);          // sound amp on, mute off
    REG_SOUNDCNT = 0x8000 | 0x7F;
    REG_SOUNDBIAS = 0x200;
    MBOX[MB_ALIVE] = 1;
    u32 tail = 0;
    for (;;) {
        while (REG_VCOUNT != 192) ;
        MBOX[MB_XY] = REG_EXTKEYIN;
        MBOX[MB_TOUCH] = touch_poll();
        while (tail != MBOX[6]) {
            volatile u32 *e = &MBOX[16 + (tail & 7) * 8];
            handle(e[0], e[1], e[2], e[3], e[4], e[5]);
            tail++;
        }
        clock_update();
        while (REG_VCOUNT == 192) ;
    }
}
