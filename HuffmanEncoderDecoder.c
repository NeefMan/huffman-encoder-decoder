#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define SYMBOLS 256
#define MAGIC "HUF1"

typedef struct Node {
    uint64_t frequency;
    unsigned char symbol;
    int is_leaf;
    struct Node *left;
    struct Node *right;
    struct Node *next;
} Node;

typedef struct Code {
    unsigned char bits[SYMBOLS];
    unsigned length;
} Code;

static void free_tree(Node *node)
{
    if (node == NULL) return;
    free_tree(node->left);
    free_tree(node->right);
    free(node);
}

static void free_list(Node *list)
{
    while (list != NULL) {
        Node *next = list->next;
        free_tree(list);
        list = next;
    }
}

static Node *new_node(uint64_t frequency, unsigned char symbol, int is_leaf,
                      Node *left, Node *right)
{
    Node *node = malloc(sizeof(*node));
    if (node == NULL) return NULL;
    node->frequency = frequency;
    node->symbol = symbol;
    node->is_leaf = is_leaf;
    node->left = left;
    node->right = right;
    node->next = NULL;
    return node;
}

/* Insert after equal-frequency nodes to make tree construction deterministic. */
static void insert_node(Node **list, Node *node)
{
    while (*list != NULL && (*list)->frequency <= node->frequency)
        list = &(*list)->next;
    node->next = *list;
    *list = node;
}

static Node *pop_node(Node **list)
{
    Node *node = *list;
    *list = node->next;
    node->next = NULL;
    return node;
}

static Node *build_tree(const uint64_t frequencies[SYMBOLS])
{
    Node *list = NULL;
    for (unsigned i = 0; i < SYMBOLS; ++i) {
        if (frequencies[i] == 0) continue;
        Node *node = new_node(frequencies[i], (unsigned char)i, 1, NULL, NULL);
        if (node == NULL) {
            free_list(list);
            return NULL;
        }
        insert_node(&list, node);
    }

    while (list != NULL && list->next != NULL) {
        Node *left = pop_node(&list);
        Node *right = pop_node(&list);
        Node *parent = new_node(left->frequency + right->frequency, 0, 0,
                                left, right);
        if (parent == NULL) {
            free_tree(left);
            free_tree(right);
            free_list(list);
            return NULL;
        }
        insert_node(&list, parent);
    }
    return list;
}

static void make_codes(const Node *node, Code codes[SYMBOLS],
                       unsigned char path[SYMBOLS], unsigned depth)
{
    if (node == NULL) return;
    if (node->is_leaf) {
        Code *code = &codes[node->symbol];
        code->length = depth == 0 ? 1 : depth;
        if (depth == 0) code->bits[0] = 0;
        else memcpy(code->bits, path, depth);
        return;
    }
    path[depth] = 0;
    make_codes(node->left, codes, path, depth + 1);
    path[depth] = 1;
    make_codes(node->right, codes, path, depth + 1);
}

static int write_u64(FILE *file, uint64_t value)
{
    for (unsigned i = 0; i < 8; ++i) {
        if (fputc((int)(value & 0xff), file) == EOF) return 0;
        value >>= 8;
    }
    return 1;
}

static int read_u64(FILE *file, uint64_t *value)
{
    *value = 0;
    for (unsigned i = 0; i < 8; ++i) {
        int byte = fgetc(file);
        if (byte == EOF) return 0;
        *value |= (uint64_t)(unsigned)byte << (8 * i);
    }
    return 1;
}

static int count_bits(const uint64_t frequencies[SYMBOLS],
                      const Code codes[SYMBOLS], uint64_t *bit_count)
{
    *bit_count = 0;
    for (unsigned i = 0; i < SYMBOLS; ++i) {
        unsigned length = codes[i].length;
        if (length != 0 && frequencies[i] > (UINT64_MAX - *bit_count) / length)
            return 0;
        *bit_count += frequencies[i] * length;
    }
    return 1;
}

static int write_header(FILE *file, const uint64_t frequencies[SYMBOLS],
                        uint64_t bit_count)
{
    if (fwrite(MAGIC, 1, 4, file) != 4) return 0;
    if (!write_u64(file, bit_count)) return 0;
    for (unsigned i = 0; i < SYMBOLS; ++i)
        if (!write_u64(file, frequencies[i])) return 0;
    return 1;
}

static int read_header(FILE *file, uint64_t frequencies[SYMBOLS],
                       uint64_t *total, uint64_t *bit_count)
{
    char magic[4];
    if (fread(magic, 1, 4, file) != 4 || memcmp(magic, MAGIC, 4) != 0)
        return 0;
    if (!read_u64(file, bit_count)) return 0;
    *total = 0;
    for (unsigned i = 0; i < SYMBOLS; ++i) {
        if (!read_u64(file, &frequencies[i]) || UINT64_MAX - *total < frequencies[i])
            return 0;
        *total += frequencies[i];
    }
    return 1;
}

