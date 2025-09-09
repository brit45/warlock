/*
 * Some very basic kernel code in C.
 */

#include "lib/gnu/stdint.h"
#include "lib/gnu/printf.h"
#include "lib/gnu/ext2.h"
#include "lib/gnu/string.h"

#define KERNEL_SECTORS 49
#define FS_LBA_BASE (1 + KERNEL_SECTORS) // 1 secteur boot + kernel

void CMD_Help_man();
void CMD_Clear();
void CMD_Mount_Disk();
void CMD_Reboot();

// Variable globale pour signaler que le FS est monté
int ext2_mounted = 0;

void main()
{

    ResetScreen();

    printf("Chargement du systeme...\n");
    printf("Demarrage de l'OS...\n");
    printf("\n\n\n");
    printf("WIZARD 2025-...\t\t\tInteractive system.");

    printf("\n\n\n");
    io_wait();

    bool is_running = true;

    while (is_running)
    {

        printf("Invoke >>> ");

        char buffer[255];
        input_text(buffer, sizeof(buffer));

        if (strcmp(buffer, "poweroff") == 0 || strcmp(buffer, "exit") == 0)
        {

            is_running = false;

            shutdown();
        }
        else if (strcmp(buffer, "reboot") == 0)
        {
            is_running = false;
            CMD_Reboot();
        }
        else if (strcmp(buffer, "help") == 0)
        {

            CMD_Help_man();
        }
        else if (strcmp(buffer, "clear") == 0)
        {

            CMD_Clear();
        }
        else if (strcmp(buffer, "mount") == 0)
        {

            CMD_Mount_Disk();
        }

        else if (buffer[0] == 'b' && buffer[1] == 'l' && buffer[2] == 'k' && buffer[3] == ' ')
        {
            uint32_t blk = uatoi(buffer + 4);
            dump_block_text(blk);
        }
        else
        {

            printf("ERREUR!!! '%s' Commandes inconnue, Voir 'help' pour plus d'informations.\n", buffer);
        }
    }
}

void CMD_Help_man()
{

    printf("\t\t \033[4m +--------------------------------------------------------------+ \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m |                            \033[1mHELP\033[0;4m                              | \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m +--------------------------------------------------------------+ \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m |      Commandes     |             Informations                | \033[0m \n");
    printf("\t\t \033[4m |______________________________________________________________| \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m |  help              :           Affiche l'aide de commande.   | \033[0m \n");
    printf("\t\t \033[4m |  poweroff | exit   :           Ferme le systeme.             | \033[0m \n");
    printf("\t\t \033[4m |  reboot            :           Redemarre le systeme.         | \033[0m \n");
    printf("\t\t \033[4m |  clear             :           Efface l'interface.           | \033[0m \n");
    printf("\t\t \033[4m |  mount             :           Monte le Systeme FS.          | \033[0m \n");
    printf("\t\t \033[4m |  blk (.arg( int )) :           Modifie et charge le block.   | \033[0m \n");
    printf("\t\t \033[4m |                                                              | \033[0m \n");
    printf("\t\t \033[4m +--------------------------------------------------------------+ \033[0m \n\n");

}

void CMD_Clear()
{

    ResetScreen();
}

void CMD_Reboot() {

    reboot();
}

void CMD_Mount_Disk(void)
{

    printf("Montage du disque EXT2...");
    if (ext2_init(FS_LBA_BASE) == 0)
    {
        printf("\t\t\t[\33[32;1m SUCCESS \33[0m]\n");
        ext2_mounted = 1;

        // --- Affichage des infos superbloc ---
        char vol[16];
        ext2_get_volume_name(vol);

        printf("\nEXT2: magic=%x  block_size=%u  sectors/block=%u\n",
               (unsigned)ext2_magic(),
               (unsigned)ext2_block_size(),
               (unsigned)ext2_sectors_per_block());

        printf("      inodes=%u  blocks=%u  inodes_per_group=%u  blocks_per_group=%u\n",
               (unsigned)ext2_inodes_count(),
               (unsigned)ext2_blocks_count(),
               (unsigned)ext2_inodes_per_group(),
               (unsigned)ext2_blocks_per_group());

        printf("      first_data_block=%u  volume=\"%s\"\n",
               (unsigned)ext2_first_data_block(), &vol);

        printf("\nListe des fichiers dans la racine du FS :\n");


        // --- Lecture de /info.txt ---
        ext2_file_t file;

        printf("Block index : %u\n", file.block_index);

        char base_file[9] = "info.txt";


        if(ext2_open("/", base_file, &file))
        {

            printf("Lecture de %s :\n", base_file);

            // Petit buffer statique (pas de malloc en bare-metal)
            char buf[4096];
            uint total = 0;

            for (;;)
            {
                int n = ext2_read(&file, buf, sizeof(buf) - 1);
                if (n <= 0)
                    break;
                buf[n] = '\0'; // sécurise l’affichage
                printf("%s", buf);
                total += (unsigned)n;
            }

            printf("files info size     : \t %u\n", file.size);
            printf("files info position : \t %u\n", file.position);
            printf("files info index    : \t %u\n", file.block_index);
            printf("files info EOF      : \t %u\n", file.eof);

           
            ext2_close(&file);
            printf("\n[%u octets lus]\n", total);
        }
        else
        {
            printf("\33[31mImpossible d ouvrir /info.txt\33[0m\n");
            printf("files info size     : \t %u\n", file.size);
            printf("files info position : \t %u\n", file.position);
            printf("files info index    : \t %u\n", file.block_index);
            printf("files info EOF      : \t %u\n", file.eof);
            ext2_dump_root();
        }
    }
    else
    {
        printf("\t\t\t[\33[31;1;4m FAIL \33[0m]\n");
        ext2_mounted = 0;
    }
}

void _start()
{

    main();
}
