/* rttest.c - tests the Beeb runtime: printf, malloc, files, cursor, keyboard */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "beeb_os.h"

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);   /* no buffering, so VDU codes and text stay in order */

    vdu(22); vdu(3);                    /* MODE 3: 80 x 25 text */

    printf("Native ARM runtime test\n\n");
    printf("1. printf:  %d x %d = %d  %s\n", 6, 7, 6 * 7, "OK");

    size_t size = 4 * 1024 * 1024;
    unsigned char *p = malloc(size);
    if (!p) {
        printf("2. malloc:  FAILED\n");
    } else {
        memset(p, 0xA5, size);
        int ok = (p[0] == 0xA5 && p[size - 1] == 0xA5);
        printf("2. malloc:  4MB at %p  %s\n", (void *)p, ok ? "OK" : "BAD");
        free(p);
    }

    FILE *f = fopen("RTTFILE", "w");
    if (!f) {
        printf("3. file:    could not create RTTFILE\n");
    } else {
        fprintf(f, "Rogue lives! %d\n", 1980);
        fclose(f);
        char line[64] = {0};
        f = fopen("RTTFILE", "r");
        if (!f) {
            printf("3. file:    could not reopen RTTFILE\n");
        } else {
            if (fgets(line, sizeof line, f))
                printf("3. file:    read back \"%.*s\"  OK\n", (int)strcspn(line, "\n"), line);
            else
                printf("3. file:    read back FAILED\n");
            fclose(f);
        }
    }

    tab(25, 12); printf("+-----------------------------+");
    tab(25, 13); printf("|  4. cursor positioning OK   |");
    tab(25, 14); printf("+-----------------------------+");

    tab(0, 20);
    printf("5. Press any key... ");
    int k = os_readc();
    printf("you pressed code %d  OK\n\nAll done.\n", k);
    return 0;
}
