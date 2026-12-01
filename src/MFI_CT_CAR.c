/*
 ============================================================================
 Name        : MFI_DirectCAR_ClassSeeded.c
 Author      : Reyder Cruz de la Osa
 Version     : 1.0
 Copyright   : Your copyright notice
 Description : Class-seeded DFS for direct CAR generation from maximal itemsets
 ============================================================================
 */

#pragma GCC target("sse4.2")
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <nmmintrin.h>

#define MAX_UNIQUE_ITEMS 100000	    		// Máxima cantidad de ítems, por defecto.
#define MAX_TRANSACTIONS 1000000			// Máxima cantidad de transacciones, por defecto.



// Definición de la estructura Itemset
typedef struct {
    unsigned int* items;
    unsigned int sup;
    unsigned int size;
    unsigned long long signature;
} Itemset;

// Definición de la estructura Transaction
typedef struct
{
   unsigned int count;
   unsigned int* items;
} Transaction;

//Definición de la estructura MaximalList
typedef struct {
    Itemset** sets;
    unsigned int count;
    unsigned int capacity;
} MaximalList;

// Definición de la estructura Matriz Binaria
typedef struct
{
   unsigned int* bti_data;
   unsigned int** bti;
   unsigned int btiCountRow;
   unsigned int btiCountColumns;
   char btiItemsCountLastRow;
} Bti;

// Definición de la estructura UnoFrecuentes
typedef struct
{
	unsigned int* items;
	unsigned int items_count;
	unsigned int* items_support;
	unsigned int* map1_N;
} UnoFrecuentes;

