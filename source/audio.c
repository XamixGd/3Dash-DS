// ARM9 audio: NitroFS reader, WAV parser, music streaming and sound effects.
// The ROM's NitroFS has exactly the same folders/files as the repo (Audio/..., Graphics/..., Credits.txt).
#include "hw.h"
#include "audio.h"

void *memcpy(void *d, const void *s, unsigned n);
void *memset(void *d, int c, unsigned n);

// ------------------------------------------------------------------ cartridge reads
static void card_read512(u32 addr, u32 *dst) {
    while (REG_ROMCTRL & (1u << 31)) ;
    REG_AUXSPICNT = 0xA000;
    REG_CARD_CMD(0) = 0xB7; REG_CARD_CMD(1) = addr >> 24; REG_CARD_CMD(2) = addr >> 16;
    REG_CARD_CMD(3) = addr >> 8; REG_CARD_CMD(4) = addr; REG_CARD_CMD(5) = 0; REG_CARD_CMD(6) = 0; REG_CARD_CMD(7) = 0;
    REG_ROMCTRL = (1u << 31) | (1u << 29) | (1u << 27) | (1u << 24) | 0x1FFF | (0x3F << 16);
    do { if (REG_ROMCTRL & (1u << 23)) { u32 w = REG_CARD_DATA; if (dst) *dst++ = w; } } while (REG_ROMCTRL & (1u << 31));
}
static void card_read(u32 addr, void *dst, u32 len) {            // addr and len multiples of 512
    u32 *d = dst;
    for (u32 o = 0; o < len; o += 512) { card_read512(addr + o, d); d += 128; }
}

// 4096-byte read (addr multiple of 4096): one command instead of eight, so the card's access latency is paid once.
static void card_read4k(u32 addr, u32 *dst) {
    while (REG_ROMCTRL & (1u << 31)) ;
    REG_AUXSPICNT = 0xA000;
    REG_CARD_CMD(0) = 0xB7; REG_CARD_CMD(1) = addr >> 24; REG_CARD_CMD(2) = addr >> 16;
    REG_CARD_CMD(3) = addr >> 8; REG_CARD_CMD(4) = addr; REG_CARD_CMD(5) = 0; REG_CARD_CMD(6) = 0; REG_CARD_CMD(7) = 0;
    REG_ROMCTRL = (1u << 31) | (1u << 29) | (1u << 27) | (4u << 24) | 0x1FFF | (0x3F << 16);
    do { if (REG_ROMCTRL & (1u << 23)) { u32 w = REG_CARD_DATA; if (dst) *dst++ = w; } } while (REG_ROMCTRL & (1u << 31));
}

// ------------------------------------------------------------------ NitroFS
static u32 fnt_off, fnt_size, fat_off, fat_size;
static u8  fnt_buf[8192] __attribute__((aligned(4)));
static u32 fat_buf[1024];
static int nfs_ok;

static void nfs_init(void) {
    volatile u32 *hdr = (volatile u32*)0x027FFE00;               // header copy left by the boot code
    fnt_off = hdr[0x40 / 4]; fnt_size = hdr[0x44 / 4]; fat_off = hdr[0x48 / 4]; fat_size = hdr[0x4C / 4];
    if (!fnt_off || fnt_size > sizeof(fnt_buf) || fat_size > sizeof(fat_buf)) return;
    card_read(fnt_off, fnt_buf, (fnt_size + 511) & ~511u);
    card_read(fat_off, fat_buf, (fat_size + 511) & ~511u);
    nfs_ok = 1;
}
// path like "Audio/Misc/MenuLoop.wav"; returns file id or -1
static int nfs_find(const char *path) {
    u32 dir = 0xF000;
    while (*path) {
        const char *c = path; int len = 0; while (c[len] && c[len] != '/') len++;
        int last = (c[len] == 0);
        const u8 *ent = fnt_buf + (dir & 0xFFF) * 8;
        u32 sub = *(const u32*)ent; u32 fid = *(const u16*)(ent + 4);
        const u8 *q = fnt_buf + sub; int found = 0;
        while (*q) {
            int l = *q & 0x7F, isdir = *q & 0x80; q++;
            int match = (l == len); for (int i = 0; match && i < l; i++) if (q[i] != c[i]) match = 0;
            if (isdir) { u32 id = q[l] | (q[l + 1] << 8); if (match && !last) { dir = id; found = 1; break; } q += l + 2; }
            else { if (match && last) return (int)fid; fid++; q += l; }
        }
        if (!found && !last) return -1;
        if (last) return -1;
        path = c + len + 1;
    }
    return -1;
}
static int path_for_id(int id, char *out) {                       // AUDIO_DATABASE path -> NitroFS path
    for (unsigned i = 0; i < AUDIO_DATABASE_COUNT; i++) if ((int)AUDIO_DATABASE[i].id == id) {
        const char *s = AUDIO_DATABASE[i].filePath; while (*s && *s != '\\') s++; if (*s) s++;
        int n = 0; for (; *s && n < 120; s++) out[n++] = (*s == '\\') ? '/' : *s;
        out[n] = 0; return 1;
    }
    return 0;
}


