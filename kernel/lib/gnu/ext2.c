#include "ext2.h"

#define FS_LBA_BASE 50

static uint32_t ext2_lba_base = FS_LBA_BASE;
static ext2_superblock_t superblock;
static uint32_t block_size = 512;
static uint32_t sectors_per_block = 1;
static uint32_t gdt_block0 = 0; // bloc où commence la GDT (groupe 0)



int ext2_init(uint32_t lba_base)
{
    ext2_lba_base = lba_base;

    // Lire 1024 o à l’offset 1024 (superbloc)
    uint8_t sbraw[1024];
    // 2 secteurs de 512 octets à partir de lba_base + 2
    if (read_sectors(ext2_lba_base + 2, sbraw, 2) != 0)
        return -1; // 2 secteurs = 1024o

    // Offsets EXT2 du superbloc (tous little-endian)
    // (références : inodes_count=0x00, blocks_count=0x04, first_data_block=0x14,
    //  log_block_size=0x18, magic=0x38, volume_name=0x78 (16 octets))
    uint16_t s_magic = rd16le(sbraw + 0x38);
    if (s_magic != 0xEF53)
        return -2;

    uint32_t s_inodes_count = rd32le(sbraw + 0x00);
    uint32_t s_blocks_count = rd32le(sbraw + 0x04);
    uint32_t s_first_data_blk = rd32le(sbraw + 0x14);
    uint32_t s_log_block_size = rd32le(sbraw + 0x18);
    uint32_t s_blocks_per_grp = rd32le(sbraw + 0x20);
    uint32_t s_inodes_per_grp = rd32le(sbraw + 0x28);

    // Taille de bloc: 1024 << log_block_size
    block_size = 1024u << s_log_block_size;
    sectors_per_block = block_size / 512u;

    // Sanity checks
    if (!(block_size == 1024 || block_size == 2048 || block_size == 4096))
        return -3;
    if (!(sectors_per_block == 2 || sectors_per_block == 4 || sectors_per_block == 8))
        return -4;

    // Sauvegarde dans ton superblock interne (si tu tiens à garder la struct)
    superblock.magic = s_magic;
    superblock.inodes_count = s_inodes_count;
    superblock.blocks_count = s_blocks_count;
    superblock.first_data_block = s_first_data_blk;
    superblock.log_block_size = s_log_block_size;
    superblock.blocks_per_group = s_blocks_per_grp;
    superblock.inodes_per_group = s_inodes_per_grp;

    // Volume name (16 octets non nul-terminés à 0x78)
    for (int i = 0; i < 16; ++i)
        superblock.volume_name[i] = sbraw[0x78 + i];

    // Déterminer le bloc de début de la GDT (group desc table, groupe 0)
    // • block_size == 1024 → superbloc sur bloc 1 et GDT sur bloc 2
    // • block_size >= 2048 → superbloc au milieu du bloc 0, GDT sur bloc 1
    gdt_block0 = (block_size == 1024) ? 2 : 1;

    return 0;
}

static uint32_t get_inode_table_block(uint32_t group)
{
    uint8_t buf[4096]; // assez grand pour un bloc
    uint32_t desc_size = sizeof(ext2_group_desc_t);
    uint32_t descs_per_block = block_size / desc_size;

    uint32_t block = gdt_block0 + (group / descs_per_block);
    if (read_block(block, buf) != 0)
        return 0;

    ext2_group_desc_t *arr = (ext2_group_desc_t *)buf;
    ext2_group_desc_t gd = arr[group % descs_per_block];
    return gd.inode_table;
}

static void read_inode(uint32_t ino, ext2_inode_t *out)
{
    uint32_t group = (ino - 1) / superblock.inodes_per_group;
    uint32_t index = (ino - 1) % superblock.inodes_per_group;

    uint32_t inode_table_block = get_inode_table_block(group); // <-- clé
    uint32_t offset = index * sizeof(ext2_inode_t);

    uint8_t buf[4096];
    uint32_t blk = inode_table_block + (offset / block_size);
    if (read_block(blk, buf) != 0)
        return;

    *out = *(ext2_inode_t *)(buf + (offset % block_size));
}