// Definición de la estructura Block
typedef struct
{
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

#define EPS_CONF_ONE 1e-12

static double elapsed_ms(const struct timespec *start, const struct timespec *end) {
    return (double)(end->tv_sec - start->tv_sec) * 1000.0 +
           (double)(end->tv_nsec - start->tv_nsec) / 1000000.0;
}
UnoFrecuentes* uno_frecuentes;
MaximalList maximal_store = {NULL, 0, 0};
Transaction* transactions;
unsigned int transactions_count;
unsigned char* class_label_check;
unsigned int* class_labels;
unsigned int class_labels_count;
ExperimentStats stats;
unsigned long long total_maximals_global = 0;
unsigned long long total_global_mfis = 0;
unsigned long long total_nonclass_mfis = 0;
unsigned long long exact_maximality_candidates = 0;
unsigned long long exact_subset_tests = 0;
unsigned int first_non_class_freq_index = 0;
FILE* direct_rules_out = NULL;
float global_min_confidence = 0.0f;



/* Activa los bits de la matriz compactada "b". Recorre las transacciones y para cada ítem,
 * si es frecuente (map1_N[item] > 0), activa el bit correspondiente en "b".
 */
void btiItem(const char* fileName, Bti* b, unsigned int* map1_N)
{
   for(unsigned int i = 0; i < transactions_count; i++)
   {
      for(unsigned int j = 0; j < transactions[i].count; j++)
      {
    	  if(map1_N[transactions[i].items[j]] > 0)
    	      b->bti[map1_N[transactions[i].items[j]] - 1][i / 32] |= 1U << (i % 32);
      }
   }
}

// Lee el conjunto de datos desde un fichero de nombre "fileName"
void read_transactions(const char* fileName, float min_support, Bti* b) {


	FILE* file = fopen(fileName, "r");
    if (!file) {
        perror("Error abriendo el fichero");
        exit(EXIT_FAILURE);
    }

    unsigned int unique_item_count = 0;
    unsigned int* unique_items = (unsigned int*) malloc(MAX_UNIQUE_ITEMS * sizeof(unsigned int));
    unsigned int* unique_supports = (unsigned int*) calloc(MAX_UNIQUE_ITEMS, sizeof(unsigned int));
    const size_t line_buffer_size = 65536;
    char* buffer = (char*) malloc(line_buffer_size);
    char* ptr;
    char* eof = fgets(buffer, line_buffer_size, file);
    unsigned int item, max_item = 0, max_support = 0;
    unsigned int* unique_check = (unsigned int*) calloc(MAX_UNIQUE_ITEMS, sizeof(unsigned int));     // bandera para saber si un ítem existe en la BD
    class_label_check = (unsigned char*) calloc(MAX_UNIQUE_ITEMS, sizeof(unsigned char));
    class_labels = (unsigned int*) malloc(MAX_UNIQUE_ITEMS * sizeof(unsigned int));
    class_labels_count = 0;
    unsigned int** support_inv;													// matrix de soporte invertida para ordenar por soporte en o(n), n la cantidad de items
    unsigned int* support_inv_count;
    unsigned int* support_inv_size;

    /* se lee la BD
     * se almacenan los ítems únicos en unique_items y los soportes en unique_supports
     * se ignora el ítem con valor mayor a MAX_UNIQUE_ITEMS (retorno silencioso)
     * se almacena el valor máximo de los items en max_item y el valor máximo del soporte en max_support
     * se almacena la cantidad de transacciones en transaction_count.
     * se trunca la lectura de la BD si se intenta leer más de MAX_TRANSACTIONS transacciones (se emite un mensaje)
      * */
    transactions_count = 0;

    while (eof != NULL) {
        unsigned int capacity = 64;
	transactions[transactions_count].items = (unsigned int*) malloc(capacity * sizeof(unsigned int));
    	transactions[transactions_count].count = 0;
    	ptr = buffer;
    	while((*ptr) & 32)
        {
    	    item = 0;
    	    while((*ptr) & 16)
    	        item = item * 10 + (*ptr++) - 48;

    	    if((*ptr) & 32) ptr++;

	    if(item < MAX_UNIQUE_ITEMS)
	    {
	        if (transactions[transactions_count].count == capacity) {
	            capacity *= 2;
	            unsigned int *grown = realloc(transactions[transactions_count].items,
	                                          capacity * sizeof(unsigned int));
	            if (!grown) {
	                perror("Memory allocation error");
	                exit(EXIT_FAILURE);
	            }
	            transactions[transactions_count].items = grown;
	        }
    	        if(item > max_item)
    	        	max_item = item;

    	        if (unique_check[item] == 0)
    	        {
    	            unique_items[unique_item_count++] = item;
    	            unique_check[item] = 1;
    	        }

    	        unique_supports[item]++;
    	        if(unique_supports[item] > max_support)
    	           max_support = unique_supports[item];

    	        transactions[transactions_count].items[transactions[transactions_count].count++] = item;
    	    }
    	}

    	transactions[transactions_count].items = (unsigned int*) realloc (transactions[transactions_count].items, transactions[transactions_count].count * sizeof(unsigned int));

        // The last attribute of each transaction is considered the class label.
        if(transactions[transactions_count].count > 0)
        {
            unsigned int class_item = transactions[transactions_count].items[transactions[transactions_count].count - 1];
            if(class_item < MAX_UNIQUE_ITEMS && class_label_check[class_item] == 0)
            {
                class_label_check[class_item] = 1;
                class_labels[class_labels_count++] = class_item;
            }
        }

    	transactions_count++;
        if(transactions_count == MAX_TRANSACTIONS)
        {
            printf("Couldn't process all the transactions. Please modify the constant MAX_TRANSACTIONS.\n");
        	eof = NULL;
        }
        else eof = fgets(buffer, line_buffer_size, file);
    }

    free(buffer);

    uno_frecuentes = (UnoFrecuentes*) malloc(sizeof(UnoFrecuentes));
    uno_frecuentes->items = (unsigned int*) malloc(unique_item_count * sizeof(unsigned int));
    uno_frecuentes->items_support = (unsigned int*) malloc(unique_item_count * sizeof(unsigned int));
    support_inv = (unsigned int**) malloc((max_support + 1) * sizeof(unsigned int*));
    support_inv_count = (unsigned int*) calloc(max_support + 1, sizeof(unsigned int));
    support_inv_size = (unsigned int*) calloc(max_support + 1, sizeof(unsigned int));
    for(int i = ceil(min_support * transactions_count); i <= max_support; i++)
    {
    	support_inv[i] = (unsigned int*) malloc(100 * sizeof(unsigned int));
    	support_inv_size[i] = 100;
    }
    uno_frecuentes->items_count = 0;

    // se almacena para cada valor de soporte, mayor o igual al umbral de soporte, los ítems que comparten ese soporte
    unsigned int sup_temp;
    for(int i = 0; i < unique_item_count; i++)
    {
    	sup_temp = unique_supports[unique_items[i]];
    	if(((float) sup_temp / transactions_count) >= min_support)
    	{
    		if(support_inv_count[sup_temp] == support_inv_size[sup_temp])
    		{
    			support_inv[sup_temp] = (unsigned int*) realloc(support_inv[sup_temp], (support_inv_size[sup_temp] + 100) * sizeof(unsigned int));
		        support_inv_size[sup_temp] += 100;

    		}
    		support_inv[sup_temp][support_inv_count[sup_temp]++] = unique_items[i];
    	}
    }

    /*
     * Class-seeded ordering for direct CAR generation.
     * Class labels are placed first in the global 1-frequent order, while
     * non-class frequent items remain sorted by ascending support. The DFS will
     * be launched only from the class items, and non-class items will be used
     * only as extensions.
     */
    uno_frecuentes->map1_N = (unsigned int*) calloc((max_item + 1), sizeof(unsigned int));

    unsigned int min_support_abs = (unsigned int)ceil(min_support * transactions_count);

    // 1) Put frequent class labels first.
    for(unsigned int ci = 0; ci < class_labels_count; ci++)
    {
        unsigned int c = class_labels[ci];
        if(c <= max_item && unique_supports[c] >= min_support_abs)
        {
            uno_frecuentes->items[uno_frecuentes->items_count] = c;
            uno_frecuentes->map1_N[c] = uno_frecuentes->items_count + 1;
            uno_frecuentes->items_support[uno_frecuentes->items_count++] = unique_supports[c];
        }
    }

    first_non_class_freq_index = uno_frecuentes->items_count;

    // 2) Put frequent non-class items afterwards, sorted by ascending support.
    for(int i = min_support_abs; i <= max_support; i++)
    {
        if(support_inv_count[i] > 0)
            for(int j = 0; j < support_inv_count[i]; j++)
            {
                unsigned int it = support_inv[i][j];
                if(it < MAX_UNIQUE_ITEMS && class_label_check[it] != 0)
                    continue;
                uno_frecuentes->items[uno_frecuentes->items_count] = it;
                uno_frecuentes->map1_N[it] = uno_frecuentes->items_count + 1;
                uno_frecuentes->items_support[uno_frecuentes->items_count++] = i;
            }
    }

    uno_frecuentes->items = (unsigned int*) realloc(uno_frecuentes->items, uno_frecuentes->items_count * sizeof(unsigned int));
    uno_frecuentes->items_support = (unsigned int*) realloc(uno_frecuentes->items_support, uno_frecuentes->items_count * sizeof(unsigned int));

    // se inicializa la matriz que almacena las transacciones a nivel de bits
    b->btiItemsCountLastRow = transactions_count % 32;
    b->btiCountRow = (b->btiItemsCountLastRow == 0) ? transactions_count/32 : transactions_count/32 + 1;

    b->bti_data = (unsigned int*) calloc(uno_frecuentes->items_count * b->btiCountRow, sizeof(unsigned int));
    b->bti = (unsigned int**) malloc(uno_frecuentes->items_count * sizeof(unsigned int*));
    for(int i = 0; i < uno_frecuentes->items_count; i++)
        b->bti[i] = &b->bti_data[i * b->btiCountRow];

    b->btiCountColumns = uno_frecuentes->items_count;

    btiItem(fileName,b, uno_frecuentes->map1_N);

    // se libera espacio
    free(unique_check);
    free(unique_items);
    free(unique_supports);
    /*for(int i = ceil(min_support * transactions_count); i <= max_support; i++)
        free(support_inv[i]);*/
    free(support_inv);
    free(support_inv_count);
    free(support_inv_size);
    fclose(file);
}

// Verifica si un conjunto es subconjunto de otro
int is_subset(unsigned int* subset, int subset_count, unsigned int* superset, int superset_count) {
	int low = 0;
	for (int i = 0; i < subset_count; i++)
	{
	    int high = superset_count - 1;
	    int found = 0;
	    while (low <= high)
	    {
	       int mid = low + (high - low) / 2;
	       if(uno_frecuentes->map1_N[superset[mid]] == uno_frecuentes->map1_N[subset[i]])
	       {
	          found = 1;
	          low = mid + 1;
	          break;
	       }
	       if(uno_frecuentes->map1_N[superset[mid]] < uno_frecuentes->map1_N[subset[i]])
	           low = mid + 1;
	       else
	           high = mid - 1;
	    }

	    if (!found) return 0;
	}
	return 1;
}


static unsigned long long itemset_signature(const unsigned int* itemset, int count) {
    unsigned long long signature = 0;
    for (int i = 0; i < count; i++) {
        unsigned int mapped = uno_frecuentes->map1_N[itemset[i]];
        signature |= 1ULL << ((mapped * 11400714819323198485ULL) >> 58);
    }
    return signature;
}

// Exact maximality test. The 64-bit signature is only a rejection filter;
// every possible containment is confirmed by the exact subset test.
int is_maximal(unsigned int* itemset, int itemset_count) {
    unsigned long long signature = itemset_signature(itemset, itemset_count);
    exact_maximality_candidates++;
    for (unsigned int j = 0; j < maximal_store.count; j++) {
        Itemset* candidate = maximal_store.sets[j];
        if (candidate->size <= itemset_count)
            continue;
#ifndef DISABLE_SIGNATURE_FILTER
        if ((signature & candidate->signature) != signature)
            continue;
#endif
        exact_subset_tests++;
        if (is_subset(itemset, itemset_count, candidate->items, candidate->size))
            return 0;
    }
    return 1;
}

static Itemset* store_maximal(const unsigned int* itemset, int count, unsigned int support) {
    if (maximal_store.count == maximal_store.capacity) {
        unsigned int new_capacity = maximal_store.capacity ? maximal_store.capacity * 2 : 256;
        Itemset** grown = realloc(maximal_store.sets, new_capacity * sizeof(*grown));
        if (!grown) {
            perror("Memory allocation error");
            exit(EXIT_FAILURE);
        }
        maximal_store.sets = grown;
        maximal_store.capacity = new_capacity;
    }
    Itemset* stored = calloc(1, sizeof(*stored));
    if (!stored) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    stored->items = malloc((size_t)count * sizeof(unsigned int));
    if (!stored->items) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    memcpy(stored->items, itemset, (size_t)count * sizeof(unsigned int));
    stored->size = (unsigned int)count;
    stored->sup = support;
    stored->signature = itemset_signature(itemset, count);
    maximal_store.sets[maximal_store.count++] = stored;
    return stored;
}

void print_itemset(FILE* out, unsigned int* items, int count);
void update_stats(Bti* b, const BlockList* antecedent_block, unsigned int ant_len,
                  unsigned int class_item, unsigned int supp_rule,
                  unsigned int supp_antecedent, double confidence);
unsigned int calculate_itemset_block(Bti* b, unsigned int* itemset, int itemset_count, BlockList* out_block);
int is_class_label(unsigned int item);

/* Legacy all-item DFS is not part of this direct-CAR implementation.
 * This file implements only the class-seeded DFS requested for direct CAR generation.
 */






// Emits the direct CAR associated with a class-containing maximal pattern.
// The pattern has the form P = X union {class_item}; only X -> class_item is generated.
// No subrules X' -> class_item, with X' subset X, are generated.
void emit_direct_car_from_class_maximal(Bti* b, unsigned int* itemset, int itemset_count,
                                        unsigned int class_item, unsigned int supp_rule) {
    if (direct_rules_out == NULL || b == NULL || itemset_count <= 1)
        return;

    unsigned int* antecedent = malloc((size_t)(itemset_count - 1) * sizeof(unsigned int));
    if (!antecedent) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    int antecedent_count = 0;

    for (int i = 0; i < itemset_count; i++) {
        if (itemset[i] != class_item)
            antecedent[antecedent_count++] = itemset[i];
    }

    if (antecedent_count == 0) {
        free(antecedent);
        return;
    }

    BlockList antecedent_block = {NULL, 0};
    unsigned int antecedent_support = calculate_itemset_block(b, antecedent, antecedent_count, &antecedent_block);
    if (antecedent_support == 0) {
        free(antecedent_block.blocks);
        free(antecedent);
        return;
    }

    double confidence = (double)supp_rule / (double)antecedent_support;
    if (confidence + 1e-7 >= global_min_confidence) {
        double rule_support = (double)supp_rule / (double)transactions_count;
        print_itemset(direct_rules_out, antecedent, antecedent_count);
        fprintf(direct_rules_out, " -> {%u} : %u %.6f %.6f\n", class_item, supp_rule, rule_support, confidence);

        update_stats(b, &antecedent_block, (unsigned int)antecedent_count,
                     class_item, supp_rule, antecedent_support, confidence);
    }

    free(antecedent_block.blocks);
    free(antecedent);
}

// Recursive class-seeded DFS. current_itemset[0] is always the class seed.
// The traversal extends the seed only with non-class frequent items.
void find_class_seeded_direct_cars(Bti* b, unsigned int* current_itemset, int current_count,
        BlockList* current_block, int start, float min_support, unsigned int current_support,
        unsigned int transaction_count, unsigned int* maximal_total, unsigned int class_item) {

    BlockList new_block = {NULL, 0};
    unsigned int temp;
    unsigned int new_support = 0;
    unsigned int tail_pruning = 0;
    int has_frequent_superset = 0;

    for (int i = start; !tail_pruning && (i < uno_frecuentes->items_count); i++)
    {
        if (is_class_label(uno_frecuentes->items[i]))
            continue;

        current_itemset[current_count] = uno_frecuentes->items[i];

        new_support = 0;
        if((current_count + 1) == 2)
        {
            new_block.blocks = malloc(b->btiCountRow * sizeof(Block));
            unsigned int total_blocks = 0;

            for(unsigned int z = 0; z < b->btiCountRow; z++)
            {
                temp = b->bti[uno_frecuentes->map1_N[current_itemset[0]] - 1][z] &
                       b->bti[uno_frecuentes->map1_N[current_itemset[1]] - 1][z];
                if(temp > 0)
                {
                    new_block.blocks[total_blocks] = (Block){temp, z};
                    total_blocks++;
                }
                new_support += _mm_popcnt_u32(temp);
            }

            new_block.count = total_blocks;
        }
        else
        {
            new_block.blocks = malloc(current_block->count * sizeof(Block));
            unsigned int valid_count = 0;

            for(int z = 0; z < current_block->count; z++ )
            {
                temp = current_block->blocks[z].value &
                       b->bti[uno_frecuentes->map1_N[current_itemset[current_count]] - 1][current_block->blocks[z].number];
                if(temp > 0)
                {
                    new_support += _mm_popcnt_u32(temp);
                    new_block.blocks[valid_count] = (Block){temp, current_block->blocks[z].number};
                    valid_count++;
                }
            }
            new_block.count = valid_count;
        }

        if (new_support >= min_support)
        {
            if(new_support == current_support
#ifdef DISABLE_SUPPORT_EQUALITY
               && 0
#endif
              )
                tail_pruning = 1;

            has_frequent_superset = 1;
            find_class_seeded_direct_cars(b, current_itemset, current_count + 1, &new_block,
                                          i + 1, min_support, new_support,
                                          transaction_count, maximal_total, class_item);
            if(new_block.blocks != 0)
                free(new_block.blocks);
        }
        else if(new_block.blocks != 0)
            free(new_block.blocks);
    }

    if (!has_frequent_superset && is_maximal(current_itemset, current_count)) {
        store_maximal(current_itemset, current_count, current_support);
        (*maximal_total)++;

        // Direct rule output: P = X union {c} is rewritten as X -> c here.
        emit_direct_car_from_class_maximal(b, current_itemset, current_count, class_item, current_support);
    }
}

#ifdef GLOBAL_TWO_STAGE
/* Controlled baseline: mine the global MFI family with the same vertical
 * representation, ordering, support-equality pruning and maximality test.
 * Only after mining finishes are class-containing MFIs converted to direct
 * CARs.  Thus the compile-time switch changes the search strategy, not the
 * data path or rule semantics. */
void find_global_mfis(Bti* b, unsigned int* current_itemset, int current_count,
        BlockList* current_block, int start, float min_support,
        unsigned int current_support, unsigned int* maximal_total) {
    BlockList new_block = {NULL, 0};
    unsigned int temp, new_support = 0, tail_pruning = 0;
    int has_frequent_superset = 0;

    for (int i = start; !tail_pruning && i < (int)uno_frecuentes->items_count; i++) {
        current_itemset[current_count] = uno_frecuentes->items[i];
        new_support = 0;
        new_block.blocks = NULL;
        new_block.count = 0;

        if (current_count + 1 == 1) {
            new_support = uno_frecuentes->items_support[i];
        } else if (current_count + 1 == 2) {
            new_block.blocks = malloc((size_t)b->btiCountRow * sizeof(Block));
            if (!new_block.blocks && b->btiCountRow) { perror("Memory allocation error"); exit(EXIT_FAILURE); }
            for (unsigned int z = 0; z < b->btiCountRow; z++) {
                temp = b->bti[uno_frecuentes->map1_N[current_itemset[0]] - 1][z] &
                       b->bti[uno_frecuentes->map1_N[current_itemset[1]] - 1][z];
                if (temp) new_block.blocks[new_block.count++] = (Block){temp, z};
                new_support += _mm_popcnt_u32(temp);
            }
        } else {
            new_block.blocks = malloc((size_t)current_block->count * sizeof(Block));
            if (!new_block.blocks && current_block->count) { perror("Memory allocation error"); exit(EXIT_FAILURE); }
            for (unsigned int z = 0; z < current_block->count; z++) {
                temp = current_block->blocks[z].value &
                       b->bti[uno_frecuentes->map1_N[current_itemset[current_count]] - 1]
                             [current_block->blocks[z].number];
                if (temp) {
                    new_support += _mm_popcnt_u32(temp);
                    new_block.blocks[new_block.count++] = (Block){temp, current_block->blocks[z].number};
                }
            }
        }

        if (new_support >= min_support) {
            if (new_support == current_support
#ifdef DISABLE_SUPPORT_EQUALITY
                && 0
#endif
               ) tail_pruning = 1;
            has_frequent_superset = 1;
            find_global_mfis(b, current_itemset, current_count + 1, &new_block,
                             i + 1, min_support, new_support, maximal_total);
        }
        free(new_block.blocks);
    }

    if (current_count > 0 && !has_frequent_superset &&
        is_maximal(current_itemset, current_count)) {
        store_maximal(current_itemset, current_count, current_support);
        (*maximal_total)++;
    }
}

void find_global_then_direct_car_rules(float min_support, Bti* b) {
    unsigned int* current_itemset = malloc((size_t)uno_frecuentes->items_count * sizeof(unsigned int));
    if (!current_itemset) { perror("Memory allocation error"); exit(EXIT_FAILURE); }
    unsigned int maximal_total = 0;
    find_global_mfis(b, current_itemset, 0, NULL, 0, min_support,
                     transactions_count, &maximal_total);
    total_global_mfis = maximal_total;

    for (unsigned int i = 0; i < maximal_store.count; i++) {
        Itemset* m = maximal_store.sets[i];
        unsigned int class_item = 0, class_count = 0;
        for (unsigned int j = 0; j < m->size; j++)
            if (is_class_label(m->items[j])) { class_item = m->items[j]; class_count++; }
        if (class_count == 1) {
            total_maximals_global++;
            emit_direct_car_from_class_maximal(b, m->items, (int)m->size, class_item, m->sup);
        } else {
            total_nonclass_mfis++;
        }
    }
    free(current_itemset);
}
#endif

// Calcula el soporte de cualquier itemset usando la matriz binaria vertical.
unsigned int calculate_itemset_support(Bti* b, unsigned int* itemset, int itemset_count) {
    if (itemset_count <= 0)
        return 0;

    unsigned int first_index = uno_frecuentes->map1_N[itemset[0]];
    if (first_index == 0)
        return 0;

    if (itemset_count == 1)
        return uno_frecuentes->items_support[first_index - 1];

    unsigned int support = 0;
    for (unsigned int row = 0; row < b->btiCountRow; row++) {
        unsigned int temp = b->bti[first_index - 1][row];
        for (int i = 1; i < itemset_count && temp != 0; i++) {
            unsigned int mapped = uno_frecuentes->map1_N[itemset[i]];
            if (mapped == 0)
                return 0;
            temp &= b->bti[mapped - 1][row];
        }
        support += _mm_popcnt_u32(temp);
    }

    return support;
}

// Calcula los bloques verticales de un itemset para poder medir cobertura.
// Devuelve el soporte y deja los bloques no nulos en out_block.
unsigned int calculate_itemset_block(Bti* b, unsigned int* itemset, int itemset_count, BlockList* out_block) {
    out_block->blocks = NULL;
    out_block->count = 0;

    if (itemset_count <= 0)
        return 0;

    unsigned int first_index = uno_frecuentes->map1_N[itemset[0]];
    if (first_index == 0)
        return 0;

    out_block->blocks = (Block*) malloc(b->btiCountRow * sizeof(Block));
    if (!out_block->blocks) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }

    unsigned int support = 0;
    unsigned int valid_count = 0;

    for (unsigned int row = 0; row < b->btiCountRow; row++) {
        unsigned int temp = b->bti[first_index - 1][row];
        for (int i = 1; i < itemset_count && temp != 0; i++) {
            unsigned int mapped = uno_frecuentes->map1_N[itemset[i]];
            if (mapped == 0) {
                free(out_block->blocks);
                out_block->blocks = NULL;
                out_block->count = 0;
                return 0;
            }
            temp &= b->bti[mapped - 1][row];
        }

        if (temp != 0) {
            out_block->blocks[valid_count++] = (Block){temp, row};
            support += _mm_popcnt_u32(temp);
        }
    }

    out_block->count = valid_count;
    return support;
}

