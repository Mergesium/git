#ifndef MERGE_H
#define MERGE_H
#include "merge-interface.h"
#include "ll-merge.h"
#include "strbuf.h"
#include "merge-interface.h"
#include "unpack-trees.h"
#include "commit-slab-decl.h"
#include "describe.h"

struct repository;
struct commit;
struct commit_list;
struct object_id;
struct tree;
struct commit_tuple;

define_shared_commit_slab(topic, unsigned int);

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

struct option;
int option_parse_link(const struct option *opt,
			     const char *arg, int unset);

typedef const char * (*merge_graph_labelling_fn_t)(
	struct commit *head,
	void * cb_data);

typedef int (*merge_graph_inclusion_fn_t)(
	struct commit *head,
	void * cb_data);

/* Remember to update object flag allocation in object.h */
#define HISTLINK	(1u<<15)
#define PARENT1		(1u<<16)
#define PARENT2		(1u<<17)
#define STALE		(1u<<18)
#define DRAFT		STALE
#define RESULT		(1u<<19)
#define OTHERTOPIC	(1u<<20)
#define HISTORICAL	(1u<<21)
#define DRAFTDONE	(1u<<22)
#define MAYSCAN		(1u<<23)
#define SUBTOPIC	(1u<<24)

#define SIGNIFICANT		(1u<<26)

enum merge_graph_format {
	/*
	 * OFF = show no graph at all
	 */
	MERGE_GRAPH_OFF = 0,
	/*
	 * purpose = show commits which illuminate the purpose of the merge.
	 * 		This includes the changes that the branch owner intends to have
	 * 		considered for inclusion in the HEAD, and which are his own work.
	 * 		However, where the branch owner merged other topics into his
	 * 		branch, those topics are not expanded; they are merely listed as
	 *		a single merge commit along the branch history.
	 *
	 *		This format would answer the question:
	 *		"What does this collaborator propose?"
	 *
	 *		This format is intended to be useful to individual developers.
	 *
	 * Note that since the other merged topics are not expanded, this does
	 * not show the full effect of the merge.
	 */
	MERGE_GRAPH_PURPOSE = RESULT,
	/*
	 * effect = show effect that the merge has on the HEAD branch.
	 *		This is similar to "purpose", but includes list of changes in
	 *		topics adopted by the branch's owner by merging them into his own
	 *		branch.
	 *
	 *		This format would answer the question:
	 *		"What is the full effect of the merge?" or,
	 *		"What changes does the merge make?"
	 *
	 *		This format is intended to be useful to developers, team leaders.
	 */
	MERGE_GRAPH_EFFECT = RESULT | OTHERTOPIC,
	/*
	 * diagnosis = show the full shape of the merge and its history.
	 *		This shows the relationships between involved branches, and a full
	 *		history of merges from the merged branch. It also includes the full
	 *		list of backports and drafts.
	 *		It does not include the individual commits which are the purpose
	 *		or main thrust of the proposed merge.
	 *		Since it includes backports and drafts, this is useful to diagnose
	 *		the cause/origin of conflicts or regressions.
	 *
	 *		This format would answer the question:
	 *		"What could be the cause of $regression?" or,
	 *		"Why did this merge conflict happen?"
	 *
	 *		This format is intended to be useful to project maintainers.
	 */
	MERGE_GRAPH_DIAGNOSIS = DRAFT | HISTORICAL,
	/*
	 * summary = show the purpose of this merge, and a summary of previous
	 *		integrations from the branch.
	 *		In the case of long-lived feature branch, this format outputs the
	 *		intended current changes as well as a brief history of previously
	 *		accepted/merged releases from the branch, to document context.
	 *		It does not include additional topics integrated into the feature.
	 *		Backport/draft merges are shown but diagnostic info like the
	 *		list of commits on adapted backports/draft branches are not shown.
	 *
	 *		This format would answer the question:
	 *		"How is this feature evolving?",
	 *
	 *		This format is intended to be useful to project managers, audience.
	 */
	MERGE_GRAPH_SUMMARY = RESULT | HISTORICAL | DRAFT,
	/*
	 * full = show all collected insight about this merge.
	 *
	 *		This format would answer the question:
	 *		"What are the commits involved in this merge?",
	 *
	 *		This format is an info dump, and has no intended audience.
	 *		If it's useful to you, great. I'd love to know what insight you
	 *		were looking for that was not sufficiently addressed by another
	 *		format; maybe a new format is needed to answer a particular common
	 *		question.
	 *
	 * Note that this format is still very different than "git log A..B" or
	 * or any other log command in the following ways:
	 *		* commits on the HEAD trunk which are not particularly significant
	 *		  are not shown, nor is their fan-in expanded. Such commits
	 *		  which don't play a significant role in the merge are sometimes
	 *		  a major source of irrelevant info/noise, and don't help
	 *		  with describing the merge itself.
	 *		* significant commits are labelled with merge insight, like
	 *		  "Backport", "Draft", "Merge Base", "Incremental Merge", etc.
	 */
	MERGE_GRAPH_FULL = PARENT2 | DRAFT | RESULT | OTHERTOPIC | HISTORICAL,


};

