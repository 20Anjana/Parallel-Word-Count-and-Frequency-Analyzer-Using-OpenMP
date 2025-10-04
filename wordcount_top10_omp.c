// wordcount_top10_omp.c
// Compile: gcc -O2 -fopenmp wordcount_top10_omp.c -o wordcount_top10_omp
// Run: ./wordcount_top10_omp input.txt

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <omp.h>

#define TABLE_SIZE 100003

typedef struct Node {
    char *word;
    int count;
    struct Node *next;
} Node;

Node *table[TABLE_SIZE];

unsigned int hash(const char *s) {
    unsigned int h = 0;
    while (*s) h = h * 31 + *s++;
    return h % TABLE_SIZE;
}

void insert_word(const char *word) {
    unsigned int h = hash(word);
    Node *node = table[h];
    while (node) {
        if (strcmp(node->word, word) == 0) {
            node->count++;
            return;
        }
        node = node->next;
    }
    node = (Node *)malloc(sizeof(Node));
    node->word = strdup(word);
    node->count = 1;
    node->next = table[h];
    table[h] = node;
}

void merge_map(Node **local_table) {
    for (int i = 0; i < TABLE_SIZE; i++) {
        Node *node = local_table[i];
        while (node) {
            #pragma omp critical
            insert_word(node->word);
            node = node->next;
        }
    }
}

long tokenize_and_count(char *text, long start, long end, Node **local_table) {
    char word[256];
    int idx = 0;
    long word_count = 0;

    for (long i = start; i < end; i++) {
        char c = tolower(text[i]);
        if (isalpha(c)) {
            word[idx++] = c;
        } else {
            if (idx > 0) {
                word[idx] = '\0';
                unsigned int h = hash(word);
                Node *node = local_table[h];
                while (node) {
                    if (strcmp(node->word, word) == 0) {
                        node->count++;
                        goto next_word;
                    }
                    node = node->next;
                }
                node = (Node *)malloc(sizeof(Node));
                node->word = strdup(word);
                node->count = 1;
                node->next = local_table[h];
                local_table[h] = node;

                next_word:
                word_count++;
                idx = 0;
            }
        }
    }
    return word_count;
}

int cmp(const void *a, const void *b) {
    Node *na = *(Node **)a;
    Node *nb = *(Node **)b;
    return nb->count - na->count; // sort descending
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s filename\n", argv[0]);
        return 1;
    }
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        perror("fopen");
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *text = (char *)malloc(size + 1);
    fread(text, 1, size, f);
    text[size] = '\0';
    fclose(f);

    long total_words = 0;
    int nthreads;
    #pragma omp parallel
    {
        nthreads = omp_get_num_threads();
    }
    long chunk = size / nthreads;

    #pragma omp parallel reduction(+:total_words)
    {
        int tid = omp_get_thread_num();
        long start = tid * chunk;
        long end = (tid == nthreads - 1) ? size : start + chunk;

        while (start > 0 && isalpha(text[start])) start--;
        while (end < size && isalpha(text[end])) end++;

        Node **local_table = (Node **)calloc(TABLE_SIZE, sizeof(Node *));
        long local_count = tokenize_and_count(text, start, end, local_table);

        total_words += local_count;
        merge_map(local_table);
    }

    // collect all words into array
    Node **all_words = (Node **)malloc(sizeof(Node *) * total_words);
    long unique_words = 0;
    for (int i = 0; i < TABLE_SIZE; i++) {
        Node *node = table[i];
        while (node) {
            all_words[unique_words++] = node;
            node = node->next;
        }
    }

    // sort by frequency
    qsort(all_words, unique_words, sizeof(Node *), cmp);

    // print top 10
    printf("\n=== Top 10 Most Frequent Words ===\n");
    for (int i = 0; i < 10 && i < unique_words; i++) {
        printf("%s: %d\n", all_words[i]->word, all_words[i]->count);
    }

    printf("\nTotal words in file: %ld\n", total_words);
    printf("Unique words in file: %ld\n", unique_words);

    free(all_words);
    free(text);
    return 0;
}
