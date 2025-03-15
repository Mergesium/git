#include "cache.h"
#include "commit-reach.h"
#include "ll-merge.h"
#include "merge.h"
#include "merge-ort.h"
#include "merge-ort-wrappers.h"

#include "commit.h"

int ort_unclean(struct merge_options *opt, struct tree *head)
{
	/* Sanity check on repo state; index must match head */
	struct strbuf sb = STRBUF_INIT;

	if (head && repo_index_has_changes(opt->repo, head, &sb)) {
		fprintf(stderr, _("Your local changes to the following files would be overwritten by merge:\n  %s"),
		    sb.buf);
		strbuf_release(&sb);
		return -1;
	}

	return 0;
}

int merge_ort_nonrecursive(struct merge_options *opt,
			   struct tree *head,
			   struct tree *merge,
			   struct tree *merge_base)
{
	struct merge_ort_result result;

	if (ort_unclean(opt, head))
		return -1;

	if (oideq(&merge_base->object.oid, &merge->object.oid)) {
		printf_ln(_("Already up to date."));
		return 1;
	}

	memset(&result, 0, sizeof(result));
	merge_incore_nonrecursive(opt, merge_base, head, merge, &result);
	merge_switch_to_result(opt, head, &result, 1, 1);

	return result.clean;
}

int merge_ort_recursive(struct merge_options *opt,
			struct commit *side1,
			struct commit *side2,
			struct commit_list *common,
			struct commit **result)
{
	struct tree *head;
	struct merge_ort_result tmp;
	struct commit_list *merge_bases = NULL;

	head = repo_get_commit_tree(opt->repo, side1);
	if (ort_unclean(opt, head))
		return -1;

	for (struct commit_list *j = common; j; j = j->next)
		commit_list_insert(j->item, &merge_bases);

	memset(&tmp, 0, sizeof(tmp));
	merge_incore_recursive(opt, merge_bases, side1, side2, &tmp);
	merge_switch_to_result(opt, head, &tmp, 1, 1);

	return tmp.clean;
}

enum ll_merge_result merge_ort_wrap(
			const struct merge_options_common *oc,
			struct merge_xopts_common *xc,
		    struct commit *head_commit,
		    struct commit_list *remoteheads,
			struct commit_list **bases)
{
	struct commit *branch = NULL;

	if (remoteheads && !remoteheads->next) {
		branch = remoteheads->item;
		*bases = repo_get_merge_bases(oc->repo, head_commit, branch);
	}

	struct merge_options opt = {
		.xc = xc,
	};

	xc->option_link	= oc->option_link;

	assert(remoteheads);
	assert(!remoteheads->next);

	init_merge_recursive_options(&opt, oc, xc);

	enum ll_merge_result common_res =
		merge_common_scenarios_multibase(oc, opt.xc, head_commit, remoteheads, *bases);
	if (common_res != LL_MERGE_CONFLICTS_UNRESOLVED)
		return common_res;

	/* Arguments and their derivatives */
	opt.branch1 = oc->head_label;
	opt.branch2 = merge_remote_util(branch)->name;

	struct commit_list *rev_bases =
		reverse_commit_list(copy_commit_list(*bases));

	struct merge_ort_result tmp;
	struct tree *head = repo_get_commit_tree(opt.repo, head_commit);
	if (ort_unclean(&opt, head))
		return -1;
	memset(&tmp, 0, sizeof(tmp));
	merge_incore_recursive(&opt, rev_bases, head_commit, branch, &tmp);
	merge_switch_to_result(&opt, head, &tmp, 1, 1);

	return ll_result_from_clean(tmp.clean);
}