// whole file -> RAM (dst 4-aligned, cap >= file size rounded up to 512). Returns the file size or 0.
u32 nfs_load(const char *path, void *dst, u32 cap) {
    if (!nfs_ok) return 0;
    int fid = nfs_find(path); if (fid < 0 || (u32)fid * 8 + 8 > fat_size) return 0;
    u32 start = fat_buf[fid * 2], end = fat_buf[fid * 2 + 1], size = end - start, rd = (size + 511) & ~511u;
    if (rd > cap) return 0;
    card_read(start, dst, rd); return size;
}
static u8 tbuf[1024] __attribute__((aligned(4)));
static void rom_peek(u32 abs, u8 *dst, int n) {                    // n <= 512, any alignment
    u32 base = abs & ~511u; card_read(base, tbuf, 1024);
    for (int i = 0; i < n; i++) dst[i] = tbuf[(abs - base) + i];
}

// ------------------------------------------------------------------ WAV
typedef struct { u32 rom, dataOff, dataLen; int ch, bits, rate; int hasLoop; u32 loopS, loopE; } Wav;   // loopS/loopE: sample frames from the 'smpl' chunk
static u8 hdrbuf[2048] __attribute__((aligned(4)));
static int wav_open(int audioId, Wav *w) {
    char path[128]; if (!nfs_ok || !path_for_id(audioId, path)) return 0;
    int fid = nfs_find(path); if (fid < 0 || (u32)fid * 8 + 8 > fat_size) return 0;
    u32 start = fat_buf[fid * 2], end = fat_buf[fid * 2 + 1];
    card_read(start, hdrbuf, 2048);
    if (hdrbuf[0] != 'R' || hdrbuf[8] != 'W') return 0;
    u32 pos = 12; int have_fmt = 0;
    while (pos + 8 <= 2048) {
        u32 sz = *(u32*)(hdrbuf + pos + 4);
        if (hdrbuf[pos] == 'f' && hdrbuf[pos + 1] == 'm') {
            w->ch = *(u16*)(hdrbuf + pos + 10); w->rate = *(u32*)(hdrbuf + pos + 12); w->bits = *(u16*)(hdrbuf + pos + 22); have_fmt = 1;
        } else if (hdrbuf[pos] == 'd' && hdrbuf[pos + 1] == 'a') {
            w->rom = start; w->dataOff = pos + 8; w->dataLen = sz; if (w->dataOff + w->dataLen > end - start) w->dataLen = end - start - w->dataOff;
            w->hasLoop = 0;
            u32 cp = pos + 8 + sz + (sz & 1);                       // chunks after the audio (smpl = loop start / loop end)
            for (int k = 0; k < 8 && cp + 8 <= end - start; k++) {
                u8 ch[48]; rom_peek(start + cp, ch, 8); u32 csz = *(u32*)(ch + 4);
                if (ch[0] == 's' && ch[1] == 'm' && ch[2] == 'p' && ch[3] == 'l' && csz >= 60) {
                    u8 sm[68]; rom_peek(start + cp + 8, sm, 60);
                    if (*(u32*)(sm + 28) >= 1) { w->hasLoop = 1; w->loopS = *(u32*)(sm + 44); w->loopE = *(u32*)(sm + 48); }
                    break;
                }
                cp += 8 + csz + (csz & 1);
            }
            if (w->hasLoop) { u32 tot = w->dataLen / (w->ch * (w->bits / 8)); if (w->loopE >= tot) w->loopE = tot - 1; if (w->loopS >= w->loopE) w->hasLoop = 0; }
            return have_fmt && w->ch >= 1 && w->ch <= 2 && (w->bits == 8 || w->bits == 16);
        }
        pos += 8 + sz + (sz & 1);
    }
    return 0;
}

// ------------------------------------------------------------------ mailbox to the ARM7 (ring of 8 entries, 8 words each)
static u32 mb_head;
void send(u32 cmd, u32 a, u32 b, u32 c, u32 d, u32 e) {
    volatile u32 *en = &MBOX[16 + (mb_head & 7) * 8];
    en[0] = cmd; en[1] = a; en[2] = b; en[3] = c; en[4] = d; en[5] = e;
    mb_head++; MBOX[6] = mb_head;
}

