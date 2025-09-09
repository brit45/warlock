#ifndef _IO_H_
#define _IO_H_

#include "stdint.h"

// Port I/O functions for x86-64 architecture

// Write a byte to port
static inline void outb(uint16_t port, uint8_t value) {
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

// Read a byte from port
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void insw(uint16_t port, void *addr, int count)
{
    asm volatile (
        "rep insw"
        : "+D"(addr), "+c"(count)
        : "d"(port)
        : "memory"
    );
}

// Write a word (2 bytes) to port
static inline void outw(uint16_t port, uint16_t value) {
    asm volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

// Read a word (2 bytes) from port
static inline uint16_t inw(uint16_t port) {
    uint16_t value;
    asm volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

// Write a long (4 bytes) to port
static inline void outl(uint16_t port, uint32_t value) {
    asm volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

// Read a long (4 bytes) from port
static inline uint32_t inl(uint16_t port) {
    uint32_t value;
    asm volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

// I/O wait for slow devices
static inline void io_wait(void) {
    outb(0x80, 0);
}

static inline void shutdown()
{
    outw(0x604, 0x2000); // QEMU/Bochs: ACPI shutdown port
}

static void reboot()
{
    // Méthode classique x86 : clavier contrôleur
    outb(0x64, 0xFE);
    // Boucle infinie au cas où le reboot échoue
    for (;;)
    {
        asm volatile("hlt");
    }
}

// === ATA PIO (canal primaire) ===

// Ports de base
#define ATA_PRIMARY_IO 0x1F0
#define ATA_PRIMARY_CTRL 0x3F6 // ALTSTATUS/nIEN

// Registres (offsets depuis ATA_PRIMARY_IO)
#define ATA_REG_DATA 0x00
#define ATA_REG_SECCNT 0x02
#define ATA_REG_LBA0 0x03
#define ATA_REG_LBA1 0x04
#define ATA_REG_LBA2 0x05
#define ATA_REG_HDDEVSEL 0x06
#define ATA_REG_CMD 0x07
#define ATA_REG_STATUS 0x07

// Bits STATUS
#define ATA_SR_ERR 0x01
#define ATA_SR_DRQ 0x08
#define ATA_SR_DF 0x20
#define ATA_SR_DRDY 0x40
#define ATA_SR_BSY 0x80

// Commandes
#define ATA_CMD_READ_SECTORS 0x20

// I/O port primitives (tu as déjà outb/inb/insw; sinon décommente)
/*
static inline void outb(uint16_t port, uint8_t value){ asm volatile("outb %0,%1"::"a"(value),"Nd"(port)); }
static inline uint8_t inb(uint16_t port){ uint8_t v; asm volatile("inb %1,%0":"=a"(v):"Nd"(port)); return v; }
static inline uint16_t inw(uint16_t port){ uint16_t v; asm volatile("inw %1,%0":"=a"(v):"Nd"(port)); return v; }
static inline void insw(uint16_t port, void *dst, uint32_t count){
    asm volatile("rep insw":"+D"(dst),"+c"(count):"d"(port):"memory");
}
*/

// ~400 ns via 4 lectures ALTSTATUS
static inline void ata_wait_400ns(void)
{
    (void)inb(ATA_PRIMARY_CTRL);
    (void)inb(ATA_PRIMARY_CTRL);
    (void)inb(ATA_PRIMARY_CTRL);
    (void)inb(ATA_PRIMARY_CTRL);
}

// Attendre fin de BSY et présence DRQ, surveiller erreurs
static int ata_poll_drq(void)
{
    while (1)
    {
        uint8_t st = inb(ATA_PRIMARY_IO + ATA_REG_STATUS);
        if (st & ATA_SR_ERR)
            return -1; // erreur
        if (st & ATA_SR_DF)
            return -2; // device fault
        if (!(st & ATA_SR_BSY) && (st & ATA_SR_DRQ))
            return 0;
    }
}

// Lecture d’un secteur 512 o en PIO LBA28
static int read_sector(uint32_t lba, uint8_t *buf)
{
    if (!buf)
        return -3;

    // nIEN=1 (désactiver IRQ côté contrôleur; optionnel si tu gères les IRQ)
    outb(ATA_PRIMARY_CTRL, 0x02);

    // HDDEVSEL : 0xE0 = maître + LBA, bits (lba 24..27) dans 0..3
    outb(ATA_PRIMARY_IO + ATA_REG_HDDEVSEL, (uint8_t)(0xE0 | ((lba >> 24) & 0x0F)));
    ata_wait_400ns();

    // 1 secteur
    outb(ATA_PRIMARY_IO + ATA_REG_SECCNT, 1);

    // LBA0..2 = bits 0..23
    outb(ATA_PRIMARY_IO + ATA_REG_LBA0, (uint8_t)(lba & 0xFF));
    outb(ATA_PRIMARY_IO + ATA_REG_LBA1, (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_PRIMARY_IO + ATA_REG_LBA2, (uint8_t)((lba >> 16) & 0xFF));

    // Lancer la commande
    outb(ATA_PRIMARY_IO + ATA_REG_CMD, ATA_CMD_READ_SECTORS);
    ata_wait_400ns();

    // Polling BSY->0 puis DRQ=1
    if (ata_poll_drq() != 0)
        return -4;

    // Lire 512 o = 256 mots de 16 bits
    // Si tu as insw() :
    insw(ATA_PRIMARY_IO + ATA_REG_DATA, buf, 256);

    // Sinon, fallback en inw + boucle (pas besoin d’insw) :
    // {
    //     uint16_t *w = (uint16_t*)buf;
    //     for (int i = 0; i < 256; ++i) w[i] = inw(ATA_PRIMARY_IO + ATA_REG_DATA);
    // }

    ata_wait_400ns();
    return 0;
}

static int read_sectors(uint32_t lba, void *buf, uint32_t n)
{
    uint8_t *p = (uint8_t *)buf;
    for (uint32_t i = 0; i < n; ++i)
    {
        if (read_sector(lba + i, p + i * 512) != 0)
            return -1;
    }
    return 0;
}

static uint32_t uatoi(const char *s)
{
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9')
    {
        v = v * 10u + (uint32_t)(*s - '0');
        s++;
    }
    return v;
}

#endif // _IO_H_