struct display_merge_graph_opt {
	enum merge_graph_format format;
};

/*
 * Initialize a display_notes_opt to its default value.
 */
/*
 * git show should display the summary format by default. The most likely
 * user of this command is the general public, ie possibly end-users of the
 * project interested in "Changelog" type of info.
 */
#define DEFAULT_MERGE_FORMAT_SHOW MERGE_GRAPH_SUMMARY
/*
 * git log should not display merge graphs
 */
#define DEFAULT_MERGE_FORMAT_LOG MERGE_GRAPH_PURPOSE
/*
 * git merge should show the purpose format by default.
 * The most likely user is a team leader, or individual developer.
 * "purpose" is more terse than "effect" and thus provides a more
 * focussed, if less complete graph.
 */
#define DEFAULT_MERGE_FORMAT_MERGE MERGE_GRAPH_PURPOSE

enum merge_graph_format parse_merge_graph_format(const char *value);
void init_display_merge_graph(struct display_merge_graph_opt *opt,
	enum merge_graph_format default_format);
void enable_display_merge_graph(struct display_merge_graph_opt *opt,
	int *show_merge_graph, enum merge_graph_format format);
void disable_display_merge_graph(struct display_merge_graph_opt *opt,
	int *show_merge_graph);
void load_display_merge_graph(struct display_merge_graph_opt *opt);

enum pivot_kind {
		/* Filled in during repo_get_merge_pivots() */
		P_BACKPORT,
		P_TOPIC,
		P_DRAFT,
		P_PREVMERGE,
		P_SUBTOPIC,

		P_LAST_PIVOT_INFO = P_SUBTOPIC,
};

struct pivot_info {
	timestamp_t gen;
	/* Order of kinds is important. earlier kinds appear
	 * first on the mermaid graph if gen is equal.
	 * Used in merged_insight_pivot_cmp()
	 */
	enum pivot_kind kind : 3;
	/*
	 * If entry is an exit/branch, exit == 1, otherwise
	 * exit == 0
	 */
	unsigned exit : 1;
	struct commit_tuple *tuple;
};

define_shared_commit_slab(pivot, struct pivot_info);

struct merge_insight {
	enum merge_graph_format format;
	struct {
		/*
		 * Total number of topics merged into the branch
		 */
		unsigned int count;
		/*
		 * Malloc'ed array of number of merges into the branch for each topic
		 */
		struct topic_info {
			unsigned int updates;
			unsigned order;
		} *info;
		/*
		 * slab data storing the per commit topic id
		 */
		struct topic slab;
	} topic;

	/* Slab data for commit describe */
	struct describe describe;

	/* Slab data storing pivot_info */
	struct pivot pivot;
	/* binary trees to store pivots on the head and merged branches
	 * respectively, so they can be walked in chronological (generation)
	 * order to build a mermaid or 3D graph of the merge.
	 */
	void *head_pivots, *branch_pivots;
	// timestamp_t merging_seq;
	char *head_name;
	char *branch_name;

	struct counted_list pivots[P_LAST_PIVOT_INFO+1];

	struct oid_array trees;

	unsigned have_gen : 1;
	unsigned want_merge_graph : 1;
	unsigned show_topical_commit_ids : 1;
	unsigned want_mermaid_graph : 1;
};

/* Create a text graph in sb of the merge including relevant commits
 * including common ancestor and merge bases.
 * heads - list of commits being merged. If it contains a single
 *         commit, it means the merge is finished, and this commit
 *         is the result to be graphed, otherwise, a temporary
 *         "This merge is progress" commit will be shown where
 *         the final result would normally appear in the graph
 */
void merge_graph(
	struct repository *r,
	struct strbuf *sb,
	struct commit *head,
	struct commit *branch,
	struct commit *base,
	struct commit *common_ancestor,
	struct merge_insight *insight,
	struct commit *commit,
	unsigned int simplify_by_flags);

struct commit_list **append_parent(struct repository *r,
					  struct commit_list **tail,
					  const struct object_id *oid);
void append_merge_parents(struct repository *r,
				 struct commit_list **tail);
struct commit_list * write_merge_heads(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	struct commit_list *bases) __attribute__((warn_unused_result));
struct commit_list * write_merge_state(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	struct commit_list *bases,
	int add_nl) __attribute__((warn_unused_result));

struct commit_tuple * add_commit_tuple(
	struct counted_list *list,
	struct commit *from, struct commit *at, union tuple_flags flags);

typedef int (*check_fn_t)(void *i);

int check_pivots_has_from(struct counted_list *l, struct commit *c);

/*
 * store a commit into a tree using the commit graph generation as a key.
 */
struct pivot_info * index_commit_tuple(
	void **tree,
	timestamp_t gen,
	struct merge_insight *mi,
	enum pivot_kind k,
	struct commit_tuple *t);

#endif
