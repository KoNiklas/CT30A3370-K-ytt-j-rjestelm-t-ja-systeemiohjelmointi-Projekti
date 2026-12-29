#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
    /* Hakusana on ensimmäinen argumentti; tiedostoja voi olla useita. */
    if (argc < 2) {
        fprintf(stderr, "my-grep: searchterm [file ...]\n");
        return 1;
    }

    const char *search = argv[1];
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;

    /* Ilman tiedostonimiä luetaan käyttäjän syötettä standardisyötteestä. */
    if (argc == 2) {
        while ((length = getline(&line, &capacity, stdin)) != -1) {
            (void)length;
            if (strstr(line, search) != NULL) {
                fputs(line, stdout);
            }
        }
        free(line);
        return 0;
    }

    /* Käy kaikki tiedostot läpi järjestyksessä ja tulosta osuvat rivit. */
    for (int i = 2; i < argc; i++) {
        FILE *input = fopen(argv[i], "r");
        if (input == NULL) {
            fprintf(stderr, "my-grep: cannot open file\n");
            free(line);
            return 1;
        }

        while ((length = getline(&line, &capacity, input)) != -1) {
            (void)length;
            if (strstr(line, search) != NULL) {
                fputs(line, stdout);
            }
        }

        fclose(input);
    }

    free(line);
    return 0;
}

/*
 * ChatGPT:tä käytettiin tämän ohjelman koodin luonnostelun
 * ja testausvirheiden selvittämisen tukena.
 */
