OUTPUT_FORMAT(binary)
ENTRY(_start)
SECTIONS{ . = 0x100; .all : { *(.start) *(.text*) *(.rodata*) *(.data*) } . = ALIGN(4); __bss_start = .; .bss : { *(.bss*) *(COMMON) } . = ALIGN(16); image_end = .; /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) } }