void print_itemset(FILE* out, unsigned int* items, int count) {
    fprintf(out, "{");
    for (int i = 0; i < count; i++) {
        fprintf(out, "%u", items[i]);
        if (i + 1 < count)
            fprintf(out, " ");
    }
    fprintf(out, "}");
}

int is_class_label(unsigned int item) {
    return (item < MAX_UNIQUE_ITEMS && class_label_check != NULL && class_label_check[item] != 0);
}

int class_index(unsigned int item) {
    for (unsigned int i = 0; i < class_labels_count; i++)
        if (class_labels[i] == item)
            return (int)i;
    return -1;
}

void init_stats(Bti* b) {
    memset(&stats, 0, sizeof(stats));
    stats.rows = b->btiCountRow;
    stats.covered_any = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    stats.covered_correct = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    stats.covered_by_class = (unsigned int**) calloc(class_labels_count, sizeof(unsigned int*));
    stats.rules_by_class = (unsigned long long*) calloc(class_labels_count, sizeof(unsigned long long));
    stats.conf_one_by_class = (unsigned long long*) calloc(class_labels_count, sizeof(unsigned long long));
    stats.sum_conf_by_class = (double*) calloc(class_labels_count, sizeof(double));
    stats.sum_support_by_class = (double*) calloc(class_labels_count, sizeof(double));
    stats.sum_len_by_class = (double*) calloc(class_labels_count, sizeof(double));

    if (!stats.covered_any || !stats.covered_correct || !stats.covered_by_class || !stats.rules_by_class ||
        !stats.conf_one_by_class || !stats.sum_conf_by_class ||
        !stats.sum_support_by_class || !stats.sum_len_by_class) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    for (unsigned int i = 0; i < class_labels_count; i++) {
        stats.covered_by_class[i] = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
        if (!stats.covered_by_class[i]) {
            perror("Memory allocation error");
            exit(EXIT_FAILURE);
        }
    }
}

