#ifndef EXT2_H
#define EXT2_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"
#include "io.h"
#include "string.h"
#include "printf.h"

#define EXT2_SUPERBLOCK_OFFSET 1024
#define EXT2_SUPERBLOCK_MAGIC 0xEF53 // Correction du magic
#define EXT2_ROOT_INODE 2
#define EXT2_NAME_MAX 255
#define EXT2_SECTOR_SIZE 512
#define EXT2_MAX_BLOCK_SIZE 4096

    int read_block(uint32_t block_num, void *buf);

    typedef struct __attribute__((packed))
    {
        uint32_t inodes_count;          // Total number of inodes
        uint32_t blocks_count;          // Total number of blocks
        uint32_t reserved_blocks_count; // Number of reserved blocks
        uint32_t free_blocks_count;     // Number of free blocks
        uint32_t free_inodes_count;     // Number of free inodes
        uint32_t first_data_block;      // First data block
        uint32_t log_block_size;        // Block size = 1024 << log_block_size
        int32_t log_frag_size;         // Fragment size
        uint32_t blocks_per_group;      // Number of blocks per group
        uint32_t frags_per_group;       // Number of fragments per group
        uint32_t inodes_per_group;      // Number of inodes per group
        uint32_t mtime;                 // Last mount time (UNIX timestamp)
        uint32_t wtime;                 // Last write time (UNIX timestamp)
        uint16_t mnt_count;           // Number of mounts since last check
        int16_t max_mnt_count;       // Max mounts before check
        uint16_t magic;                 // Magic signature (0xEF53)
        uint16_t state;                 // File system state
        uint16_t errors;                // Behaviour when detecting errors
        uint16_t minor_rev_level;       // Minor revision level
        uint32_t lastcheck;             // Time of last check
        uint32_t checkinterval;         // Max time between checks
        uint32_t creator_os;            // OS
        uint32_t rev_level;             // Revision level
        uint16_t def_resuid;            // Default uid for reserved blocks
        uint16_t def_resgid;            // Default gid for reserved blocks

        // EXT2_DYNAMIC_REV superblock fields (if revision >= 1)
        uint32_t first_ino;         // First non-reserved inode
        uint16_t inode_size;        // Size of inode structure
        uint16_t block_group_nr;    // Block group number of this superblock
        uint32_t feature_compat;    // Compatible feature set
        uint32_t feature_incompat;  // Incompatible feature set
        uint32_t feature_ro_compat; // Readonly-compatible feature set
        uint8_t uuid[16];           // 128-bit uuid for volume
        uint8_t volume_name[16];    // Volume name
        char last_mounted[64];      // Directory where last mounted
        uint32_t algo_bitmap;       // For compression

        // Reserved space for future expansion
        uint8_t prealloc_blocks;
        uint8_t prealloc_dir_blocks;
        uint16_t padding1;
        uint8_t journal_uuid[16];
        uint32_t journal_inum;
        uint32_t journal_dev;
        uint32_t last_orphan;
        uint32_t hash_seed[4];
        uint8_t def_hash_version;
        uint8_t padding2[3];
        uint32_t default_mount_options;
        uint32_t first_meta_bg;
        uint8_t unused[760];
        uint8_t pad_to_0x78[0x78 - 0x54];

    } ext2_superblock_t;

    typedef struct __attribute__((packed))
    {
        uint32_t block_bitmap;
        uint32_t inode_bitmap;
        uint32_t inode_table; // <-- ce champ nous intéresse
        uint16_t free_blocks_count;
        uint16_t free_inodes_count;
        uint16_t used_dirs_count;
        uint16_t pad;
        uint8_t reserved[12];
    } ext2_group_desc_t;

    typedef struct __attribute__((packed))
    {
        uint16_t mode;        // Type de fichier et permissions
        uint16_t uid;         // Identifiant utilisateur propriétaire
        uint32_t size;        // Taille du fichier en octets
        uint32_t atime;       // Heure du dernier accès
        uint32_t ctime;       // Heure de création
        uint32_t mtime;       // Heure de dernière modification
        uint32_t dtime;       // Heure de suppression
        uint16_t gid;         // Identifiant groupe propriétaire
        uint16_t links_count; // Nombre de liens vers cet inode
        uint32_t blocks;      // Nombre de blocs alloués
        uint32_t flags;       // Drapeaux
        uint32_t osd1;        // OS dépendant
        uint32_t block[15];   // Pointeurs vers les blocs de données
        uint32_t generation;  // Numéro de génération du fichier
        uint32_t file_acl;    // ACL du fichier (si utilisé)
        uint32_t dir_acl;     // ACL du répertoire (si utilisé)
        uint32_t faddr;       // Adresse du fragment (si utilisé)
        uint8_t osd2[12];     // OS dépendant
    } ext2_inode_t;

    typedef struct __attribute__((packed))
    {
        uint32_t inode;           // Numéro d'inode
        uint16_t rec_len;         // Taille totale de cette entrée
        uint8_t name_len;         // Taille du nom de fichier
        uint8_t file_type;        // Type de fichier (EXT2_FT_*)
        char name[EXT2_NAME_MAX]; // Nom du fichier (non null-terminated)
    } ext2_dir_entry_t;

    typedef struct
    {
        ext2_inode_t inode;               // Inode du fichier
        uint32_t position;                // Position courante dans le fichier (en octets)
        uint32_t size;                    // Taille du fichier (copie du champ inode.size)
        uint32_t block_index;             // Index du bloc courant dans block[]
        uint32_t block_offset;            // Offset dans le bloc courant
        uint8_t buffer[EXT2_MAX_BLOCK_SIZE]; // Buffer de lecture pour le bloc courant
        uint32_t buffer_size;             // Taille de données valides dans le buffer
        int eof;                          // Indicateur de fin de fichier
        // Ajoute d'autres champs si besoin (flags, erreur, etc.)
    } ext2_file_t;

    typedef struct __attribute__((packed))
    {
        uint32_t inode;
        uint16_t rec_len;
        uint8_t name_len;
        uint8_t file_type; // ext2 rev>=1
        char name[];       // name_len octets, pas nul-terminés
    } ext2_dirent_t;

    static const char *type_to_str(uint8_t t)
    {
        switch (t)
        {
        case 1:
            return "FIFO";
        case 2:
            return "CHAR";
        case 3:
            return "DIR";
        case 4:
            return "BLOCK";
        case 5:
            return "REG";
        case 6:
            return "LINK";
        case 7:
            return "SOCK";
        default:
            return "UNK";
        }
    }

    // Initialisation
    int ext2_init(uint32_t partition_lba);

    // Fichier
    int ext2_load_file(const char *path, uint8_t *dest);
    int ext2_open(const char *dir_path, const char *filename, ext2_file_t *file);
    int ext2_read(ext2_file_t *file, void *buf, uint32_t size);
    int ext2_close(ext2_file_t *file);

    static inline uint16_t rd16le(const uint8_t *p)
    {
        return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    }
    static inline uint32_t rd32le(const uint8_t *p)
    {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }

    // GETTERS

    // -- getters simples (pas de stdlib nécessaire)
    uint32_t ext2_block_size(void);
    uint32_t ext2_sectors_per_block(void);
    uint32_t ext2_blocks_count(void);
    uint32_t ext2_inodes_count(void);
    uint32_t ext2_inodes_per_group(void);
    uint32_t ext2_blocks_per_group(void);
    uint32_t ext2_first_data_block(void);
    uint16_t ext2_magic(void);

    // Copie la chaîne du volume name (16 octets, non nul-terminée dans le superbloc).
    // Remplit dest avec '\0' et copie jusqu’à 16 octets.
    void ext2_get_volume_name(char dest[16]);

    // Variante: récupérer une copie *brute* du superbloc si tu en as besoin
    // (structure que tu as déjà dans ext2.h, p.ex. ext2_superblock_t).
    void ext2_get_superblock(ext2_superblock_t *out);

    int ext2_read_block(uint32_t blk, void *buf);

    void dump_block_text(uint32_t blk);

    void ext2_dump_root(void);

#ifdef __cplusplus
}
#endif

#endif // EXT2_H_
