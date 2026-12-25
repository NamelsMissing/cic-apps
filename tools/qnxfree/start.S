/* start.S: eigener Startcode fuer QNX 6.3 auf SH4 (freier Bau mit Debian-GCC, ohne QNX-SDK).
 *
 * Aufrufkonvention (GESICHERT aus der Struktur eines vorhandenen QNX-SH4-Programms, WISSEN_CIC.md):
 *   beim Eintritt: Stapel = argc, argv[], 0, envp[], 0, auxv ...; r0 = Ende-Funktion des Laders (ldqnx)
 *   Ablauf: __set_fpscr(0xC0000); _init_libc(argc, argv, envp, auxv, r0 als 5. Argument auf dem Stapel);
 *           exit(main(argc, argv, envp))
 * Eigene Umsetzung (kein uebernommener Code). Ob sie auf dem CIC laeuft: VERMUTUNG bis zum Auto-Test. */
    .text
    .align  2
    .global _btext
_btext:
    .global _start
    .type   _start, @function
_start:
    mov.l   r0, @-r15           /* Ende-Funktion des Laders: 5. Argument fuer _init_libc (liegt bei @r15) */
    mov.l   @(4, r15), r8       /* argc */
    mov     r15, r9
    add     #8, r9              /* argv */
    mov     r8, r10
    shll2   r10
    add     r9, r10
    add     #4, r10             /* envp = &argv[argc + 1] */
    mov     r10, r11
1:  mov.l   @r11+, r1           /* hinter das Ende von envp laufen */
    tst     r1, r1
    bf      1b                  /* r11 = auxv */
    mov.l   .L_set_fpscr, r1
    mov.l   .L_fpscr, r4
    jsr     @r1
    nop
    mov     r8, r4
    mov     r9, r5
    mov     r10, r6
    mov     r11, r7
    mov.l   .L_init_libc, r1
    jsr     @r1
    nop
    mov     r8, r4
    mov     r9, r5
    mov     r10, r6
    mov.l   .L_main, r1
    jsr     @r1
    nop
    mov     r0, r4
    mov.l   .L_exit, r1
    jmp     @r1
    nop
    .align  2
.L_set_fpscr:
    .long   __set_fpscr
.L_fpscr:
    .long   0x000c0000
.L_init_libc:
    .long   _init_libc
.L_main:
    .long   main
.L_exit:
    .long   exit
    .size   _start, . - _start

/* FPSCR-Werte fuer __set_fpscr (libgcc): [0] einfache, [1] doppelte Genauigkeit (PR-Bit 0x80000).
 * Bei QNX-Programmen liegt dieses Feld im Programm und wird exportiert (wie im untersuchten Beispiel). */
    .data
    .align  2
    .global __fpscr_values
    .type   __fpscr_values, @object
__fpscr_values:
    .long   0
    .long   0x00080000
    .size   __fpscr_values, 8
