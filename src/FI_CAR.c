
/*
 ============================================================================
 Name        : FI_CAR_DFS_metrics.c
 Description : Exhaustive FI-CAR baseline using DFS + vertical bitsets.
               It generates CARs from all frequent itemsets, not only MFIs,
               and reports mining-stage metrics for experimental comparison.

 Usage       : ./FI_CAR_DFS_metrics <dataset.dat> <min_support_rel> <min_confidence>
 Example     : ./FI_CAR_DFS_metrics fake_news_discretized_numeric.dat 0.05 0.8

 Assumption  : The class label is the LAST item of every transaction.
 Output      : FI_CAR_Out.txt and FI_CAR_Summary.txt
 Format      : {antecedent} -> {class} : support_count support confidence
 ============================================================================
 */

#pragma GCC target("sse4.2")
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/timeb.h>
#include <nmmintrin.h>

#define MAX_UNIQUE_ITEMS 100000
#define MAX_TRANSACTIONS 1000000
#define LINE_BUFFER_SIZE 65536
#define EPS_CONF_ONE 1e-12

typedef struct {
    unsigned int count;
    unsigned int* items;
} Transaction;

typedef struct {
    unsigned int* bti_data;
    unsigned int** bti;
    unsigned int btiCountRow;
    unsigned int btiCountColumns;
    char btiItemsCountLastRow;
} Bti;

typedef struct {
    unsigned int* items;
    unsigned int items_count;
    unsigned int* items_support;
    unsigned int* map1_N;
    unsigned int map_size;
} UnoFrecuentes;

typedef struct {
    unsigned int value;
    unsigned int number;
} Block;

typedef struct {
    Block* blocks;
    unsigned int count;
} BlockList;

typedef struct {
    unsigned long long total_rules;
    unsigned long long conf_one_rules;
    double sum_confidence;
    double sum_support_rel;
    double sum_antecedent_len;

    unsigned long long* rules_by_class;
    unsigned long long* conf_one_by_class;
    double* sum_conf_by_class;
    double* sum_support_by_class;
    double* sum_len_by_class;

    unsigned int* covered_any;
    unsigned int* covered_correct;
    unsigned int** covered_by_class;
    unsigned long long total_rule_activations;
    unsigned int rows;
} ExperimentStats;

static struct timeb T1, T2;
static Transaction* transactions = NULL;
static unsigned int transactions_count = 0;
static UnoFrecuentes* uno_frecuentes = NULL;

static unsigned char* is_class_item = NULL;
static unsigned int* class_labels = NULL;
static unsigned int class_count = 0;
static unsigned int max_item_global = 0;

static unsigned long long total_frequent_itemsets = 0;
static FILE* out_rules = NULL;
static ExperimentStats stats;

