/* STM32G071KB: 128 KiB flash, 36 KiB SRAM */
MEMORY {
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 126K  /* last 2 KiB page: boot-epoch log */
  RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 36K
}
ENTRY(Reset_Handler)
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .text : {
    __flash_start = .;
    KEEP(*(.isr_vector))
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH
  _sidata = LOADADDR(.data);
  .data : {
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH
  .crc : {
    . = ALIGN(4);
    __crc_word = .;
    LONG(0xFFFFFFFF)
  } > FLASH
  .bss (NOLOAD) : {
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM
  /DISCARD/ : { *(.ARM.exidx*) *(.comment) }
}
