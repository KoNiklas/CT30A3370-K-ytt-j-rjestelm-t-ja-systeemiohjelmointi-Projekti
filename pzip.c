#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct {
    uint32_t count;
    unsigned char byte;
} Run;

typedef struct {
    const unsigned char *data;
    size_t start;
    size_t end;
    Run *runs;
    size_t run_count;
} Work;

static void *compress_chunk(void *argument)
{
    Work *work = argument;
    size_t capacity = 0;

    for (size_t i = work->start; i < work->end; i++) {
        unsigned char byte = work->data[i];

        if (work->run_count > 0 &&
            work->runs[work->run_count - 1].byte == byte &&
            work->runs[work->run_count - 1].count < UINT32_MAX) {
            work->runs[work->run_count - 1].count++;
            continue;
        }

        if (work->run_count == capacity) {
            size_t new_capacity = capacity == 0 ? 16 : capacity * 2;
            Run *new_runs = realloc(work->runs,
                                    new_capacity * sizeof(*work->runs));
            if (new_runs == NULL) {
                return (void *)1;
            }
            work->runs = new_runs;
            capacity = new_capacity;
        }

        work->runs[work->run_count].count = 1;
        work->runs[work->run_count].byte = byte;
        work->run_count++;
    }

    return NULL;
}

static int append_input(unsigned char **data, size_t *length,
                        size_t *capacity, FILE *input)
{
    unsigned char buffer[8192];
    size_t amount;

    while ((amount = fread(buffer, 1, sizeof(buffer), input)) > 0) {
        if (amount > SIZE_MAX - *length) {
            return 1;
        }

        size_t needed = *length + amount;
        if (needed > *capacity) {
            size_t new_capacity = *capacity == 0 ? 8192 : *capacity;
            while (new_capacity < needed) {
                if (new_capacity > SIZE_MAX / 2) {
                    new_capacity = needed;
                    break;
                }
                new_capacity *= 2;
            }

            unsigned char *new_data = realloc(*data, new_capacity);
            if (new_data == NULL) {
                return 1;
            }
            *data = new_data;
            *capacity = new_capacity;
        }

        for (size_t i = 0; i < amount; i++) {
            (*data)[*length + i] = buffer[i];
        }
        *length += amount;
    }

    return ferror(input) ? 1 : 0;
}

static int write_run(uint32_t count, unsigned char byte)
{
    return fwrite(&count, sizeof(count), 1, stdout) == 1 &&
           fputc(byte, stdout) != EOF ? 0 : 1;
}

int main(int argc, char *argv[])
{
    /* Pzip tarvitsee vähintään yhden syötetiedoston. */
    if (argc < 2) {
        fprintf(stderr, "pzip: file1 [file2 ...]\n");
        return 1;
    }

    unsigned char *data = NULL;
    size_t length = 0;
    size_t data_capacity = 0;

    /* Lue tiedostot peräkkäin yhdeksi virraksi, kuten zip-muoto edellyttää. */
    for (int i = 1; i < argc; i++) {
        FILE *input = fopen(argv[i], "rb");
        if (input == NULL) {
            fprintf(stderr, "pzip: cannot open file\n");
            free(data);
            return 1;
        }

        if (append_input(&data, &length, &data_capacity, input) != 0) {
            fprintf(stderr, "pzip: cannot read or allocate memory\n");
            fclose(input);
            free(data);
            return 1;
        }

        fclose(input);
    }

    if (length == 0) {
        free(data);
        return 0;
    }

    long cpu_count = sysconf(_SC_NPROCESSORS_ONLN);
    size_t thread_count = cpu_count > 0 ? (size_t)cpu_count : 1;
    if (thread_count > length) {
        thread_count = length;
    }

    pthread_t *threads = malloc(thread_count * sizeof(*threads));
    Work *work = calloc(thread_count, sizeof(*work));
    if (threads == NULL || work == NULL) {
        fprintf(stderr, "pzip: malloc failed\n");
        free(threads);
        free(work);
        free(data);
        return 1;
    }

    size_t created = 0;

    /* Anna säikeille tasakokoiset, vierekkäiset osat syötteestä. */
    for (size_t i = 0; i < thread_count; i++) {
        work[i].data = data;
        work[i].start = length * i / thread_count;
        work[i].end = length * (i + 1) / thread_count;

        if (pthread_create(&threads[i], NULL, compress_chunk, &work[i]) != 0) {
            fprintf(stderr, "pzip: cannot create thread\n");
            for (size_t j = 0; j < created; j++) {
                pthread_join(threads[j], NULL);
            }
            for (size_t j = 0; j < thread_count; j++) {
                free(work[j].runs);
            }
            free(threads);
            free(work);
            free(data);
            return 1;
        }
        created++;
    }

    int failed = 0;
    for (size_t i = 0; i < thread_count; i++) {
        void *result;
        if (pthread_join(threads[i], &result) != 0 || result != NULL) {
            failed = 1;
        }
    }

    if (failed) {
        fprintf(stderr, "pzip: compression thread failed\n");
        for (size_t i = 0; i < thread_count; i++) {
            free(work[i].runs);
        }
        free(threads);
        free(work);
        free(data);
        return 1;
    }

    /*
     * Yhdistä säikeiden tulokset järjestyksessä ja niputa sama merkki
     * yhteen myös säikeiden välisten rajojen yli.
     */
    int have_pending = 0;
    unsigned char pending_byte = 0;
    uint32_t pending_count = 0;
    int output_failed = 0;

    for (size_t i = 0; i < thread_count && !output_failed; i++) {
        for (size_t j = 0; j < work[i].run_count; j++) {
            Run run = work[i].runs[j];

            if (have_pending && pending_byte == run.byte &&
                UINT32_MAX - pending_count >= run.count) {
                pending_count += run.count;
            } else {
                if (have_pending && write_run(pending_count, pending_byte) != 0) {
                    output_failed = 1;
                    break;
                }
                pending_byte = run.byte;
                pending_count = run.count;
                have_pending = 1;
            }
        }
    }

    if (!output_failed && have_pending &&
        write_run(pending_count, pending_byte) != 0) {
        output_failed = 1;
    }

    for (size_t i = 0; i < thread_count; i++) {
        free(work[i].runs);
    }
    free(threads);
    free(work);
    free(data);

    if (output_failed) {
        fprintf(stderr, "pzip: cannot write output\n");
        return 1;
    }

    return 0;
}

/*
 * Tehtävänannon ja RLE-muodon lähde:
 * https://github.com/remzi-arpacidusseau/ostep-projects
 * ChatGPT:tä käytettiin koodin luonnostelun ja testauksen tukena.
 */