void or_blocks(unsigned int* dest, const BlockList* block) {
    for (unsigned int i = 0; i < block->count; i++)
        dest[block->blocks[i].number] |= block->blocks[i].value;
}

void or_blocks_with_class(Bti* b, unsigned int* dest, const BlockList* block, unsigned int class_item) {
    unsigned int mapped = uno_frecuentes->map1_N[class_item];
    if (mapped == 0) return;
    unsigned int col = mapped - 1;

    for (unsigned int i = 0; i < block->count; i++) {
        unsigned int temp = block->blocks[i].value & b->bti[col][block->blocks[i].number];
        dest[block->blocks[i].number] |= temp;
    }
}

unsigned int count_bits_array(const unsigned int* arr, unsigned int rows) {
    unsigned int c = 0;
    for (unsigned int i = 0; i < rows; i++)
        c += _mm_popcnt_u32(arr[i]);
    return c;
}

void update_stats(Bti* b, const BlockList* antecedent_block, unsigned int ant_len,
                  unsigned int class_item, unsigned int supp_rule,
                  unsigned int supp_antecedent, double confidence) {
    double rel_support = (double)supp_rule / (double)transactions_count;
    int ci = class_index(class_item);

    stats.total_rules++;
    stats.sum_confidence += confidence;
    stats.sum_support_rel += rel_support;
    stats.sum_antecedent_len += (double)ant_len;
    if (fabs(confidence - 1.0) <= EPS_CONF_ONE)
        stats.conf_one_rules++;

    if (ci >= 0) {
        stats.rules_by_class[ci]++;
        stats.sum_conf_by_class[ci] += confidence;
        stats.sum_support_by_class[ci] += rel_support;
        stats.sum_len_by_class[ci] += (double)ant_len;
        if (fabs(confidence - 1.0) <= EPS_CONF_ONE)
            stats.conf_one_by_class[ci]++;
        or_blocks(stats.covered_by_class[ci], antecedent_block);
    }

    (void)supp_antecedent;
    or_blocks(stats.covered_any, antecedent_block);
    or_blocks_with_class(b, stats.covered_correct, antecedent_block, class_item);
    stats.total_rule_activations += supp_antecedent;
}