static int find_inode_in_dir(ext2_inode_t *dir, const char *name, uint32_t *out_inode)
{
    uint8_t buf[block_size];
    for (int i = 0; i < 12; i++)
    {
        if (dir->block[i] == 0)
            break;
        read_block(dir->block[i], buf);
        uint32_t offset = 0;
        while (offset < block_size)
        {
            ext2_dir_entry_t *entry = (ext2_dir_entry_t *)(buf + offset);
            if (entry->inode != 0 && entry->name_len > 0)
            {
                char entry_name[EXT2_NAME_MAX + 1] = {0};
                memcpy(entry_name, entry->name, entry->name_len);
                if (strcmp(entry_name, name) == 0)
                {
                    *out_inode = entry->inode;
                    return 0;
                }
            }
            offset += entry->rec_len;
        }
    }
    return -1;
}

static uint32_t find_in_dir(uint32_t dir_ino, const char *name)
{
    ext2_inode_t dir;
    read_inode(dir_ino, &dir);

    uint8_t blockbuf[4096];
    if (read_block(dir.block[0], blockbuf) != 0)
        return 0;

    uint32_t off = 0;
    while (off < block_size)
    {
        ext2_dirent_t *d = (ext2_dirent_t *)(blockbuf + off);
        if (d->rec_len == 0)
            break;

        // compare nom (name_len octets)
        if (d->name_len && d->inode)
        {
            if ((int)strlen(name) == d->name_len)
            {
                int eq = 1;
                for (int i = 0; i < d->name_len; i++)
                    if ((unsigned char)name[i] != (unsigned char)d->name[i])
                    {
                        eq = 0;
                        break;
                    }
                if (eq)
                    return d->inode;
            }
        }
        off += d->rec_len;
    }
    return 0;
}

static int resolve_path(const char *path, ext2_inode_t *result)
{
    ext2_inode_t current;
    read_inode(EXT2_ROOT_INODE, &current);

    char part[EXT2_NAME_MAX];
    while (*path == '/')
        path++; // skip leading slash

    while (*path)
    {
        int len = 0;
        while (path[len] && path[len] != '/')
        {
            part[len] = path[len];
            len++;
        }
        part[len] = 0;
        path += len;
        while (*path == '/')
            path++;

        uint32_t inode_num;
        if (find_inode_in_dir(&current, part, &inode_num) != 0)
            return -1;

        read_inode(inode_num, &current);
    }
    *result = current;
    return 0;
}

int ext2_load_file(const char *path, uint8_t *dest)
{
    ext2_inode_t file_inode;
    if (resolve_path(path, &file_inode) != 0)
        return -1;

    uint32_t size = file_inode.size;
    uint32_t remaining = size;
    uint32_t offset = 0;
    uint8_t buf[block_size];

    for (int i = 0; i < 12 && remaining > 0; i++)
    {
        if (file_inode.block[i] == 0)
            break;
        read_block(file_inode.block[i], buf);
        uint32_t to_copy = remaining < block_size ? remaining : block_size;
        memcpy(dest + offset, buf, to_copy);
        offset += to_copy;
        remaining -= to_copy;
    }

    return 0;
}

int ext2_read(ext2_file_t *file, void *buf, uint32_t size)
{
    if (!file || !buf || size == 0)
        return -1;

    uint32_t bytes_read = 0;
    uint32_t remaining = size;
    uint32_t offset = file->position;
    uint32_t file_size = file->size;
    uint8_t block_buf[block_size];

    // Ne pas lire au-delà de la fin du fichier
    if (offset >= file_size)
        return 0;
    if (offset + size > file_size)
        remaining = file_size - offset;

    // Lecture des blocs directs uniquement (simple)
    for (int i = 0; i < 12 && remaining > 0; i++)
    {
        if (file->inode.block[i] == 0)
            break;

        uint32_t block_start = i * block_size;
        uint32_t block_end = block_start + block_size;

        // Si le bloc ne contient pas la position courante, on saute
        if (offset >= block_end)
            continue;

        read_block(file->inode.block[i], block_buf);

        uint32_t in_block_offset = offset > block_start ? offset - block_start : 0;
        uint32_t to_copy = block_size - in_block_offset;
        if (to_copy > remaining)
            to_copy = remaining;

        memcpy((uint8_t *)buf + bytes_read, block_buf + in_block_offset, to_copy);

        bytes_read += to_copy;
        offset += to_copy;
        remaining -= to_copy;
    }

    file->position = offset;
    return bytes_read;
}

int ext2_close(ext2_file_t *file)
{
    // Rien à faire pour un système de fichiers simple
    (void)file;
    return 0;
}

