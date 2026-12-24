#ifdef KUNZITE_RAM_TRACE
STATIC VOID KunziteMark (UINTN Stage) {
  volatile UINT32 *Line = (volatile UINT32 *)(UINTN)(0xB8000000ULL + (128 + Stage * 48) * 4096);
  for (UINTN Index = 0; Index < 32768; Index++) {
    Line[Index] = (Stage & 1) ? 0xFF00FF00 : 0xFFFFFFFF;
  }
  __asm__ volatile ("dsb sy" ::: "memory");
}
#else
#define KunziteMark(n) ((void)0)
#endif
