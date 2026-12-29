#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct {
    uint32_t count;
    unsigned char byte;
    size_t output_start;
} Run;

typedef struct {
    const Run *runs;
    size_t start;
    size_t end;
    unsigned char *output;
} Work;

static void *decompress_chunk(void *argument)
{
    Work *work = argument;

    for (size_t i = work->start; i < work->end; i++) {
        const Run *run = &work->runs[i];

        for (uint32_t j = 0; j < run->count; j++) {
            work->output[run->output_start + j] = run->byte;
        }
    }

    return NULL;
}

int main(int argc, char *argv[])
{
    /* Purkuun tarvitaan vähintään yksi pakattu tiedosto. */
    if (argc < 2) {
        fprintf(stderr, "punzip: file1 [file2 ...]\n");
        return 1;
    }

    Run *runs = NULL;
    size_t run_count = 0;
    size_t run_capacity = 0;
    size_t output_size = 0;

    /* Lue jokaisen tiedoston RLE-merkinnät yhteen järjestettyyn taulukkoon. */
    for (int file_index = 1; file_index < argc; file_index++) {
        FILE *input = fopen(argv[file_index], "rb");
        if (input == NULL) {
            fprintf(stderr, "punzip: cannot open file\n");
            free(runs);
            return 1;
        }

        for (;;) {
            uint32_t count;
            size_t read_count = fread(&count, sizeof(count), 1, input);

            if (read_count == 0) {
                if (ferror(input)) {
                    fprintf(stderr, "punzip: cannot read file\n");
                    fclose(input);
                    free(runs);
                    return 1;
                }
                break;
            }

            int byte = fgetc(input);
            if (byte == EOF || count == 0 ||
                count > SIZE_MAX - output_size) {
                fprintf(stderr, "punzip: invalid compressed file\n");
                fclose(input);
                free(runs);
                return 1;
            }

            if (run_count == run_capacity) {
                size_t new_capacity = run_capacity == 0 ? 16 : run_capacity * 2;
                Run *new_runs = realloc(runs, new_capacity * sizeof(*runs));
                if (new_runs == NULL) {
                    fprintf(stderr, "punzip: malloc failed\n");
                    fclose(input);
                    free(runs);
                    return 1;
                }
                runs = new_runs;
                run_capacity = new_capacity;
            }

            runs[run_count].count = count;
            runs[run_count].byte = (unsigned char)byte;
            runs[run_count].output_start = output_size;
            run_count++;
            output_size += count;
        }

        fclose(input);
    }

    if (run_count == 0) {
        free(runs);
        return 0;
    }

    unsigned char *output = malloc(output_size);
    if (output == NULL) {
        fprintf(stderr, "punzip: malloc failed\n");
        free(runs);
        return 1;
    }

    long cpu_count = sysconf(_SC_NPROCESSORS_ONLN);
    size_t thread_count = cpu_count > 0 ? (size_t)cpu_count : 1;
    if (thread_count > run_count) {
        thread_count = run_count;
    }

    pthread_t *threads = malloc(thread_count * sizeof(*threads));
    Work *work = calloc(thread_count, sizeof(*work));
    if (threads == NULL || work == NULL) {
        fprintf(stderr, "punzip: malloc failed\n");
        free(threads);
        free(work);
        free(output);
        free(runs);
        return 1;
    }

    size_t created = 0;

    /* Anna säikeille eri RLE-jaksot; ne kirjoittavat eri tulostekohtiin. */
    for (size_t i = 0; i < thread_count; i++) {
        work[i].runs = runs;
        work[i].start = run_count * i / thread_count;
        work[i].end = run_count * (i + 1) / thread_count;
        work[i].output = output;

        if (pthread_create(&threads[i], NULL, decompress_chunk, &work[i]) != 0) {
            fprintf(stderr, "punzip: cannot create thread\n");
            for (size_t j = 0; j < created; j++) {
                pthread_join(threads[j], NULL);
            }
            free(threads);
            free(work);
            free(output);
            free(runs);
            return 1;
        }

        created++;
    }

    int failed = 0;
    for (size_t i = 0; i < thread_count; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            failed = 1;
        }
    }

    /* Kirjoita vasta valmis tulos järjestyksessä standarditulosteeseen. */
    if (!failed && fwrite(output, 1, output_size, stdout) != output_size) {
        failed = 1;
    }

    free(threads);
    free(work);
    free(output);
    free(runs);

    if (failed) {
        fprintf(stderr, "punzip: processing failed\n");
        return 1;
    }

    return 0;
}

/*
 * Tehtävänannon ja RLE-muodon lähde:
 * https://github.com/remzi-arpacidusseau/ostep-projects
 * ChatGPT:tä käytettiin koodin luonnostelun ja testauksen tukena.
 */
