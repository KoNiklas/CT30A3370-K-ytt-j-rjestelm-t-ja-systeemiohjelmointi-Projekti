#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    /* Pakkaamiseen vaaditaan vähintään yksi syötetiedosto. */
    if (argc < 2) {
        fprintf(stderr, "my-zip: file1 [file2 ...]\n");
        return 1;
    }

    int current = -1;
    uint32_t run_length = 0;

    /* Yksi RLE-merkintä on 4 tavun lukumäärä ja yksi merkki. */
    for (int file_index = 1; file_index < argc; file_index++) {
        FILE *input = fopen(argv[file_index], "rb");
        if (input == NULL) {
            fprintf(stderr, "my-zip: cannot open file\n");
            return 1;
        }

        int byte;
        while ((byte = fgetc(input)) != EOF) {
            if (current == -1) {
                current = byte;
                run_length = 1;
            } else if (byte == current && run_length < UINT32_MAX) {
                run_length++;
            } else {
                if (fwrite(&run_length, sizeof(run_length), 1, stdout) != 1 ||
                    fputc(current, stdout) == EOF) {
                    fclose(input);
                    return 1;
                }
                current = byte;
                run_length = 1;
            }
        }

        if (ferror(input)) {
            fprintf(stderr, "my-zip: cannot read file\n");
            fclose(input);
            return 1;
        }

        fclose(input);
    }

    /* Kirjoita viimeinen merkkiyhtenäinen jakso tiedostojen jälkeen. */
    if (current != -1) {
        if (fwrite(&run_length, sizeof(run_length), 1, stdout) != 1 ||
            fputc(current, stdout) == EOF) {
            return 1;
        }
    }

    return 0;
}

/*
 * Tehtävänannon ja RLE-muodon lähde:
 * https://github.com/remzi-arpacidusseau/ostep-projects
 * ChatGPT:tä käytettiin koodin luonnostelun ja testauksen tukena.
 */