// ------------------------------------------------------------------ music streaming
#define RING 32768                       // samples per channel (power of two)
static s16 *const ringL = (s16*)0x02200000;
static s16 *const ringR = (s16*)0x02210000;
static struct {
    Wav w; int active, loop, id, paused;
    u32 pos;                             // byte position inside the data chunk
    u32 written;                         // samples produced
    u64 played_q16, spf_q16;             // (unused: the ARM7 now reports the real playback position)
    u32 stream_no;                       // number of CMD_STREAMs sent (compared with MBOX[MB_ACK])
    u32 restart_sample;                  // where a pause/resume continues
    u32 timer;
} ms;
static u8 blk[4096] __attribute__((aligned(4))); static u32 blk_addr = 0xFFFFFFFF;
static inline u8 src_byte(u32 off) {
    u32 a = ms.w.rom + ms.w.dataOff + off, base = a & ~4095u;
    if (base != blk_addr) { card_read4k(base, (u32*)blk); blk_addr = base; }
    return blk[a & 4095];
}
static void produce(int n) {
    int bpf = ms.w.ch * (ms.w.bits / 8);
    while (n > 0) {
        u32 endpos = (ms.loop && ms.w.hasLoop) ? (ms.w.loopE + 1) * bpf : ms.w.dataLen;      // loop end from the WAV 'smpl' chunk
        if (ms.pos + bpf > endpos && ms.loop) ms.pos = ms.w.hasLoop ? ms.w.loopS * bpf : 0;
        if (ms.pos + bpf > ms.w.dataLen) {                                   // end of the song: silence
            while (n-- > 0) { ringL[ms.written & (RING - 1)] = 0; ringR[ms.written & (RING - 1)] = 0; ms.written++; }
            return;
        }
        u32 a = ms.w.rom + ms.w.dataOff + ms.pos, base = a & ~4095u, inb = a & 4095;
        if (base != blk_addr) { card_read4k(base, (u32*)blk); blk_addr = base; }
        int run = (int)((endpos - ms.pos) / bpf); int inblk = (int)((4096 - inb) / bpf);
        if (inblk < 1 || (inb % bpf)) {                                       // a sample straddling two blocks (never happens with normal WAVs)
            s16 l = 0, r = 0;
            if (ms.w.bits == 16) { l = (s16)(src_byte(ms.pos) | (src_byte(ms.pos + 1) << 8)); r = ms.w.ch == 2 ? (s16)(src_byte(ms.pos + 2) | (src_byte(ms.pos + 3) << 8)) : l; }
            else { l = (s16)((src_byte(ms.pos) - 128) << 8); r = ms.w.ch == 2 ? (s16)((src_byte(ms.pos + 1) - 128) << 8) : l; }
            ringL[ms.written & (RING - 1)] = l; ringR[ms.written & (RING - 1)] = r; ms.written++; ms.pos += bpf; n--; continue;
        }
        if (run > inblk) run = inblk;
        if (run > n) run = n;
        u32 w = ms.written;
        if (ms.w.bits == 16) {                                                // fast path: straight from the 4 KB block
            const s16 *p = (const s16*)(blk + inb);
            if (ms.w.ch == 2) for (int k = 0; k < run; k++, w++) { ringL[w & (RING - 1)] = p[0]; ringR[w & (RING - 1)] = p[1]; p += 2; }
            else              for (int k = 0; k < run; k++, w++) { s16 v = *p++; ringL[w & (RING - 1)] = v; ringR[w & (RING - 1)] = v; }
        } else {
            const u8 *p = blk + inb;
            if (ms.w.ch == 2) for (int k = 0; k < run; k++, w++) { ringL[w & (RING - 1)] = (s16)((p[0] - 128) << 8); ringR[w & (RING - 1)] = (s16)((p[1] - 128) << 8); p += 2; }
            else              for (int k = 0; k < run; k++, w++) { s16 v = (s16)((*p++ - 128) << 8); ringL[w & (RING - 1)] = v; ringR[w & (RING - 1)] = v; }
        }
        ms.written = w; ms.pos += run * bpf; n -= run;
    }
}
static int g_vol = 100;                                       // master volume 0..100 (percent)
void audio_set_volume(int pct) { if (pct < 0) pct = 0; if (pct > 100) pct = 100; g_vol = pct; send(CMD_VOL, 100 * pct / 100, 0, 0, 0, 0); }
int audio_get_volume(void) { return g_vol; }
static u32 real_played(void) {                                    // samples the ARM7 has really played (0 until it acknowledges the stream)
    if (MBOX[MB_ACK] != ms.stream_no) return 0;
    return MBOX[MB_PLAYED];
}
static void stream_start_at(u32 sample) {
    send(CMD_STOP, 0, 0, 0, 0, 0);
    int bpf = ms.w.ch * (ms.w.bits / 8);
    u32 total = ms.w.dataLen / bpf;
    if (ms.loop && ms.w.hasLoop) { if (sample > ms.w.loopE) sample = ms.w.loopS + (sample - ms.w.loopS) % (ms.w.loopE + 1 - ms.w.loopS); }
    else if (ms.loop && total) sample %= total; else if (sample > total) sample = total;
    ms.pos = sample * bpf; ms.written = 0; ms.played_q16 = 0; ms.restart_sample = sample;
    blk_addr = 0xFFFFFFFF;
    for (int i = 0; i < 4; i++) produce(2048);                  // pre-fill ~8192 samples
    u32 div = 16756991 / (u32)ms.w.rate; ms.timer = 0x10000 - div;
    ms.spf_q16 = ((u64)16756991 * 65536 * 10000) / ((u64)div * 598261);
    ms.stream_no++;
    send(CMD_STREAM, (u32)ringL, (u32)ringR, RING / 2, ms.timer, 100 * g_vol / 100);
    ms.active = 1; ms.paused = 0;
}
void music_play(int audioId, int loop) {
    if (!nfs_ok) return;
    Wav w; if (!wav_open(audioId, &w)) { ms.active = 0; return; }
    ms.w = w; ms.loop = loop; ms.id = audioId;
    stream_start_at(0);
}
void music_stop(void) { send(CMD_STOP, 0, 0, 0, 0, 0); ms.active = 0; ms.paused = 0; }
void music_pause(void) {
    if (!ms.active || ms.paused) return;
    ms.restart_sample += real_played(); ms.paused = 1; send(CMD_STOP, 0, 0, 0, 0, 0);
}
void music_resume(void) { if (ms.active && ms.paused) stream_start_at(ms.restart_sample); }
void music_update(void) {
    if (!ms.active || ms.paused) return;
    u32 played = real_played();                                    // the ring is refilled from the true position, whatever the frame rate
    int guard = 24;
    while (guard-- && ms.written < played + 8192 + 4096 && ms.written - played < RING - 4096) produce(512);
}

