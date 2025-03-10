#ifndef MERGE_ORT_WRAPPERS_H
#define MERGE_ORT_WRAPPERS_H

struct buffered_out;

/*
 * rename-detecting three-way merge, no recursion.
 * Wrapper mimicking the old merge_trees() function.
 */
int merge_ort_nonrecursive(struct merge_options *opt,
			   struct tree *head,
			   struct tree *merge,
			   struct tree *common);

/*
 * rename-detecting three-way merge with recursive ancestor consolidation.
 * Wrapper mimicking the old merge_recursive() function.
 */
int merge_ort_recursive(struct merge_options *opt,
			struct commit *h1,
			struct commit *h2,
			struct commit_list *ancestors,
			struct commit **result);

/*
 * Wrapper around merge_ort_recursive()
 * does fast forward merge and parses xopts into struct merge_options
 */
enum ll_merge_result merge_ort_wrap(
			const struct merge_options_common *oc,
			struct merge_xopts_common *xc,
		    struct commit *head_commit,
		    struct commit_list *remoteheads,
			struct commit_list **bases);

#endif
