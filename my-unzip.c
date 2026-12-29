#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    /* Purkamiseen vaaditaan vähintään yksi pakattu tiedosto. */
    if (argc < 2) {
        fprintf(stderr, "my-unzip: file1 [file2 ...]\n");
        return 1;
    }

    /* Käsittele jokainen pakattu tiedosto annetussa järjestyksessä. */
    for (int file_index = 1; file_index < argc; file_index++) {
        FILE *input = fopen(argv[file_index], "rb");
        if (input == NULL) {
            fprintf(stderr, "my-unzip: cannot open file\n");
            return 1;
        }

        uint32_t run_length;
        size_t count;

        /* Jokainen merkintä sisältää 4 tavun lukumäärän ja yhden merkin. */
        while ((count = fread(&run_length, sizeof(run_length), 1, input)) == 1) {
            int byte = fgetc(input);
            if (byte == EOF) {
                fprintf(stderr, "my-unzip: invalid compressed file\n");
                fclose(input);
                return 1;
            }

            /* Tulosta merkki tallennetun lukumäärän verran. */
            for (uint32_t i = 0; i < run_length; i++) {
                if (fputc(byte, stdout) == EOF) {
                    fclose(input);
                    return 1;
                }
            }
        }

        if (ferror(input)) {
            fprintf(stderr, "my-unzip: cannot read file\n");
            fclose(input);
            return 1;
        }

        fclose(input);
    }

    return 0;
}

/*
 * Tehtävänannon ja RLE-muodon lähde:
 * https://github.com/remzi-arpacidusseau/ostep-projects
 * ChatGPT:tä käytettiin koodin luonnostelun ja testauksen tukena.
 */
