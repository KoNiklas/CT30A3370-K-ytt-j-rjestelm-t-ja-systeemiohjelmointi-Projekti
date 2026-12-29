#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

int main(int argc, char *argv[])
{
    /* Käytä oletuksena standardisyötettä ja standarditulostetta. */
    FILE *input = stdin;
    FILE *output = stdout;

    /* Ohjelma hyväksyy enintään syöte- ja tulostetiedoston nimen. */
    if (argc > 3) {
        fprintf(stderr, "usage: reverse <input> <output>\n");
        return 1;
    }

    /* Avaa annettu syötetiedosto; ilman nimeä luetaan standardisyötteestä. */
    if (argc >= 2) {
        input = fopen(argv[1], "r");
        if (input == NULL) {
            fprintf(stderr, "error: cannot open file '%s'\n", argv[1]);
            return 1;
        }
    }

    if (argc == 3) {
        struct stat input_info;
        struct stat output_info;

        /*
         * Tarkista tiedostojen laitetunnus ja inode, jotta sama tiedosto
         * havaitaan myös silloin, kun sitä kutsutaan eri polkunimillä.
         */
        if (fstat(fileno(input), &input_info) == 0 &&
            stat(argv[2], &output_info) == 0 &&
            input_info.st_dev == output_info.st_dev &&
            input_info.st_ino == output_info.st_ino) {
            fprintf(stderr, "Input and output file must differ\n");
            fclose(input);
            return 1;
        }

        /* Avaa tulostetiedosto vasta saman tiedoston tarkistuksen jälkeen. */
        output = fopen(argv[2], "w");
        if (output == NULL) {
            fprintf(stderr, "error: cannot open file '%s'\n", argv[2]);
            if (input != stdin) {
                fclose(input);
            }
            return 1;
        }
    }

    char **lines = NULL;
    size_t count = 0;
    size_t capacity = 0;

    char *line = NULL;
    size_t line_capacity = 0;
    ssize_t line_length;

    /*
     * Lue kokonaiset rivit getline-funktiolla ja kasvata tallennustilaa
     * tarpeen mukaan, joten rivin pituudelle ei ole kiinteää ylärajaa.
     */
    while ((line_length = getline(&line, &line_capacity, input)) != -1) {
        if (count == capacity) {
            size_t new_capacity = capacity == 0 ? 8 : capacity * 2;
            char **new_lines = realloc(lines, new_capacity * sizeof(*lines));

            if (new_lines == NULL) {
                fprintf(stderr, "malloc failed\n");
                free(line);
                for (size_t i = 0; i < count; i++) {
                    free(lines[i]);
                }
                free(lines);
                if (input != stdin) {
                    fclose(input);
                }
                if (output != stdout) {
                    fclose(output);
                }
                return 1;
            }

            lines = new_lines;
            capacity = new_capacity;
        }

        lines[count] = malloc((size_t)line_length + 1);
        if (lines[count] == NULL) {
            fprintf(stderr, "malloc failed\n");
            free(line);
            for (size_t i = 0; i < count; i++) {
                free(lines[i]);
            }
            free(lines);
            if (input != stdin) {
                fclose(input);
            }
            if (output != stdout) {
                fclose(output);
            }
            return 1;
        }

        /* Kopioi rivi talteen ennen kuin getline käyttää puskuria uudelleen. */
        memcpy(lines[count], line, (size_t)line_length + 1);
        count++;
    }

    free(line);

    /* Tulosta tallennetut rivit viimeisestä ensimmäiseen. */
    for (size_t i = count; i > 0; i--) {
        char *current_line = lines[i - 1];
        size_t length = strlen(current_line);

        fputs(current_line, output);

        /* Lisää rivinvaihto rivien väliin, jos tallennetussa rivissä sitä ei ole. */
        if (i > 1 && (length == 0 || current_line[length - 1] != '\n')) {
            fputc('\n', output);
        }

        free(current_line);
    }

    free(lines);

    /* Sulje vain tiedostot, jotka ohjelma itse avasi. */
    if (input != stdin) {
        fclose(input);
    }
    if (output != stdout) {
        fclose(output);
    }

    return 0;
}

/*
 * ChatGPT:tä käytettiin tämän ohjelman koodin luonnostelun
 * ja testausvirheiden selvittämisen tukena.
 */
