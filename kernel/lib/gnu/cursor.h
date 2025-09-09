#ifndef CURSOR_H
#define CURSOR_H

#include "io.h"

#define VGA_CMD_PORT 0x3D4
#define VGA_DATA_PORT 0x3D5

#define VGA_WIDTH 80 // Nombre de colonnes dans le mode texte VGA

static void set_cursor_position(uint16_t row, uint16_t col)
{
    uint16_t pos = row * VGA_WIDTH + col;

    outb(VGA_CMD_PORT, 0x0F); // Sélectionne l’octet bas
    outb(VGA_DATA_PORT, (uint8_t)(pos & 0xFF));

    outb(VGA_CMD_PORT, 0x0E); // Sélectionne l’octet haut
    outb(VGA_DATA_PORT, (uint8_t)((pos >> 8) & 0xFF));
}

static void get_cursor_position(uint16_t *row, uint16_t *col)
{
    uint16_t pos = 0;

    outb(VGA_CMD_PORT, 0x0F);
    pos |= inb(VGA_DATA_PORT);

    outb(VGA_CMD_PORT, 0x0E);
    pos |= ((uint16_t)inb(VGA_DATA_PORT)) << 8;

    *row = pos / VGA_WIDTH;
    *col = pos % VGA_WIDTH;
}

#endif //! CURSOR_H