static void die(const char* msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

static int item_is_class(unsigned int item) {
    return (item <= max_item_global && is_class_item && is_class_item[item]);
}

static int class_index(unsigned int cls) {
    for (unsigned int i = 0; i < class_count; i++)
        if (class_labels[i] == cls) return (int)i;
    return -1;
}

static void add_class_label(unsigned int cls) {
    if (cls >= MAX_UNIQUE_ITEMS) return;
    for (unsigned int i = 0; i < class_count; i++) {
        if (class_labels[i] == cls) return;
    }
    class_labels[class_count++] = cls;
}

static void btiItem(Bti* b) {
    for (unsigned int i = 0; i < transactions_count; i++) {
        for (unsigned int j = 0; j < transactions[i].count; j++) {
            unsigned int item = transactions[i].items[j];
            if (item <= max_item_global && uno_frecuentes->map1_N[item] > 0) {
                unsigned int col = uno_frecuentes->map1_N[item] - 1;
                b->bti[col][i / 32] |= 1U << (i % 32);
            }
        }
    }
}

static void read_transactions(const char* fileName, float min_support_rel, Bti* b) {
    FILE* file = fopen(fileName, "r");
    if (!file) die("Error opening input file");

    unsigned int unique_item_count = 0;
    unsigned int* unique_items = (unsigned int*) malloc(MAX_UNIQUE_ITEMS * sizeof(unsigned int));
    unsigned int* unique_supports = (unsigned int*) calloc(MAX_UNIQUE_ITEMS, sizeof(unsigned int));
    unsigned char* unique_check = (unsigned char*) calloc(MAX_UNIQUE_ITEMS, sizeof(unsigned char));
    char* buffer = (char*) malloc(LINE_BUFFER_SIZE * sizeof(char));
    if (!unique_items || !unique_supports || !unique_check || !buffer) die("Memory allocation error");

    transactions_count = 0;
    max_item_global = 0;
    unsigned int max_support = 0;

    while (fgets(buffer, LINE_BUFFER_SIZE, file) != NULL) {
        if (transactions_count == MAX_TRANSACTIONS) {
            fprintf(stderr, "Warning: MAX_TRANSACTIONS reached. Remaining transactions were ignored.\n");
            break;
        }

        unsigned int capacity = 64;
        transactions[transactions_count].items = (unsigned int*) malloc(capacity * sizeof(unsigned int));
        transactions[transactions_count].count = 0;
        if (!transactions[transactions_count].items) die("Memory allocation error");

        char* ptr = buffer;
        while (*ptr) {
            while (*ptr && (*ptr == ' ' || *ptr == '\t' || *ptr == '\r' || *ptr == '\n')) ptr++;
            if (!*ptr) break;

            unsigned int item = 0;
            int has_digit = 0;
            while (*ptr >= '0' && *ptr <= '9') {
                has_digit = 1;
                item = item * 10 + (unsigned int)(*ptr - '0');
                ptr++;
            }
            while (*ptr && *ptr != ' ' && *ptr != '\t' && *ptr != '\r' && *ptr != '\n') ptr++;
            if (!has_digit || item >= MAX_UNIQUE_ITEMS) continue;

            if (transactions[transactions_count].count == capacity) {
                capacity *= 2;
                transactions[transactions_count].items = (unsigned int*) realloc(transactions[transactions_count].items, capacity * sizeof(unsigned int));
                if (!transactions[transactions_count].items) die("Memory allocation error");
            }
            transactions[transactions_count].items[transactions[transactions_count].count++] = item;

            if (item > max_item_global) max_item_global = item;
            if (!unique_check[item]) {
                unique_check[item] = 1;
                unique_items[unique_item_count++] = item;
            }
            unique_supports[item]++;
            if (unique_supports[item] > max_support) max_support = unique_supports[item];
        }

        if (transactions[transactions_count].count == 0) {
            free(transactions[transactions_count].items);
            continue;
        }

        add_class_label(transactions[transactions_count].items[transactions[transactions_count].count - 1]);

        transactions[transactions_count].items = (unsigned int*) realloc(
            transactions[transactions_count].items,
            transactions[transactions_count].count * sizeof(unsigned int)
        );
        transactions_count++;
    }
    fclose(file);

    if (transactions_count == 0) {
        fprintf(stderr, "No transactions were read.\n");
        exit(EXIT_FAILURE);
    }

    is_class_item = (unsigned char*) calloc(max_item_global + 1, sizeof(unsigned char));
    if (!is_class_item) die("Memory allocation error");
    for (unsigned int i = 0; i < class_count; i++) {
        if (class_labels[i] <= max_item_global) is_class_item[class_labels[i]] = 1;
    }

    unsigned int min_support_abs = (unsigned int)ceil(min_support_rel * transactions_count);
    if (min_support_abs < 1) min_support_abs = 1;

    unsigned int** support_inv = (unsigned int**) calloc(max_support + 1, sizeof(unsigned int*));
    unsigned int* support_inv_count = (unsigned int*) calloc(max_support + 1, sizeof(unsigned int));
    unsigned int* support_inv_size = (unsigned int*) calloc(max_support + 1, sizeof(unsigned int));
    if (!support_inv || !support_inv_count || !support_inv_size) die("Memory allocation error");

    for (unsigned int i = min_support_abs; i <= max_support; i++) {
        support_inv[i] = (unsigned int*) malloc(100 * sizeof(unsigned int));
        support_inv_size[i] = 100;
        if (!support_inv[i]) die("Memory allocation error");
    }

    uno_frecuentes = (UnoFrecuentes*) malloc(sizeof(UnoFrecuentes));
    if (!uno_frecuentes) die("Memory allocation error");
    uno_frecuentes->items = (unsigned int*) malloc(unique_item_count * sizeof(unsigned int));
    uno_frecuentes->items_support = (unsigned int*) malloc(unique_item_count * sizeof(unsigned int));
    uno_frecuentes->map_size = max_item_global + 1;
    uno_frecuentes->map1_N = (unsigned int*) calloc(uno_frecuentes->map_size, sizeof(unsigned int));
    if (!uno_frecuentes->items || !uno_frecuentes->items_support || !uno_frecuentes->map1_N) die("Memory allocation error");
    uno_frecuentes->items_count = 0;

    for (unsigned int i = 0; i < unique_item_count; i++) {
        unsigned int item = unique_items[i];
        unsigned int sup = unique_supports[item];
        if (sup >= min_support_abs) {
            if (support_inv_count[sup] == support_inv_size[sup]) {
                support_inv_size[sup] += 100;
                support_inv[sup] = (unsigned int*) realloc(support_inv[sup], support_inv_size[sup] * sizeof(unsigned int));
                if (!support_inv[sup]) die("Memory allocation error");
            }
            support_inv[sup][support_inv_count[sup]++] = item;
        }
    }

    for (unsigned int sup = min_support_abs; sup <= max_support; sup++) {
        for (unsigned int j = 0; j < support_inv_count[sup]; j++) {
            unsigned int item = support_inv[sup][j];
            uno_frecuentes->items[uno_frecuentes->items_count] = item;
            uno_frecuentes->items_support[uno_frecuentes->items_count] = sup;
            uno_frecuentes->map1_N[item] = uno_frecuentes->items_count + 1;
            uno_frecuentes->items_count++;
        }
    }

    uno_frecuentes->items = (unsigned int*) realloc(uno_frecuentes->items, uno_frecuentes->items_count * sizeof(unsigned int));
    uno_frecuentes->items_support = (unsigned int*) realloc(uno_frecuentes->items_support, uno_frecuentes->items_count * sizeof(unsigned int));

    b->btiItemsCountLastRow = transactions_count % 32;
    b->btiCountRow = (b->btiItemsCountLastRow == 0) ? transactions_count / 32 : transactions_count / 32 + 1;
    b->btiCountColumns = uno_frecuentes->items_count;
    b->bti_data = (unsigned int*) calloc(uno_frecuentes->items_count * b->btiCountRow, sizeof(unsigned int));
    b->bti = (unsigned int**) malloc(uno_frecuentes->items_count * sizeof(unsigned int*));
    if (!b->bti_data || !b->bti) die("Memory allocation error");
    for (unsigned int i = 0; i < uno_frecuentes->items_count; i++) {
        b->bti[i] = &b->bti_data[i * b->btiCountRow];
    }

    btiItem(b);

    for (unsigned int i = min_support_abs; i <= max_support; i++) free(support_inv[i]);
    free(support_inv);
    free(support_inv_count);
    free(support_inv_size);
    free(unique_items);
    free(unique_supports);
    free(unique_check);
    free(buffer);

    printf("Transactions: %u\n", transactions_count);
    printf("Frequent items including class items: %u\n", uno_frecuentes->items_count);
    printf("Class labels detected: ");
    for (unsigned int i = 0; i < class_count; i++) printf("%u%s", class_labels[i], (i + 1 == class_count) ? "" : ", ");
    printf("\n");
}

static void init_stats(Bti* b) {
    memset(&stats, 0, sizeof(stats));
    stats.rows = b->btiCountRow;
    stats.covered_any = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    stats.covered_correct = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    stats.covered_by_class = (unsigned int**) calloc(class_count, sizeof(unsigned int*));
    stats.rules_by_class = (unsigned long long*) calloc(class_count, sizeof(unsigned long long));
    stats.conf_one_by_class = (unsigned long long*) calloc(class_count, sizeof(unsigned long long));
    stats.sum_conf_by_class = (double*) calloc(class_count, sizeof(double));
    stats.sum_support_by_class = (double*) calloc(class_count, sizeof(double));
    stats.sum_len_by_class = (double*) calloc(class_count, sizeof(double));
    if (!stats.covered_any || !stats.covered_correct || !stats.covered_by_class || !stats.rules_by_class ||
        !stats.conf_one_by_class || !stats.sum_conf_by_class ||
        !stats.sum_support_by_class || !stats.sum_len_by_class) die("Memory allocation error");
    for (unsigned int i = 0; i < class_count; i++) {
        stats.covered_by_class[i] = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
        if (!stats.covered_by_class[i]) die("Memory allocation error");
    }
}

static void or_blocks(unsigned int* dest, const BlockList* block) {
    for (unsigned int i = 0; i < block->count; i++)
        dest[block->blocks[i].number] |= block->blocks[i].value;
}

static void or_blocks_with_class(Bti* b, unsigned int* dest, const BlockList* block, unsigned int class_item) {
    unsigned int mapped = (class_item <= max_item_global) ? uno_frecuentes->map1_N[class_item] : 0;
    if (mapped == 0) return;
    unsigned int col = mapped - 1;
    for (unsigned int i = 0; i < block->count; i++) {
        unsigned int tmp = block->blocks[i].value & b->bti[col][block->blocks[i].number];
        dest[block->blocks[i].number] |= tmp;
    }
}

static unsigned int count_bits_array(const unsigned int* arr, unsigned int rows) {
    unsigned int c = 0;
    for (unsigned int i = 0; i < rows; i++) c += _mm_popcnt_u32(arr[i]);
    return c;
}

static void update_stats(Bti* b, const BlockList* ant_block, unsigned int ant_len,
                         unsigned int class_item, unsigned int supp_rule,
                         unsigned int supp_antecedent, double conf) {
    double rel_support = (double)supp_rule / (double)transactions_count;
    int ci = class_index(class_item);

    stats.total_rules++;
    stats.sum_confidence += conf;
    stats.sum_support_rel += rel_support;
    stats.sum_antecedent_len += (double)ant_len;
    if (fabs(conf - 1.0) <= EPS_CONF_ONE) stats.conf_one_rules++;

    if (ci >= 0) {
        stats.rules_by_class[ci]++;
        stats.sum_conf_by_class[ci] += conf;
        stats.sum_support_by_class[ci] += rel_support;
        stats.sum_len_by_class[ci] += (double)ant_len;
        if (fabs(conf - 1.0) <= EPS_CONF_ONE) stats.conf_one_by_class[ci]++;
        or_blocks(stats.covered_by_class[ci], ant_block);
    }

    (void)supp_antecedent;
    or_blocks(stats.covered_any, ant_block);
    or_blocks_with_class(b, stats.covered_correct, ant_block, class_item);
    stats.total_rule_activations += supp_antecedent;
}

static unsigned int support_intersection_with_item(Bti* b, const BlockList* current_block,
                                                   int current_count, unsigned int item,
                                                   BlockList* out_block) {
    unsigned int support = 0;
    unsigned int mapped = uno_frecuentes->map1_N[item];
    if (mapped == 0) {
        out_block->blocks = NULL;
        out_block->count = 0;
        return 0;
    }
    unsigned int col = mapped - 1;

    if (current_count == 0) {
        out_block->blocks = (Block*) malloc(b->btiCountRow * sizeof(Block));
        if (!out_block->blocks) die("Memory allocation error");
        unsigned int valid_count = 0;
        for (unsigned int z = 0; z < b->btiCountRow; z++) {
            unsigned int temp = b->bti[col][z];
            if (temp > 0) {
                out_block->blocks[valid_count++] = (Block){temp, z};
                support += _mm_popcnt_u32(temp);
            }
        }
        out_block->count = valid_count;
    } else {
        out_block->blocks = (Block*) malloc(current_block->count * sizeof(Block));
        if (!out_block->blocks && current_block->count > 0) die("Memory allocation error");
        unsigned int valid_count = 0;
        for (unsigned int z = 0; z < current_block->count; z++) {
            unsigned int temp = current_block->blocks[z].value & b->bti[col][current_block->blocks[z].number];
            if (temp > 0) {
                out_block->blocks[valid_count++] = (Block){temp, current_block->blocks[z].number};
                support += _mm_popcnt_u32(temp);
            }
        }
        out_block->count = valid_count;
    }
    return support;
}

static unsigned int support_block_with_class(Bti* b, const BlockList* current_block, unsigned int class_item) {
    unsigned int mapped = (class_item <= max_item_global) ? uno_frecuentes->map1_N[class_item] : 0;
    if (mapped == 0) return 0;
    unsigned int col = mapped - 1;
    unsigned int support = 0;

    for (unsigned int z = 0; z < current_block->count; z++) {
        unsigned int temp = current_block->blocks[z].value & b->bti[col][current_block->blocks[z].number];
        support += _mm_popcnt_u32(temp);
    }
    return support;
}

static void print_rule(unsigned int* itemset, int itemset_count, unsigned int class_item,
                       unsigned int supp_rule, unsigned int supp_antecedent) {
    double rel_support = (double)supp_rule / (double)transactions_count;
    double confidence = (supp_antecedent == 0) ? 0.0 : (double)supp_rule / (double)supp_antecedent;

    fprintf(out_rules, "{");
    for (int i = 0; i < itemset_count; i++) {
        fprintf(out_rules, "%u%s", itemset[i], (i + 1 == itemset_count) ? "" : " ");
    }
    fprintf(out_rules, "} -> {%u} : %u %.6f %.6f\n", class_item, supp_rule, rel_support, confidence);
}

static void evaluate_and_output_cars(Bti* b, unsigned int* current_itemset, int current_count,
                                     const BlockList* current_block, unsigned int current_support,
                                     unsigned int min_support_abs, double min_confidence) {
    for (unsigned int c = 0; c < class_count; c++) {
        unsigned int cls = class_labels[c];
        unsigned int supp_rule = support_block_with_class(b, current_block, cls);
        if (supp_rule >= min_support_abs) {
            double conf = (double)supp_rule / (double)current_support;
            if (conf + 1e-12 >= min_confidence) {
                print_rule(current_itemset, current_count, cls, supp_rule, current_support);
                update_stats(b, current_block, (unsigned int)current_count, cls, supp_rule, current_support, conf);
            }
        }
    }
}

static void find_frequent_itemsets_and_cars(Bti* b, unsigned int* current_itemset, int current_count,
                                            BlockList* current_block, int start,
                                            unsigned int min_support_abs, double min_confidence) {
    for (int i = start; i < (int)uno_frecuentes->items_count; i++) {
        unsigned int item = uno_frecuentes->items[i];

        if (item_is_class(item)) continue;

        current_itemset[current_count] = item;
        BlockList new_block = {NULL, 0};
        unsigned int new_support = support_intersection_with_item(b, current_block, current_count, item, &new_block);

        if (new_support >= min_support_abs) {
            total_frequent_itemsets++;
            evaluate_and_output_cars(b, current_itemset, current_count + 1, &new_block,
                                     new_support, min_support_abs, min_confidence);

            find_frequent_itemsets_and_cars(b, current_itemset, current_count + 1, &new_block,
                                            i + 1, min_support_abs, min_confidence);
        }

        free(new_block.blocks);
    }
}

static void write_summary(const char* filename, Bti* b, double min_support_rel, double min_confidence, int millisecs) {
    FILE* f = fopen(filename, "w");
    if (!f) die("Error opening summary file");

    unsigned int covered_any_count = count_bits_array(stats.covered_any, stats.rows);
    unsigned int covered_correct_count = count_bits_array(stats.covered_correct, stats.rows);
    unsigned int* conflict = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    unsigned int* incorrect = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    if (!conflict || !incorrect) die("Memory allocation error");
    for (unsigned int i = 0; i < class_count; i++)
        for (unsigned int j = i + 1; j < class_count; j++)
            for (unsigned int r = 0; r < stats.rows; r++)
                conflict[r] |= stats.covered_by_class[i][r] & stats.covered_by_class[j][r];
    for (unsigned int r = 0; r < stats.rows; r++)
        incorrect[r] = stats.covered_any[r] & ~stats.covered_correct[r];
    unsigned int correct_only_count = 0, incorrect_only_count = 0;
    unsigned int correct_incorrect_conflict_count = 0, uncovered_count = 0;
    for (unsigned int t = 0; t < transactions_count; t++) {
        unsigned int row = t / 32U, mask = 1U << (t % 32U);
        unsigned int true_class = transactions[t].items[transactions[t].count - 1];
        int correct_active = 0, wrong_active = 0;
        for (unsigned int ci = 0; ci < class_count; ci++) {
            if (stats.covered_by_class[ci][row] & mask) {
                if (class_labels[ci] == true_class) correct_active = 1;
                else wrong_active = 1;
            }
        }
        if (correct_active && wrong_active) correct_incorrect_conflict_count++;
        else if (correct_active) correct_only_count++;
        else if (wrong_active) incorrect_only_count++;
        else uncovered_count++;
    }

    fprintf(f, "method,FI-CAR\n");
    fprintf(f, "transactions,%u\n", transactions_count);
    fprintf(f, "min_support_rel,%.8f\n", min_support_rel);
    fprintf(f, "min_confidence,%.8f\n", min_confidence);
    fprintf(f, "frequent_items_including_classes,%u\n", uno_frecuentes->items_count);
    fprintf(f, "frequent_itemsets_used_as_antecedents,%llu\n", total_frequent_itemsets);
    fprintf(f, "total_rules,%llu\n", stats.total_rules);
    fprintf(f, "conf_one_rules,%llu\n", stats.conf_one_rules);
    fprintf(f, "conf_one_ratio,%.8f\n", stats.total_rules ? (double)stats.conf_one_rules / stats.total_rules : 0.0);
    fprintf(f, "avg_confidence,%.8f\n", stats.total_rules ? stats.sum_confidence / stats.total_rules : 0.0);
    fprintf(f, "avg_support_rel,%.8f\n", stats.total_rules ? stats.sum_support_rel / stats.total_rules : 0.0);
    fprintf(f, "avg_antecedent_length,%.8f\n", stats.total_rules ? stats.sum_antecedent_len / stats.total_rules : 0.0);
    fprintf(f, "coverage_any_count,%u\n", covered_any_count);
    fprintf(f, "coverage_any_ratio,%.8f\n", (double)covered_any_count / transactions_count);
    fprintf(f, "coverage_correct_count,%u\n", covered_correct_count);
    fprintf(f, "coverage_correct_ratio,%.8f\n", (double)covered_correct_count / transactions_count);
    fprintf(f, "coverage_incorrect_any_ratio,%.8f\n", (double)count_bits_array(incorrect, stats.rows) / transactions_count);
    fprintf(f, "coverage_conflict_ratio,%.8f\n", (double)count_bits_array(conflict, stats.rows) / transactions_count);
    fprintf(f, "coverage_correct_only_ratio,%.8f\n", (double)correct_only_count / transactions_count);
    fprintf(f, "coverage_incorrect_only_ratio,%.8f\n", (double)incorrect_only_count / transactions_count);
    fprintf(f, "coverage_correct_incorrect_conflict_ratio,%.8f\n", (double)correct_incorrect_conflict_count / transactions_count);
    fprintf(f, "coverage_uncovered_ratio,%.8f\n", (double)uncovered_count / transactions_count);
    fprintf(f, "avg_rule_activations_per_transaction,%.8f\n", (double)stats.total_rule_activations / transactions_count);
    fprintf(f, "runtime_ms,%d\n", millisecs);

    fprintf(f, "\nclass,rules,conf_one_rules,conf_one_ratio,avg_confidence,avg_support_rel,avg_antecedent_length,class_correct_coverage\n");
    for (unsigned int i = 0; i < class_count; i++) {
        unsigned long long n = stats.rules_by_class[i];
        unsigned int mapped = (class_labels[i] <= max_item_global) ? uno_frecuentes->map1_N[class_labels[i]] : 0;
        unsigned int class_total = 0, class_covered = 0;
        for (unsigned int t = 0; t < transactions_count; t++)
            if (transactions[t].items[transactions[t].count - 1] == class_labels[i]) class_total++;
        if (mapped > 0)
            for (unsigned int r = 0; r < stats.rows; r++)
                class_covered += _mm_popcnt_u32(stats.covered_by_class[i][r] & b->bti[mapped - 1][r]);
        fprintf(f, "%u,%llu,%llu,%.8f,%.8f,%.8f,%.8f,%.8f\n",
                class_labels[i], n, stats.conf_one_by_class[i],
                n ? (double)stats.conf_one_by_class[i] / n : 0.0,
                n ? stats.sum_conf_by_class[i] / n : 0.0,
                n ? stats.sum_support_by_class[i] / n : 0.0,
                n ? stats.sum_len_by_class[i] / n : 0.0,
                class_total ? (double)class_covered / class_total : 0.0);
    }

    free(conflict);
    free(incorrect);

    fclose(f);
}

static void free_all(Bti* b) {
    if (uno_frecuentes) {
        free(uno_frecuentes->items);
        free(uno_frecuentes->items_support);
        free(uno_frecuentes->map1_N);
        free(uno_frecuentes);
    }
    if (b) {
        free(b->bti_data);
        free(b->bti);
        free(b);
    }
    if (transactions) {
        for (unsigned int i = 0; i < transactions_count; i++) free(transactions[i].items);
        free(transactions);
    }
    free(is_class_item);
    free(class_labels);

    free(stats.covered_any);
    free(stats.covered_correct);
    for (unsigned int i = 0; i < class_count; i++) free(stats.covered_by_class[i]);
    free(stats.covered_by_class);
    free(stats.rules_by_class);
    free(stats.conf_one_by_class);
    free(stats.sum_conf_by_class);
    free(stats.sum_support_by_class);
    free(stats.sum_len_by_class);
}

int main(int argc, char *argv[]) {
    ftime(&T1);

    if (argc != 4) {
        fprintf(stderr, "Usage: %s <filename> <min_support_rel> <min_confidence>\n", argv[0]);
        fprintf(stderr, "Example: %s fake_news_discretized_numeric.dat 0.05 0.8\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *filename = argv[1];
    float min_support_rel = (float)atof(argv[2]);
    double min_confidence = atof(argv[3]);

    if (min_support_rel <= 0 || min_support_rel > 1) {
        fprintf(stderr, "min_support_rel must be in (0, 1].\n");
        return EXIT_FAILURE;
    }
    if (min_confidence < 0 || min_confidence > 1) {
        fprintf(stderr, "min_confidence must be between 0 and 1.\n");
        return EXIT_FAILURE;
    }

    transactions = (Transaction*) malloc(MAX_TRANSACTIONS * sizeof(Transaction));
    class_labels = (unsigned int*) malloc(MAX_UNIQUE_ITEMS * sizeof(unsigned int));
    if (!transactions || !class_labels) die("Memory allocation error");

    Bti* b = (Bti*) malloc(sizeof(Bti));
    if (!b) die("Memory allocation error");

    read_transactions(filename, min_support_rel, b);
    init_stats(b);

    unsigned int min_support_abs = (unsigned int)ceil(min_support_rel * transactions_count);
    if (min_support_abs < 1) min_support_abs = 1;

    out_rules = fopen("FI_CAR_Out.txt", "w");
    if (!out_rules) die("Error opening output file FI_CAR_Out.txt");

    fprintf(out_rules, "Class association rules from all frequent itemsets\n");
    fprintf(out_rules, "Class labels are the last attribute of each transaction.\n");
    fprintf(out_rules, "Format: antecedent -> class : support_count support confidence\n");

    unsigned int* current_itemset = malloc((size_t)uno_frecuentes->items_count * sizeof(unsigned int));
    if (!current_itemset && uno_frecuentes->items_count > 0)
        die("Memory allocation error for the DFS prefix");
    BlockList empty_block = {NULL, 0};

    find_frequent_itemsets_and_cars(b, current_itemset, 0, &empty_block, 0,
                                    min_support_abs, min_confidence);

    fclose(out_rules);

    ftime(&T2);
    int millisecs = ((T2.time - T1.time) * 1000) + T2.millitm - T1.millitm;

    write_summary("FI_CAR_Summary.txt", b, min_support_rel, min_confidence, millisecs);

    printf("Total frequent itemsets used as antecedents: %llu\n", total_frequent_itemsets);
    printf("Total FI-CAR rules generated: %llu\n", stats.total_rules);
    printf("Confidence=1 rules: %llu\n", stats.conf_one_rules);
    printf("Avg confidence: %.6f\n", stats.total_rules ? stats.sum_confidence / stats.total_rules : 0.0);
    printf("Avg support: %.6f\n", stats.total_rules ? stats.sum_support_rel / stats.total_rules : 0.0);
    printf("Avg antecedent length: %.6f\n", stats.total_rules ? stats.sum_antecedent_len / stats.total_rules : 0.0);
    printf("Coverage any: %.6f\n", (double)count_bits_array(stats.covered_any, stats.rows) / transactions_count);
    printf("Coverage correct: %.6f\n", (double)count_bits_array(stats.covered_correct, stats.rows) / transactions_count);
    printf("Output files: FI_CAR_Out.txt, FI_CAR_Summary.txt\n");
    printf("Total execution time: %d sec, %d millisec\n", millisecs / 1000, millisecs % 1000);

    free(current_itemset);
    free_all(b);
    return EXIT_SUCCESS;
}
