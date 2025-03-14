#ifndef MERGE_H
#define MERGE_H
#include "merge-interface.h"
#include "ll-merge.h"
#include "strbuf.h"
#include "merge-interface.h"
#include "unpack-trees.h"

struct repository;
struct commit;
struct commit_list;
struct object_id;
struct tree;

/* Handle "already up-to-date/fast-forward/trivial-merge/more-than-two-heads
 * Return LL_MERGE_UNRESOLVED_CONFLICT if none of these match, ie, the full
 * merge strategy should be used.
 * Return appropriate ll_merge_result for the other cases.
 */
enum ll_merge_result merge_common_scenarios(
	const struct merge_options_common *opt,
	struct merge_xopts_common *xc,
	struct commit *head_commit,
	struct commit_list *remoteheads,
	struct commit *common_ancestor,
	struct commit *base);
enum ll_merge_result merge_common_scenarios_multibase(
	const struct merge_options_common *opt,
	struct merge_xopts_common *xc,
	struct commit *head_commit,
	struct commit_list *remoteheads,
	struct commit_list *bases);

void merge_options_common_config(struct merge_options_common *opt);

void merge_xopts_common_config(struct merge_xopts_common *xopt);

/* return -1 for error, 0 for not processed, 1 for processed */
int parse_merge_common_opt(struct merge_xopts_common *opt, const char *s);

enum ll_merge_result merge_trees(
				  struct merge_options_common *oc,
				  merge_fn_t merge_entry,
				  void *unpack_data,
				  unsigned query,
				  unsigned num_trees,
				  struct tree *trees[]);

struct commit_list **append_parent(struct repository *r,
					  struct commit_list **tail,
					  const struct object_id *oid);
void append_merge_parents(struct repository *r,
				 struct commit_list **tail);
struct commit_list * write_merge_heads(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads) __attribute__((warn_unused_result));
struct commit_list * write_merge_state(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	int add_nl) __attribute__((warn_unused_result));
#endif
