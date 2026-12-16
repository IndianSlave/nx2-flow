/* ovl32: a 32-bit module of three segments (code, read-only data with the dynamic tables, data and bss), as an NSO has them */
OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(__module_start)

PHDRS {
    text PT_LOAD FLAGS(5);
    rodata PT_LOAD FLAGS(4);
    data PT_LOAD FLAGS(6);
    dyn PT_DYNAMIC;
}

SECTIONS {
    . = 0;
    .text : { KEEP(*(.text.crt0)) *(.text .text.*) } :text
    .plt : { *(.plt) } :text
    . = ALIGN(0x1000);
    .rodata : { *(.rodata .rodata.*) } :rodata
    .hash : { *(.hash) } :rodata
    .dynsym : { *(.dynsym) } :rodata
    .dynstr : { *(.dynstr) } :rodata
    .rel.dyn : { *(.rel.dyn) *(.rel.*) } :rodata
    . = ALIGN(0x1000);
    .dynamic : { *(.dynamic) } :data :dyn
    .got : { *(.got.plt) *(.got) } :data
    .data : { *(.data .data.*) } :data
    . = ALIGN(8);
    HIDDEN(__bss_start = .);
    .bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(8); HIDDEN(__module_object = .); . += 0x100; } :data
    HIDDEN(__bss_end = .);
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.interp) *(.ARM.attributes) }
}
