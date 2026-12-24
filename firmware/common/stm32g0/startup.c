/* Cortex-M0+ startup and vector table for the STM32G071 (RM0444 vector table: USART2 = IRQ 28). */
#include <stdint.h>

extern uint32_t _sidata[], _sdata[], _edata[], _sbss[], _ebss[], _estack[];
int main(void);
void SysTick_Handler(void);
void USART2_IRQHandler(void);

void Reset_Handler(void) {
  for (uint32_t *s = _sidata, *d = _sdata; d < _edata;) *d++ = *s++;
  for (uint32_t* d = _sbss; d < _ebss;) *d++ = 0;
  main();
  for (;;) {}
}

/* Any unexpected exception parks the core; the watchdog then resets it (outputs de-energise). */
void Default_Handler(void) {
  for (;;) {}
}

typedef void (*vec_t)(void);
__attribute__((section(".isr_vector"), used)) const vec_t g_vectors[16 + 32] = {
    (vec_t)(uintptr_t)_estack, Reset_Handler,
    Default_Handler, /* NMI */
    Default_Handler, /* HardFault */
    0, 0, 0, 0, 0, 0, 0,
    Default_Handler, /* SVCall */
    0, 0,
    Default_Handler, /* PendSV */
    SysTick_Handler,
    /* IRQ 0..31 */
    [16 + 0 ... 16 + 27] = Default_Handler,
    [16 + 28] = USART2_IRQHandler,
    [16 + 29 ... 16 + 31] = Default_Handler,
};