int ext2_open(const char *dir_path, const char *filename, ext2_file_t *file)
{
    ext2_inode_t dir_inode;
    if (resolve_path(dir_path, &dir_inode) != 0)
        return -1;

    uint32_t file_inode_num;
    if (find_inode_in_dir(&dir_inode, filename, &file_inode_num) != 0)
        return -1;

    ext2_inode_t file_inode;
    read_inode(file_inode_num, &file_inode);

    file->inode = file_inode;
    file->position = 0;
    file->size = file_inode.size;
    file->block_index = 0;

    return 0;
}


// GETTERS

static ext2_superblock_t superblock;
static uint32_t block_size;
static uint32_t sectors_per_block;

uint32_t ext2_block_size(void) { return block_size; }
uint32_t ext2_sectors_per_block(void) { return sectors_per_block; }

uint32_t ext2_blocks_count(void) { return superblock.blocks_count; }
uint32_t ext2_inodes_count(void) { return superblock.inodes_count; }
uint32_t ext2_inodes_per_group(void) { return superblock.inodes_per_group; }
uint32_t ext2_blocks_per_group(void) { return superblock.blocks_per_group; }
uint32_t ext2_first_data_block(void) { return superblock.first_data_block; }
uint16_t ext2_magic(void) { return superblock.magic; }

void ext2_get_volume_name(char dest[16])
{
    // s_volume_name fait 16 octets, non nul-terminés
    // On remplit de 0 pour avoir une C-string sûre à l'affichage
    for (int i = 0; i < 16; ++i)
        dest[i] = 0;

    for (int i = 0; i < 16; ++i)
    {
        char c = (char)superblock.volume_name[i];
        if (c == 0)
            break;
        dest[i] = c;
    }
}

void ext2_get_superblock(ext2_superblock_t *out)
{
    if (!out)
        return;
    *out = superblock; // copie par valeur
}

int read_block(uint32_t blk, void *buf)
{
    // ⚠ nécessite que ext2_init() ait déjà fixé block_size & sectors_per_block
    uint32_t lba = ext2_lba_base + blk * sectors_per_block;
    return read_sectors(lba, buf, sectors_per_block);
}

// Wrapper exporté si tu veux l’utiliser depuis kernel.c
extern int ext2_read_block(uint32_t blk, void *buf)
{
    return read_block(blk, buf);
}


void ext2_dump_root(void)
{
    ext2_inode_t root;
    read_inode(3, &root);

    // on lit le premier bloc direct du répertoire
    uint32_t blk = root.block[0];
    uint8_t blockbuf[4096];
    if (read_block(blk, blockbuf) != 0)
        return;

    printf("Root dir @ block %u:\n", (unsigned)blk);

    uint32_t off = 0;
    while (off < block_size)
    {
        ext2_dirent_t *d = (ext2_dirent_t *)(blockbuf + off);
        if (d->rec_len == 0)
            break;

        char name[256];
        uint32_t n = (d->name_len < 255) ? d->name_len : 255;
        for (uint32_t i = 0; i < n; i++)
            name[i] = d->name[i];
        name[n] = '\0';

        printf("\t*-\tinode=%u rec=%u name_len=%u type=%u name=\"%s\"\n",
               (unsigned)d->inode, (unsigned)d->rec_len,
               (unsigned)d->name_len, (unsigned)d->file_type,
               (uintptr_t)name);

        off += d->rec_len; // ⚠ avancer de rec_len
        if (off % 4)
            off += 4 - (off % 4); // (souvent déjà aligné)
    }
}

void dump_block_text(uint32_t blk)
{
    uint8_t buf[EXT2_MAX_BLOCK_SIZE];

    if (ext2_read_block(blk, buf) != 0)
    {
        printf("ext2_read_block(%u) a echoue\n", (unsigned)blk);
        return;
    }

    // On limite l'affichage pour l'écran (ex: 256 octets)
    uint32_t n = 256;
    if (n > ext2_block_size())
        n = ext2_block_size();

    // terminer provisoirement pour pouvoir imprimer en %s
    if (n < sizeof(buf))
        buf[n] = 0;

    printf("Bloc %u (taille=%u), affichage texte (premiers %u octets):\n",
           (unsigned)blk, (unsigned)ext2_block_size(), (unsigned)n);
    printf("%s\n", (uintptr_t)buf);
}
