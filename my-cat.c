#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    char buffer[4096];

    /* Käy komentorivillä annetut tiedostot läpi niiden annetussa järjestyksessä. */
    for (int i = 1; i < argc; i++) {
        FILE *input = fopen(argv[i], "r");

        /* Jos tiedoston avaaminen epäonnistuu, ilmoita virhe ja lopeta. */
        if (input == NULL) {
            fprintf(stderr, "my-cat: cannot open file\n");
            return 1;
        }

        /* Tulosta tiedoston sisältö sellaisenaan, rivi kerrallaan. */
        while (fgets(buffer, sizeof(buffer), input) != NULL) {
            fputs(buffer, stdout);
        }

        fclose(input);
    }

    /* Kun tiedostonimiä ei annettu, silmukka ei käynnisty ja ohjelma onnistuu. */
    return 0;
}

/*
 * ChatGPT:tä käytettiin tämän ohjelman koodin luonnostelun
 * ja testausvirheiden selvittämisen tukena.
 */
