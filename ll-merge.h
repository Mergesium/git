/*
 * Low level 3-way in-core file merge.
 */

#ifndef LL_MERGE_H
#define LL_MERGE_H

#include "xdiff/xdiff.h"

/**
 *
 * Calling sequence:
 * ----------------
 *
 * - Prepare a `struct ll_merge_options` to record options.
 *   If you have no special requests, skip this and pass `NULL`
 *   as the `opts` parameter to use the default options.
 *
 * - Allocate an mmbuffer_t variable for the result.
 *
 * - Allocate and fill variables with the file's original content
 *   and two modified versions (using `read_mmfile`, for example).
 *
 * - Call `ll_merge()`.
 *
 * - Read the merged content from `result_buf.ptr` and `result_buf.size`.
 *
 * - Release buffers when finished.  A simple
 *   `free(ancestor.ptr); free(ours.ptr); free(theirs.ptr);
 *   free(result_buf.ptr);` will do.
 *
 * If the modifications do not merge cleanly, `ll_merge` will return a
 * nonzero value and `result_buf` will generally include a description of
 * the conflict bracketed by markers such as the traditional `<<<<<<<`
 * and `>>>>>>>`.
 *
 * The `ancestor_label`, `our_label`, and `their_label` parameters are
 * used to label the different sides of a conflict if the merge driver
 * supports this.
 */


struct index_state;

/**
 * This describes the set of options the calling program wants to affect
 * the operation of a low-level (single file) merge.
 */
struct ll_merge_options {

	/**
	 * Behave as though this were part of a merge between common ancestors in
	 * a recursive merge (merges of binary files may need to be handled
	 * differently in such cases, for example). If a helper program is
	 * specified by the `[merge "<driver>"] recursive` configuration, it will
	 * be used.
	 */
	unsigned virtual_ancestor : 1;

	/**
	 * Resolve local conflicts automatically in favor of one side or the other
	 * (as in 'git merge-file' `--ours`/`--theirs`/`--union`).  Can be `0`,
	 * `XDL_MERGE_FAVOR_OURS`, `XDL_MERGE_FAVOR_THEIRS`,
	 * or `XDL_MERGE_FAVOR_UNION`.
	 */
	unsigned variant : 2;

	/**
	 * Resmudge and clean the "base", "theirs" and "ours" files before merging.
	 * Use this when the merge is likely to have overlapped with a change in
	 * smudge/clean or end-of-line normalization rules.
	 */
	unsigned renormalize : 1;

	/**
	 * Increase the length of conflict markers so that nested conflicts
	 * can be differentiated.
	 */
	unsigned extra_marker_size;

	/* Extra xpparam_t flags as defined in xdiff/xdiff.h. */
	long xdl_opts;

	/* merge simplification level as defined in xdiff/xdiff.h
	 * except 0 means "use ll-merge.c default" which is ZEALOUS.
	 * consequently, the XDL_MERGE_MINIMAL cannot be selected this way.
	 */
	int xdl_merge_level;

	/* Labels used for conflict markers
	 * see diff.h
	 */
	const char * labels[XMP_MAX_LABELS];
};

/**
 * @brief Possible outcomes of a low-level merge.
 *
 */
enum ll_merge_result {
	/* merge refused because it would overwrite worktree change */
	LL_MERGE_EEXIST = -2,
	/* Transient error like OOM */
	LL_MERGE_ERROR = -1,
	/* already up to date */
	LL_MERGE_UPTODATE,
	/* caller should advance the branch. Fast Forward is available */
	LL_MERGE_OK_FF = 1,
	/* OK, merge was done by external command.
	 * Nothing more to do, nothing more to report.
	 */
	LL_MERGE_OK_EXTERNAL = 2,
	LL_MERGE_OK = XDL_MERGE_OK,
	LL_MERGE_CONFLICTS_UNRESOLVED = XDL_MERGE_CONFLICTS_UNRESOLVED,
	/* It's probably user mergeable, I have no fitting handler */
	LL_MERGE_UNSUPPORTED,
	/* Histories are unrelated, allow_unrelated_histories not set */
	LL_MERGE_UNRELATED,
	/* Fast-forward-only was requested, but is not possible */
	LL_MERGE_CANT_FASTFORWARD,
	/* Early fail (eg, guided strategy), uses stage 7 to handle conflicts */
	LL_MERGE_REQUIRES_INDEX_V5,
	/* EINVAL Invalid arguments; merge cannot be considered */
	LL_MERGE_EINVAL,
};

/*
 * Convert ll_merge_result into the "clean" status used most
 * everywhere, to mean 1 = success, clean merge, 0 = conflicts
 * <0 transient error
 *
 * LL_MERGE_OK_FF will return error because it means FF is
 * available, but not done (FF is done in try_merge_strategy,
 * not in the strategy itself). It is returned only by the
 * wrapers, which require merge_options_common to calculate it,
 * and the wrapper should only be called by try_merge_strategy.
 * Thus, it's safe to assert (ms != LL_MERGE_OK_FF) everywhere
 * but try_merge_strategy
 */
#define ll_result_tristate(ms) ((ms) <= LL_MERGE_ERROR ? -1 : \
	(ms) < LL_MERGE_CONFLICTS_UNRESOLVED ? 1 : 0)

#define ll_result_from_clean(clean) ((clean) > 0 ? LL_MERGE_OK : \
		(clean) < 0 ? LL_MERGE_ERROR : LL_MERGE_CONFLICTS_UNRESOLVED)

/**
 * Perform a three-way single-file merge in core.  This is a thin wrapper
 * around `xdl_merge` that takes the path and any merge backend specified in
 * `.gitattributes` or `.git/info/attributes` into account.
 * Returns 0 for a clean merge.
 */
enum ll_merge_result ll_merge(mmbuffer_t *result_buf,
	     const char *path,
	     mmfile_t *ancestor,
	     mmfile_t *ours,
	     mmfile_t *theirs,
	     struct index_state *istate,
	     const struct ll_merge_options *opts);

int ll_merge_marker_size(struct index_state *istate, const char *path);
void reset_merge_attributes(void);

#endif