// ------------------------------------------------------------------ sound effects (small PCM, kept in RAM)
typedef struct { u32 l, r, words, timer; int ch; } Sfx;
static Sfx sfx[4];
static const int sfx_ids[4] = { SFX_BUTTON_CLICK, SFX_DEATH, SFX_END, SFX_LEVEL_PLAY };
static u8 *sfx_pool = (u8*)0x02300000;
static void sfx_load(int slot) {
    Wav w; Sfx *s = &sfx[slot]; s->words = 0;
    if (!wav_open(sfx_ids[slot], &w) || w.bits != 8) return;
    u32 frames = w.dataLen / w.ch, words = (frames + 3) / 4;
    u8 *L = sfx_pool; sfx_pool += words * 4; u8 *R = 0; if (w.ch == 2) { R = sfx_pool; sfx_pool += words * 4; }
    for (u32 i = 0; i < words * 4; i++) { L[i] = 0; if (R) R[i] = 0; }
    u32 first = w.rom + w.dataOff, base = first & ~511u, last = first + w.dataLen;
    static u32 tmp[128]; u32 idx = 0;
    for (u32 a = base; a < last; a += 512) {
        card_read512(a, tmp); const u8 *b = (const u8*)tmp;
        for (u32 i = 0; i < 512; i++) {
            u32 addr = a + i; if (addr < first || addr >= last) continue;
            u32 off = idx++; u8 v = b[i] ^ 0x80;                    // unsigned 8-bit -> signed
            if (w.ch == 1) L[off] = v; else if (off & 1) R[off >> 1] = v; else L[off >> 1] = v;
        }
    }
    u32 div = 16756991 / (u32)w.rate; s->timer = 0x10000 - div;
    s->l = (u32)L; s->r = (u32)R; s->words = words; s->ch = 2 + slot * 2;
}
void sfx_play(int audioId) {
    for (int i = 0; i < 4; i++) if (sfx_ids[i] == audioId && sfx[i].words)
        send(CMD_SFX, sfx[i].l, sfx[i].r, sfx[i].words, sfx[i].timer, (110 * g_vol / 100) | (sfx[i].ch << 8));
}
void audio_init(void) {
    REG_EXMEMCNT &= ~(1 << 11);                                   // give the card slot to the ARM9
    nfs_init();
    if (nfs_ok) for (int i = 0; i < 4; i++) sfx_load(i);
}
int audio_ready(void) { return nfs_ok; }
