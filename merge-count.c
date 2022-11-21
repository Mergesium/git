#include "git-compat-util.h"
#include "merge-count.h"
#include "commit-graph.h"
#include "commit.h"
#include "commit-reach.h"
#include "merge.h"

implement_static_commit_slab(merge_count_slab, void *);

static int load_merge_count_from_graph(
					struct repository *r,
					void **at,
					struct commit *c)
{
	uint32_t lex_pos, index;
	uint32_t graph_pos = commit_graph_position(r, c);
	struct commit_graph *g = r->objects->commit_graph;

	while (graph_pos < g->num_commits_in_base)
		g = g->base_graph;

	/* The commit graph commit 'c' lives in doesn't carry Merge Counts. */
	if (!g->chunk_mc_indexes)
		return 0;

	lex_pos = graph_pos - g->num_commits_in_base;

	assert(g->chunk_mc_indexes);
	if (lex_pos > 0)
		index = get_be32(g->chunk_mc_indexes + sizeof(uint32_t) * (lex_pos - 1));
	else
		index = 0;

	uint32_t * count_data_ptr = (uint32_t *)(g->chunk_mc_data +
			MCDATA_CHUNK_HEADER_SIZE +
			SIZEOF_MERGE_COUNT_ONDISK * (uint64_t)(index));

	*at = count_data_ptr;
	return 1;
}

void init_merge_counts(struct merge_count_slab *slab)
{
	init_merge_count_slab(slab);
}

void *get_merge_count_data(struct repository *r,
						 struct commit *c)
{
	if (!r->merge_count_slab.slab_size)
		return NULL;

	void **count_at = merge_count_slab_at(&r->merge_count_slab, c);
	assert(count_at);
	if (!*count_at) {
		load_commit_graph_info(r, c);
		if (commit_graph_position(r, c) != COMMIT_NOT_FROM_GRAPH)
			if (!load_merge_count_from_graph(r, count_at, c))
				return NULL;
	}
	return *count_at;
}

struct merge_count *compute_merge_count(
		struct repository *r,
		struct commit *c,
		unsigned *computed)
{
	unsigned i;

	/* ensure commit is parsed so we have parent information */
	repo_parse_commit(r, c);

	unsigned num_merged_edges = c->parents ? commit_list_count(c->parents->next) : 0;
	*computed = num_merged_edges;

	i = 0;
	if (num_merged_edges) {
		struct merge_count *mc = xmalloc(num_merged_edges * sizeof(*mc));
		for (struct commit_list *b = c->parents->next; b; b = b->next, ++i) {
			struct merge_insight mi = {
				.format = HISTORICAL,
			};
			init_merge_insight(&mi);

			struct commit *base = NULL;
			struct commit *ca = repo_get_merge_pivots(r,
						c->parents->item,
						b->item,
						&base,
						&mi);

			mc[i].gen = mi.pivots[P_PREVMERGE].count;
			mc[i].prev_merge = base ?
				list_first_entry(&mi.pivots[P_PREVMERGE].list, struct commit_tuple, list)->at :
				ca;
			free_merge_insight(&mi);
		}
		return mc;
	}
	return NULL;
}