/* Legacy post-processing rule generation removed.
 * Rules are emitted directly by emit_direct_car_from_class_maximal() inside the DFS.
 */


void write_summary(const char* filename, Bti* b, double min_support_rel, double min_confidence, double runtime_ms) {
    FILE* f = fopen(filename, "w");
    if (!f) {
        perror("Error opening summary file");
        exit(EXIT_FAILURE);
    }

    unsigned int covered_any_count = count_bits_array(stats.covered_any, stats.rows);
    unsigned int covered_correct_count = count_bits_array(stats.covered_correct, stats.rows);
    unsigned int *conflict = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    unsigned int *incorrect = (unsigned int*) calloc(stats.rows, sizeof(unsigned int));
    if (!conflict || !incorrect) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    for (unsigned int i = 0; i < class_labels_count; i++)
        for (unsigned int j = i + 1; j < class_labels_count; j++)
            for (unsigned int r = 0; r < stats.rows; r++)
                conflict[r] |= stats.covered_by_class[i][r] & stats.covered_by_class[j][r];
    for (unsigned int r = 0; r < stats.rows; r++)
        incorrect[r] = stats.covered_any[r] & ~stats.covered_correct[r];
    unsigned int conflict_count = count_bits_array(conflict, stats.rows);
    unsigned int incorrect_count = count_bits_array(incorrect, stats.rows);
    unsigned int correct_only_count = 0, incorrect_only_count = 0;
    unsigned int correct_incorrect_conflict_count = 0, uncovered_count = 0;
    for (unsigned int t = 0; t < transactions_count; t++) {
        unsigned int row = t / 32U, mask = 1U << (t % 32U);
        unsigned int true_class = transactions[t].items[transactions[t].count - 1];
        int correct_active = 0, wrong_active = 0;
        for (unsigned int ci = 0; ci < class_labels_count; ci++) {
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

#ifdef GLOBAL_TWO_STAGE
    fprintf(f, "method,Global-MFI-CT-plus-filter-plus-DirectCAR\n");
#else
    fprintf(f, "method,MFI-CT-CAR\n");
#endif
    fprintf(f, "transactions,%u\n", transactions_count);
    fprintf(f, "min_support_rel,%.8f\n", min_support_rel);
    fprintf(f, "min_confidence,%.8f\n", min_confidence);
    fprintf(f, "frequent_class_items,%u\n", first_non_class_freq_index);
    fprintf(f, "frequent_non_class_items,%u\n", uno_frecuentes->items_count - first_non_class_freq_index);
    fprintf(f, "frequent_items_including_classes,%u\n", uno_frecuentes->items_count);
    fprintf(f, "total_class_containing_maximal_patterns,%llu\n", total_maximals_global);
#ifdef GLOBAL_TWO_STAGE
    fprintf(f, "total_global_mfis,%llu\n", total_global_mfis);
    fprintf(f, "discarded_nonclass_mfis,%llu\n", total_nonclass_mfis);
#endif
    fprintf(f, "maximality_candidates,%llu\n", exact_maximality_candidates);
    fprintf(f, "exact_subset_tests,%llu\n", exact_subset_tests);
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
    fprintf(f, "coverage_incorrect_any_ratio,%.8f\n", (double)incorrect_count / transactions_count);
    fprintf(f, "coverage_conflict_ratio,%.8f\n", (double)conflict_count / transactions_count);
    fprintf(f, "coverage_correct_only_ratio,%.8f\n", (double)correct_only_count / transactions_count);
    fprintf(f, "coverage_incorrect_only_ratio,%.8f\n", (double)incorrect_only_count / transactions_count);
    fprintf(f, "coverage_correct_incorrect_conflict_ratio,%.8f\n", (double)correct_incorrect_conflict_count / transactions_count);
    fprintf(f, "coverage_uncovered_ratio,%.8f\n", (double)uncovered_count / transactions_count);
    fprintf(f, "avg_rule_activations_per_transaction,%.8f\n", (double)stats.total_rule_activations / transactions_count);
    fprintf(f, "runtime_ms,%.6f\n", runtime_ms);

    fprintf(f, "\nclass,rules,conf_one_rules,conf_one_ratio,avg_confidence,avg_support_rel,avg_antecedent_length,class_correct_coverage\n");
    for (unsigned int i = 0; i < class_labels_count; i++) {
        unsigned long long n = stats.rules_by_class[i];
        unsigned int mapped = uno_frecuentes->map1_N[class_labels[i]];
        unsigned int class_total = 0, class_covered = 0;
        for (unsigned int t = 0; t < transactions_count; t++)
            if (transactions[t].items[transactions[t].count - 1] == class_labels[i]) class_total++;
        if (mapped > 0) {
            for (unsigned int r = 0; r < stats.rows; r++)
                class_covered += _mm_popcnt_u32(stats.covered_by_class[i][r] & b->bti[mapped - 1][r]);
        }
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

// Main procedure: class-seeded DFS and direct rule output.
// This does not mine all MFIs and then generate rules afterwards. Instead, each
// DFS traversal starts from one class item, and a CAR is emitted as soon as a
// class-containing maximal pattern is confirmed.
void find_class_seeded_direct_car_rules(float min_support, Bti* b, unsigned int transaction_count) {
    unsigned int* current_itemset = malloc((size_t)uno_frecuentes->items_count * sizeof(unsigned int));
    if (!current_itemset) {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    maximal_store.sets = NULL;
    maximal_store.count = 0;
    maximal_store.capacity = 0;

    unsigned int maximalTotal = 0;

    for(unsigned int ci = 0; ci < class_labels_count; ci++)
    {
        unsigned int c = class_labels[ci];
        unsigned int mapped = (c < MAX_UNIQUE_ITEMS) ? uno_frecuentes->map1_N[c] : 0;

        if(mapped == 0)
        {
            printf("Warning: class %u is not frequent under min_support; no rules for this class can be generated.\n", c);
            continue;
        }

        current_itemset[0] = c;
        unsigned int class_support = uno_frecuentes->items_support[mapped - 1];

        find_class_seeded_direct_cars(b, current_itemset, 1, NULL,
                                      first_non_class_freq_index, min_support,
                                      class_support, transaction_count,
                                      &maximalTotal, c);
    }

    total_maximals_global = maximalTotal;
    printf("Total class-containing maximals %d\n", maximalTotal);
    free(current_itemset);
}

int main(int argc, char *argv[]) {
	struct timespec total_start, total_end, mining_start, mining_end;
	clock_gettime(CLOCK_MONOTONIC, &total_start);
	if (argc != 3 && argc != 4) {
        fprintf(stderr, "Usage: %s <filename> <min_support> [min_confidence]\n", argv[0]);
        return EXIT_FAILURE;
    }

    transactions = (Transaction*) malloc (MAX_TRANSACTIONS * sizeof(Transaction));



    Bti* b = (Bti*) malloc(sizeof(Bti));

    const char *filename = argv[1];
    float min_support = atof(argv[2]);
    float min_confidence = (argc == 4) ? atof(argv[3]) : 0.0f;

    if (min_support < 0 || min_support > 1) {
        fprintf(stderr, "Min support must be between 0 and 1\n");
        return EXIT_FAILURE;
    }

    if (min_confidence < 0 || min_confidence > 1) {
        fprintf(stderr, "Min confidence must be between 0 and 1\n");
        return EXIT_FAILURE;
    }

    FILE * ficheroSalida = 0;
#ifdef GLOBAL_TWO_STAGE
    ficheroSalida = fopen("Global_MFI_CT_DirectCAR_Out.txt","w");
#else
    ficheroSalida = fopen("MFI_CTOut.txt","w");
#endif

    double min_support_rel_original = min_support;
    read_transactions(filename, min_support, b);
    init_stats(b);
    min_support = min_support * transactions_count;

    /* Measure the time required to obtain the final set of class association rules.
       Rules are emitted directly during the class-seeded DFS traversal; there is
       no post-processing phase that generates subrules from already mined MFIs. */
    clock_gettime(CLOCK_MONOTONIC, &mining_start);

#ifdef GLOBAL_TWO_STAGE
    fprintf(ficheroSalida, "Direct class association rules after global MFI mining and class filtering\n");
#else
    fprintf(ficheroSalida, "Direct class association rules from class-seeded maximal patterns\n");
#endif
    fprintf(ficheroSalida, "Class labels are the last attribute of each transaction.\n");
    fprintf(ficheroSalida, "Format: antecedent -> class : support_count support confidence\n");

    direct_rules_out = ficheroSalida;
    global_min_confidence = min_confidence;

#ifdef GLOBAL_TWO_STAGE
    find_global_then_direct_car_rules(min_support, b);
#else
    find_class_seeded_direct_car_rules(min_support, b, transactions_count);
#endif

    fprintf(ficheroSalida, "Total class association rules: %llu\n", stats.total_rules);

    clock_gettime(CLOCK_MONOTONIC, &mining_end);
    double car_millisecs = elapsed_ms(&mining_start, &mining_end);
#ifdef GLOBAL_TWO_STAGE
    write_summary("Global_MFI_CT_DirectCAR_Summary.txt", b, min_support_rel_original, min_confidence, car_millisecs);
#else
    write_summary("MFI_DirectCAR_Summary.txt", b, min_support_rel_original, min_confidence, car_millisecs);
#endif

    printf("Total MFI-DirectCAR rules generated: %llu\n", stats.total_rules);
    printf("Confidence=1 rules: %llu\n", stats.conf_one_rules);
    printf("Avg confidence: %.6f\n", stats.total_rules ? stats.sum_confidence / stats.total_rules : 0.0);
    printf("Avg support: %.6f\n", stats.total_rules ? stats.sum_support_rel / stats.total_rules : 0.0);
    printf("Avg antecedent length: %.6f\n", stats.total_rules ? stats.sum_antecedent_len / stats.total_rules : 0.0);
    printf("Coverage any: %.6f\n", (double)count_bits_array(stats.covered_any, stats.rows) / transactions_count);
    printf("Coverage correct: %.6f\n", (double)count_bits_array(stats.covered_correct, stats.rows) / transactions_count);
#ifdef GLOBAL_TWO_STAGE
    printf("Global MFIs: %llu; discarded non-class MFIs: %llu\n", total_global_mfis, total_nonclass_mfis);
    printf("Output files: Global_MFI_CT_DirectCAR_Out.txt, Global_MFI_CT_DirectCAR_Summary.txt\n");
#else
    printf("Output files: MFI_CTOut.txt, MFI_DirectCAR_Summary.txt\n");
#endif
    printf("Time to obtain final class association rules: %.3f ms\n", car_millisecs);

    for (unsigned int i = 0; i < maximal_store.count; i++) {
        free(maximal_store.sets[i]->items);
        free(maximal_store.sets[i]);
    }
    free(maximal_store.sets);


    free(uno_frecuentes->items);
    free(uno_frecuentes->items_support);
    free(uno_frecuentes->map1_N);
    free(uno_frecuentes);

    free(class_label_check);
    free(class_labels);

    free(stats.covered_any);
    free(stats.covered_correct);
    for (unsigned int i = 0; i < class_labels_count; i++) free(stats.covered_by_class[i]);
    free(stats.covered_by_class);
    free(stats.rules_by_class);
    free(stats.conf_one_by_class);
    free(stats.sum_conf_by_class);
    free(stats.sum_support_by_class);
    free(stats.sum_len_by_class);

    free(b->bti_data);
    free(b->bti);
    free(b);

    for(unsigned int i = 0; i < transactions_count; i++)
       free(transactions[i].items);
    free(transactions);

    clock_gettime(CLOCK_MONOTONIC, &total_end);
    int milisecs = (int)llround(elapsed_ms(&total_start, &total_end));
    printf( "The search took ,\t %d sec, %d millisec\n", milisecs / 1000, milisecs % 1000 );
    fclose(ficheroSalida);


    return EXIT_SUCCESS;
}
