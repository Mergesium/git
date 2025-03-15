#ifndef MERGE_COUNT_H
#define MERGE_COUNT_H

struct commit;
struct repository;
struct merge_count_slab;

#define MCDATA_CHUNK_HEADER_SIZE 0 * sizeof(uint32_t)
#define SIZEOF_MERGE_COUNT_ONDISK (2*sizeof(uint32_t))

void init_merge_counts(struct merge_count_slab *slab);

void *get_merge_count_data(struct repository *r,
	struct commit *c);

struct merge_count *compute_merge_count(
	struct repository *r,
	struct commit *c,
	unsigned *computed);
#endif
