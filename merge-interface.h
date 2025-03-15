#ifndef MERGE_INTERFACE_H
#define MERGE_INTERFACE_H

#include "buffered-out.h"
#include "xdiff-interface.h"

enum ff_type {
	FF_NO,
	FF_ALLOW,
	FF_ONLY
};

struct commit;
struct commit_list;
struct repository;
struct strbuf;

struct merge_xopts_common {
	/* xdiff-related options (patience, ignore whitespace, ours/theirs) */
	long xdl_opts;
	#define DEFAULT_MERGE_RENORMALIZE 0
	unsigned renormalize : 1;
	enum {
		MERGE_VARIANT_NORMAL = XDL_MERGE_FAVOR_NONE,
		MERGE_VARIANT_OURS = XDL_MERGE_FAVOR_OURS,
		MERGE_VARIANT_THEIRS = XDL_MERGE_FAVOR_THEIRS,
	} variant : 2;

    enum {
		MERGE_CONFLICT_LABELS_NONE,
		MERGE_CONFLICT_LABELS_BASIC,
		MERGE_CONFLICT_LABELS_EXACT,
		MERGE_CONFLICT_LABELS_TAGS,
    } conflictLabels : 2;

	char const *subtree_shift;

	/* When not-NULL, a link placeholder commit is used, meant to be used
	 * will git replace to join the merged history into the main branch.
	 */
	const char *option_link;
};
#define MERGE_XOPTS_COMMON_INIT { 0 }

struct merge_options_common {
	struct repository *repo;

	/* console output related options */
    struct buffered_out bo;

	/* miscellaneous control options */
	unsigned overwrite_ignore : 1;
	signed allow_unrelated_histories : 2; /* -1 = auto, 0 = no, 1 = yes */
	unsigned option_commit : 1;
	unsigned show_progress : 1;
	unsigned subtree_shift : 1;
	enum ff_type fast_forward : 2;


	/* When not-NULL, a link placeholder commit is used, meant to be used
	 * will git replace to join the merged history into the main branch.
	 */
	const char *option_link;

	/* pointer to trivial merge handler, if it should be attempted
	 * before the merge strategy starts, or NULL none.
	 */
	int (*merge_trivial)(struct commit *base,
		struct commit *head,
		struct commit_list *remoteheads);
	char const *head_label;

	/* TODO: refactor these to use struct merge_strategy */
	size_t xopts_nr;
	const char ** xopts;

	struct strbuf *merge_msg;

	/* GPG signature ID */
	const char *sign_commit;

	/* If called from rebase, this will be the merge commit which is rebased.
	 * Otherwise, it will be NULL.
	 */
	struct commit *rebase_head;

	/* State - merge strategies may modify fields below */
	/* Blobs found to be missing from the local ODB are noted here and fetched
	 * all together in one promisor_remote_get_direct call (one round trip
	 * to server)
	 */
	struct oid_array missing_objects;
};
#define MERGE_OPTIONS_COMMON_INIT {.repo = the_repository, .show_progress = 0, }

#endif
