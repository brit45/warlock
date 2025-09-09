#ifndef _PRINTF_VGA_H_
#define _PRINTF_VGA_H_

#include "stdint.h"
#include "cursor.h"
#include <stdbool.h>

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((volatile uint16_t *)0xB8000)

static uint16_t *vga_buffer = VGA_MEMORY;
static uint8_t cursor_x = 0;
static uint8_t cursor_y = 0;

static uint8_t vga_color = 0x07; // Blanc sur noir par défaut

static void clearScreen() {

    for (int i = 0; i < VGA_HEIGHT * VGA_WIDTH; i++)
    {
        vga_buffer[i] = (0x0F << 8) | ' ';
    }
}

static void ResetScreen()
{

    clearScreen();
    cursor_x = 0;
    cursor_y = 0;

    set_cursor_position(0, 0);
}

static char scancode_to_ascii(uint8_t scancode);

static void parse_ansi_color(const char **p)
{
    // Format attendu : \033[<code1>;<code2>;...m
    if (p[0][0] == '\033' && p[0][1] == '[')
    {
        const char *s = *p + 2;
        uint8_t new_color = vga_color; // Conserve la couleur courante
        while (*s && *s != 'm')
        {
            int code = 0;
            // Parse le code numérique
            while (*s >= '0' && *s <= '9')
            {
                code = code * 10 + (*s - '0');
                s++;
            }
            // Applique le code
            switch (code)
            {
                case 0:  new_color = 0x07; break; // Reset
                case 30: new_color = (new_color & 0xF0) | 0x00; break; // Noir
                case 31: new_color = (new_color & 0xF0) | 0x04; break; // Rouge
                case 32: new_color = (new_color & 0xF0) | 0x02; break; // Vert
                case 33: new_color = (new_color & 0xF0) | 0x0E; break; // Jaune
                case 34: new_color = (new_color & 0xF0) | 0x01; break; // Bleu
                case 35: new_color = (new_color & 0xF0) | 0x05; break; // Magenta
                case 36: new_color = (new_color & 0xF0) | 0x03; break; // Cyan
                case 37: new_color = (new_color & 0xF0) | 0x07; break; // Blanc
                case 40: new_color = (new_color & 0x0F) | 0x00 << 4; break; // Fond noir
                case 41: new_color = (new_color & 0x0F) | 0x04 << 4; break; // Fond rouge
                case 42: new_color = (new_color & 0x0F) | 0x02 << 4; break; // Fond vert
                case 43: new_color = (new_color & 0x0F) | 0x0E << 4; break; // Fond jaune
                case 44: new_color = (new_color & 0x0F) | 0x01 << 4; break; // Fond bleu
                case 45: new_color = (new_color & 0x0F) | 0x05 << 4; break; // Fond magenta
                case 46: new_color = (new_color & 0x0F) | 0x03 << 4; break; // Fond cyan
                case 47: new_color = (new_color & 0x0F) | 0x07 << 4; break; // Fond blanc
                case 1:  new_color |= 0x08; break; // Bold
                case 22: new_color &= ~0x08; break; // Normal intensity
                case 4:  new_color |= 0x80; break; // Underline (simulé)
                case 24: new_color &= ~0x80; break; // Remove underline
                // Ajoute d'autres effets si besoin
            }
            // Passe au prochain code si ';'
            if (*s == ';')
                s++;
        }
        if (*s == 'm')
        {
            vga_color = new_color;
            *p = s + 1; // Avance le pointeur après le 'm'
        }
    }
}

static void vga_put_char(char c)
{
    if (c == '\n')
    {
        cursor_x = 0;
        cursor_y++;
    }
    else
    {
        const size_t index = cursor_y * VGA_WIDTH + cursor_x;
        vga_buffer[index] = ((uint16_t)vga_color << 8) | c;
        cursor_x++;
        if (cursor_x >= VGA_WIDTH)
        {
            cursor_x = 0;
            cursor_y++;
        }
    }
    if (cursor_y >= VGA_HEIGHT)
    {
        for (size_t y = 1; y < VGA_HEIGHT; y++)
        {
            for (size_t x = 0; x < VGA_WIDTH; x++)
            {
                vga_buffer[(y - 1) * VGA_WIDTH + x] = vga_buffer[y * VGA_WIDTH + x];
            }
        }
        for (size_t x = 0; x < VGA_WIDTH; x++)
        {
            vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = ((uint16_t)vga_color << 8) | ' ';
        }
        cursor_y = VGA_HEIGHT - 1;
    }
}

static void vga_puts(const char *str)
{
    while (*str)
    {
        vga_put_char(*str++);
    }
}

static void vga_put_uint(uint32_t value)
{
    char buf[10];
    int i = 0;
    if (value == 0)
    {
        vga_put_char('0');
        return;
    }
    while (value > 0)
    {
        buf[i++] = '0' + (value % 10);
        value /= 10;
    }
    while (i--)
    {
        vga_put_char(buf[i]);
    }
}

