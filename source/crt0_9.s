    .section .init, "ax"
    .arm
    .global _start
_start:
    mov   r0, #0x04000000
    str   r0, [r0, #0x208]        @ IME = 0
    ldr   sp, =0x021F0000
    @ ---- CPU caches (the ARM9 runs ~5x faster with them) ------------------------------------------
    mov   r0, #0
    mcr   p15, 0, r0, c7, c5, 0       @ invalidate instruction cache
    mcr   p15, 0, r0, c7, c6, 0       @ invalidate data cache
    mcr   p15, 0, r0, c7, c10, 4      @ drain write buffer
    ldr   r0, =0x0000003F             @ region 0: everything (4GB), uncached, no write buffer
    mcr   p15, 0, r0, c6, c0, 0
    ldr   r0, =0x0200002B             @ region 1: main RAM 4MB, cached (write-through)
    mcr   p15, 0, r0, c6, c1, 0
    ldr   r0, =0x023FF017             @ region 2: last 4KB of main RAM (mailbox shared with the ARM7), NOT cached
    mcr   p15, 0, r0, c6, c2, 0
    ldr   r0, =0x0600002F             @ region 3: VRAM 16MB, uncached but write-buffered
    mcr   p15, 0, r0, c6, c3, 0
    ldr   r0, =0x00000002             @ cacheable: region 1 only (data + instructions)
    mcr   p15, 0, r0, c2, c0, 0
    mcr   p15, 0, r0, c2, c0, 1
    ldr   r0, =0x00000008             @ write buffer: region 3 only (regions that are cached stay write-through)
    mcr   p15, 0, r0, c3, c0, 0
    ldr   r0, =0x00003333             @ full access for regions 0-3 (data + instructions)
    mcr   p15, 0, r0, c5, c0, 2
    mcr   p15, 0, r0, c5, c0, 3
    mrc   p15, 0, r0, c1, c0, 0
    orr   r0, r0, #1                  @ protection unit
    orr   r0, r0, #4                  @ data cache
    orr   r0, r0, #0x1000             @ instruction cache
    mcr   p15, 0, r0, c1, c0, 0
    ldr   r0, =__bss_start
    ldr   r1, =__bss_end
    mov   r2, #0
1:  cmp   r0, r1
    strlo r2, [r0], #4
    blo   1b
    bl    main
2:  b     2b
    .pool