static int same_file(const char *input, const char *output)
{
    struct stat a, b;
    return stat(input, &a) == 0 && stat(output, &b) == 0 &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

static int encode(FILE *input, const char *output_path)
{
    uint64_t frequencies[SYMBOLS] = {0};
    uint64_t remaining[SYMBOLS];
    Code codes[SYMBOLS] = {0};
    unsigned char path[SYMBOLS];
    int byte, ok = 1;

    while ((byte = fgetc(input)) != EOF) {
        if (frequencies[byte] == UINT64_MAX) {
            fprintf(stderr, "Input is too large for the archive format.\n");
            return 0;
        }
        ++frequencies[byte];
    }
    if (ferror(input) || fseek(input, 0, SEEK_SET) != 0) {
        perror("Reading input");
        return 0;
    }

    Node *tree = build_tree(frequencies);
    if (tree == NULL) {
        uint64_t total = 0;
        for (unsigned i = 0; i < SYMBOLS; ++i) total += frequencies[i];
        if (total != 0) {
            fprintf(stderr, "Out of memory building Huffman tree.\n");
            return 0;
        }
    }
    make_codes(tree, codes, path, 0);
    uint64_t bit_count;
    if (!count_bits(frequencies, codes, &bit_count)) {
        fprintf(stderr, "Encoded data exceeds the archive format limit.\n");
        free_tree(tree);
        return 0;
    }
    memcpy(remaining, frequencies, sizeof(remaining));

    FILE *output = fopen(output_path, "wb");
    if (output == NULL) {
        perror(output_path);
        free_tree(tree);
        return 0;
    }
    ok = write_header(output, frequencies, bit_count);
    unsigned char buffer = 0;
    unsigned used = 0;
    while (ok && (byte = fgetc(input)) != EOF) {
        if (remaining[byte] == 0) {
            fprintf(stderr, "Input changed while encoding.\n");
            ok = 0;
            break;
        }
        --remaining[byte];
        const Code *code = &codes[byte];
        for (unsigned i = 0; ok && i < code->length; ++i) {
            buffer = (unsigned char)((buffer << 1) | code->bits[i]);
            if (++used == 8) {
                ok = fputc(buffer, output) != EOF;
                buffer = 0;
                used = 0;
            }
        }
    }
    if (ferror(input)) ok = 0;
    for (unsigned i = 0; i < SYMBOLS; ++i)
        if (remaining[i] != 0) ok = 0;
    if (ok && used != 0)
        ok = fputc((int)(buffer << (8 - used)), output) != EOF;
    if (fclose(output) != 0) ok = 0;
    if (!ok) fprintf(stderr, "Encoding failed; output may be incomplete.\n");
    free_tree(tree);
    return ok;
}

static int decode(FILE *input, const char *output_path)
{
    uint64_t frequencies[SYMBOLS], remaining[SYMBOLS], total, bit_count;
    if (!read_header(input, frequencies, &total, &bit_count)) {
        fprintf(stderr, "Invalid or incomplete HUF1 header.\n");
        return 0;
    }
    Node *tree = build_tree(frequencies);
    if (total != 0 && tree == NULL) {
        fprintf(stderr, "Out of memory building Huffman tree.\n");
        return 0;
    }
    Code codes[SYMBOLS] = {0};
    unsigned char path[SYMBOLS];
    uint64_t expected_bits;
    make_codes(tree, codes, path, 0);
    if (!count_bits(frequencies, codes, &expected_bits) ||
        expected_bits != bit_count) {
        fprintf(stderr, "Invalid encoded-bit count in HUF1 header.\n");
        free_tree(tree);
        return 0;
    }
    memcpy(remaining, frequencies, sizeof(remaining));
    FILE *output = fopen(output_path, "wb");
    if (output == NULL) {
        perror(output_path);
        free_tree(tree);
        return 0;
    }

    int ok = 1;
    uint64_t produced = 0;
    uint64_t consumed = 0;
    const Node *node = tree;
    while (ok && produced < total) {
        int byte = fgetc(input);
        if (byte == EOF) { ok = 0; break; }
        for (int bit = 7; bit >= 0; --bit) {
            if (consumed == bit_count) { ok = 0; break; }
            ++consumed;
            int value = (byte >> bit) & 1;
            if (tree->is_leaf) {
                if (value != 0) { ok = 0; break; }
                node = tree;
            } else {
                node = value ? node->right : node->left;
                if (node == NULL) { ok = 0; break; }
            }
            if (node->is_leaf) {
                if (remaining[node->symbol] == 0 ||
                    fputc(node->symbol, output) == EOF) {
                    ok = 0;
                    break;
                }
                --remaining[node->symbol];
                ++produced;
                node = tree;
                if (produced == total) {
                    if ((byte & ((1u << bit) - 1u)) != 0) ok = 0;
                    break;
                }
            }
        }
    }
    if (consumed != bit_count) ok = 0;
    if (ok) {
        int extra = fgetc(input);
        if (extra != EOF || ferror(input)) ok = 0;
    }
    for (unsigned i = 0; i < SYMBOLS; ++i)
        if (remaining[i] != 0) ok = 0;
    if (fclose(output) != 0) ok = 0;
    if (!ok) fprintf(stderr, "Invalid or incomplete Huffman data.\n");
    free_tree(tree);
    return ok;
}

int main(int argc, char *argv[])
{
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "Usage: %s encode|decode input-file [output-file]\n", argv[0]);
        return 1;
    }
    int encoding = strcmp(argv[1], "encode") == 0;
    if (!encoding && strcmp(argv[1], "decode") != 0) {
        fprintf(stderr, "Unknown operation: %s\n", argv[1]);
        return 1;
    }
    const char *output_path = argc == 4 ? argv[3] :
                              encoding ? "output.txt" : "decoded_output.txt";
    FILE *input = fopen(argv[2], "rb");
    if (input == NULL) {
        perror(argv[2]);
        return 1;
    }
    if (same_file(argv[2], output_path)) {
        fprintf(stderr, "Input and output refer to the same file.\n");
        fclose(input);
        return 1;
    }
    clock_t start = clock();
    int ok = encoding ? encode(input, output_path) : decode(input, output_path);
    if (fclose(input) != 0) ok = 0;
    if (ok)
        printf("%s took %.6f seconds to execute.\n", argv[0],
               (double)(clock() - start) / CLOCKS_PER_SEC);
    return ok ? 0 : 1;
}