static void vga_put_hex(uint32_t value)
{
    const char *digits = "0123456789ABCDEF";
    vga_puts("0x");
    for (int i = 7; i >= 0; i--)
    {
        vga_put_char(digits[(value >> (i * 4)) & 0xF]);
    }
}

static void printf(const char *format, uint32_t *args)
{
    for (const char *p = format; *p; )
    {
        if (*p == '\033')
        {
            parse_ansi_color(&p);
            continue;
        }
        if(*p == '\t') {
            int tab_size = 4;
            int spaces = tab_size - (cursor_x % tab_size);
            for (int i = 0; i < spaces; i++) {
                vga_put_char(' ');
            }
            p++;
            continue; // Correction ici : on continue la boucle principale
        }
        if (*p == '%')
        {
            p++;
            switch (*p)
            {
            case 's':
                vga_puts((const char *)*args++);
                break;
            case 'd':
            case 'u':
                vga_put_uint(*args++);
                break;
            case 'x':
                vga_put_hex(*args++);
                break;
            case '%':
                vga_put_char('%');
                break;
            default:
                vga_put_char('%');
                vga_put_char(*p);
                break;
            }
            p++;
        }
        else
        {
            vga_put_char(*p++);
        }
    }
    set_cursor_position(cursor_y, cursor_x);
}

static char get_char()
{
    char c = 0;
    uint8_t scancode = 0;
    while (c == 0)
    {
        // Wait for a key press (polling the keyboard controller)
        if ((inb(0x64) & 0x1) != 0)
        {
            scancode = inb(0x60);
            c = scancode_to_ascii(scancode);
        }
    }
    return c;
}

// État global de Shift
static bool shift_pressed = false;

// Mappage AZERTY sans Shift
static const char azerty_map[128] = {
    0, 27, '&', 'é', '"', '\'', '(', '-', 'è', '_', 'ç', 'à', ')', '=', '\b', '\t',
    'a', 'z', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '^', '$', '\n', 0, 'q', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', 'm', 'ù', '*', 0, 0, 'w', 'x', 'c', 'v',
    'b', 'n', ',', ';', ':', '!', 0, '*', 0, ' ', 0, 0, 0, 0, 0, 0,
    // Le reste peut être rempli si nécessaire
};

// Mappage AZERTY avec Shift
static const char azerty_shift_map[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '°', '+', '\b', '\t',
    'A', 'Z', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '¨', '£', '\n', 0, 'Q', 'S',
    'D', 'F', 'G', 'H', 'J', 'K', 'L', 'M', '%', 'µ', 0, 0, 'W', 'X', 'C', 'V',
    'B', 'N', '?', '.', '/', '§', 0, '*', 0, ' ', 0, 0, 0, 0, 0, 0,
    // Le reste peut être rempli si nécessaire
};

static char scancode_to_ascii(uint8_t scancode)
{
    switch (scancode)
    {
    case 0x2A: // Left Shift press
    case 0x36: // Right Shift press
        shift_pressed = true;
        return 0;
    case 0xAA: // Left Shift release
    case 0xB6: // Right Shift release
        shift_pressed = false;
        return 0;
    default:
        if (scancode >= 128)
            return 0; // Ignore release codes or invalids

        return shift_pressed ? azerty_shift_map[scancode] : azerty_map[scancode];
    }
}

static void input_text(char *buffer, size_t max_length)
{
    size_t index = 0;
    while (index < max_length - 1)
    {
        uint8_t scancode = 0;
        char c = 0;
        // Wait for a valid ASCII character
        while (c == 0)
        {
            if ((inb(0x64) & 0x1) != 0)
            {
                scancode = inb(0x60);
                c = scancode_to_ascii(scancode);

                if ((unsigned char)c < 128 && c >= 32)
                {
                    buffer[index++] = (unsigned char)c;
                    vga_put_char((unsigned char)c);
                }

                // Correction : gestion correcte du curseur
                set_cursor_position(cursor_y, cursor_x);
            }
        }

        if (c == '\r' || c == '\n') // Enter key
        {
            vga_put_char('\n');
            break;
        }
        else if (c == '\b') // Backspace key
        {
            if (index > 0)
            {
                index--;
                buffer[index] = 0;

                if (cursor_x > 0)
                    cursor_x--;
                else if (cursor_y > 0)
                {
                    cursor_x = VGA_WIDTH - 1;
                    cursor_y--;
                }
                set_cursor_position(cursor_y, cursor_x);
                vga_put_char(' ');
                cursor_x--;
            }
        }
        // Pas besoin de réafficher le caractère ici, déjà fait plus haut
        // Ignore non-printable characters
    }

    buffer[index] = '\0'; // Null-terminate the string
    set_cursor_position(cursor_y, cursor_x);
}

#define printf(fmt, ...)                             \
    do                                               \
    {                                                \
        uintptr_t args[] = {__VA_ARGS__}; \
        printf(fmt, args);                           \
    } while (0)

#endif // _PRINTF_VGA_H_