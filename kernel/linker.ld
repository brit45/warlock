/* filepath: /home/brito/Documents/x86-bootloader/kernel/kernel.ld */
ENTRY(_start)

SECTIONS
{
    /* Adresse de chargement du kernel */
    . = 0x1000;

    /* Section texte (code) */
    .text : {
        *(.text)
    }

    /* Section rodata (constantes) */
    .rodata : {
        *(.rodata)
    }

    /* Section data (données initialisées) */
    .data : {
        *(.data)
    }

    /* Section bss (données non initialisées) */
    .bss : {
        *(.bss)
        *(COMMON)
    }

    /* Export de la variable KERNEL_SECTORS pour le kernel */
    KERNEL_SECTORS = DEFINED(__kernel_sectors) ? __kernel_sectors : 20;
}