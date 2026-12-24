#ifdef KUNZITE_RAM_TRACE
.macro kunzite_mark offset
  mov x9, #0xb8000000
  add x9, x9, #\offset, lsl #12
  mov w10, #0x8000
  mov w11, #-1
1:
  str w11, [x9], #4
  subs w10, w10, #1
  b.ne 1b
  dsb sy
.endm
#endif
_Head:
  adr   x1, _Payload    /* Set _Entry address */
  b     _Start          /* Jump to the real code */

#if REQUIRES_KERNEL_HEADER == 1
_StackBase:
  .quad FD_BASE         /* Text Offset */

_StackSize:
  .quad FD_SIZE         /* Image Size */
  .quad 0               /* Flags */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .quad 0               /* Reserved */
  .ascii "ARM\x64"      /* ARM64 Magic */
  .long 0               /* Reserved */
#endif

_Start:
#ifdef KUNZITE_RAM_TRACE
  kunzite_mark 128
#endif
  mov   x4, x1
  ldr   x5, =FD_BASE
  cmp   x4, x5
  beq   _Entry
  ldr   x6,  =FD_SIZE

_CopyLoop:
  ldp   x2, x3, [x4], #16
  stp   x2, x3, [x5], #16
  subs  x6, x6, #16
  b.ne  _CopyLoop
  ldr   x5, =FD_BASE

_Entry:
#ifdef KUNZITE_RAM_TRACE
  kunzite_mark 176
#endif
  br    x5

_Dead:
  b     _Dead

.text
.align 4

_Payload:
