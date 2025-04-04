#include "cache.h"
#include "commit.h"
#include "commit-graph.h"
#include "decorate.h"
#include "prio-queue.h"
#include "tree.h"
#include "ref-filter.h"
#include "replace-object.h"
#include "revision.h"
#include "tag.h"
#include "commit-reach.h"
#include <search.h>

// #define TRACE 1
// #define TRACE_BASE_CA 1
// #define TRACE_BACKPORTS 1
// #define TRACE_OTHERTOPIC 1

declare_commit_slab(grafts, struct commit *);
implement_static_commit_slab(grafts, struct commit *);

#define unlikely(z) __builtin_expect(z,0)

static const unsigned all_flags = (PARENT1 | PARENT2 | STALE | RESULT);

static int compare_commits_by_gen(const void *_a, const void *_b, void *_r)
{
	const struct commit *a = *(const struct commit * const *)_a;
	const struct commit *b = *(const struct commit * const *)_b;
	struct repository *r = _r;

	timestamp_t generation_a = commit_graph_generation(r, a);
	timestamp_t generation_b = commit_graph_generation(r, b);

	return (generation_a > generation_b) - (generation_b > generation_a);
}

static int queue_has_nonstale(struct prio_queue *queue)
{
	int i;
	for (i = 0; i < queue->nr; i++) {
		struct commit *commit = queue->array[i].data;
		if (!(commit->object.flags & STALE))
			return 1;
	}
	return 0;
}

/* all input commits in one and twos[] must have been parsed! */
static struct commit_list *paint_down_to_common(struct repository *r,
						struct commit *one, int n,
						struct commit **twos,
						timestamp_t min_generation)
{
	struct prio_queue queue = { 
			.compare = compare_commits_by_gen_then_commit_date,
			.cb_data = r, };
	struct commit_list *result = NULL;
	int i;
	timestamp_t last_gen = GENERATION_NUMBER_INFINITY;
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     may RESULT\n"), __FUNCTION__, __FILE__, __LINE__);
#endif

	if (!min_generation && !corrected_commit_dates_enabled(r))
		queue.compare = compare_commits_by_commit_date;

	one->object.flags |= PARENT1;
	if (!n) {
		commit_list_append(one, &result);
		return result;
	}
	prio_queue_put(&queue, one);

	for (i = 0; i < n; i++) {
		twos[i]->object.flags |= PARENT2;
		prio_queue_put(&queue, twos[i]);
	}

	while (queue_has_nonstale(&queue)) {
		struct commit *commit = prio_queue_get(&queue);
		struct commit_list *parents;
		int flags;
		timestamp_t generation = commit_graph_generation(r, commit);

		if (min_generation && generation > last_gen)
			BUG("bad generation skip %"PRItime" > %"PRItime" at %s",
			    generation, last_gen,
			    oid_to_hex(&commit->object.oid));
		last_gen = generation;

		if (generation < min_generation)
			break;

		flags = commit->object.flags & (PARENT1 | PARENT2 | STALE);
		if (flags == (PARENT1 | PARENT2)) {
			if (!(commit->object.flags & RESULT)) {
				commit->object.flags |= RESULT;
				commit_list_insert_by_date(commit, &result);
			}
			/* Mark parents of a found merge stale */
			flags |= STALE;
		}
		parents = commit->parents;
		while (parents) {
			struct commit *p = parents->item;
			parents = parents->next;
			if ((p->object.flags & flags) == flags)
				continue;
			if (flags & PARENT1) {
				/* If the PARENT1 commit is a graft, enqueue the placeholder instead */
				const struct object_id *repl = lookup_replace_object(r, &p->object.oid);
				if (repl != &p->object.oid) {
					p = lookup_commit(r, repl);
				}
			}
			int res = repo_parse_commit(r, p);
			p->object.flags |= flags;
			if (res)
				continue;
			prio_queue_put(&queue, p);
		}
	}

	clear_prio_queue(&queue);
	return result;
}

inline static void mark_uninteresting(struct repository *r, struct commit *c, struct commit *dc, const char *f, int n);
inline static void mark_merged_uninteresting(struct repository *r, struct commit *c, struct commit *dc, const char *f, int n)
{
#if TRACE
if (!c->object.parsed)
	fprintf(stderr, "must parse %s\n", find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV));
#endif
	assert(c->object.parsed);
	// assert fails on show -s 00e897620066
	// FIXME: Should num_visited++;
	// repo_parse_commit_or_die(r, c);

	if (c->parents)
		for (struct commit_list *i = c->parents->next; i ; i = i->next) {
			// assert(i->item->object.parsed);
			mark_uninteresting(r, i->item, c, f, n+1);
		}
}

inline static void mark_merged_uninteresting_non_parent2(struct repository *r, struct commit *c, struct commit *dc, const char *f, int n)
{
#if TRACE
if (!c->object.parsed)
	fprintf(stderr, "must parse %s\n", find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV));
#endif
	assert(c->object.parsed);
	// assert fails on show -s 00e897620066
	// FIXME: Should num_visited++;
	// repo_parse_commit_or_die(r, c);

	if (c->parents)
		for (struct commit_list *i = c->parents->next; i ; i = i->next) {
			// assert(i->item->object.parsed);
			i->item->object.flags &= ~PARENT2;
			mark_uninteresting(r, i->item, c, f, n+1);
		}
}

inline static void mark_uninteresting(struct repository *r, struct commit *c, struct commit *dc, const char *f, int n)
{
#if TRACE
	if (f) {
		char indent[128];
		snprintf(indent, sizeof(indent), "%*s%c%c", (n+1)*2,
			!(c->object.flags & (PARENT1|PARENT2|DRAFT)) ? "" :
			(c->object.flags & (PARENT1)) == (PARENT1) ? "1" :
			(c->object.flags & (PARENT2)) == (PARENT2) ? "2" :
			(c->object.flags & (DRAFT)) == (DRAFT) ? "d" :
			"!", c->object.parsed ? 'p' : ' ', c->parents ? 'P' : '_');
		if (dc) {
					fprintf(stderr, f,
						indent,
						find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV),
						c->object.flags,
						find_unique_abbrev(&dc->object.oid, DEFAULT_ABBREV),
						dc->object.flags);

		} else {
					fprintf(stderr, f,
						indent,
						find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV),
						c->object.flags);
		}
	}
#endif
	if (!(c->object.flags & (PARENT1|PARENT2|DRAFT)))
		c->object.flags |= UNINTERESTING;
	else {
		assert(c->object.parsed);
		if (c->parents)
			mark_merged_uninteresting(r, c, dc, f, n+1);
	}
}

inline static void unmark_uninteresting(struct commit *c, struct commit *dc, const char *f, int n)
{
#if TRACE
	if (f) {
		char indent[128];
		snprintf(indent, sizeof(indent), "%*s%c%c", (n+1)*2,
			!(c->object.flags & (PARENT1|PARENT2)) ? "" :
			(c->object.flags & (PARENT1|PARENT2)) == (PARENT1) ? "1" :
			(c->object.flags & (PARENT1|PARENT2)) == (PARENT2) ? "2" :
			"!", c->object.parsed ? 'p' : ' ', c->parents ? 'P' : '_');
		if (dc) {
					fprintf(stderr, f,
						indent,
						find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV),
						c->object.flags,
						find_unique_abbrev(&dc->object.oid, DEFAULT_ABBREV),
						dc->object.flags);

		} else {
					fprintf(stderr, f,
						indent,
						find_unique_abbrev(&c->object.oid, DEFAULT_ABBREV),
						c->object.flags);
		}
	}
#endif
	c->object.flags &= ~UNINTERESTING;
}

static union tuple_flags f_none = { 0, };

static void select_merged_work(struct commit *branch, struct commit *base)
{

	trace2_region_enter("reach", "Select the Work Commits", NULL);
	for (struct commit *i = branch;
			i && i->parents && (i->object.flags & PARENT2) && i != base;
			i = i->parents->item) {
			i->object.flags |= (RESULT | MAYSCAN);
#if TRACE
		fprintf(stderr, _("report from %s at %s:%i     MAYSCAN %s\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&i->object.oid, 7));
#endif

	}

	trace2_region_leave("reach", "Select the Work Commits", NULL);
}

static struct commit *select_merged_bases(
	struct repository *r,
	struct commit *head,
	struct commit *common_ancestor,
	struct commit_list ***cmaq_tailp,
	struct parent_list ***cmam_tailp,
	struct merge_insight *mi)
{
	int num_parsed = 0, num_visited = 0;
	struct commit *base = NULL;
	union tuple_flags f_prev_merge = { .prevmerge = { .parentnum = 0 }, };
	union tuple_flags draft_counter = { .draftttt = { .id = 100, .mergenum = 0, }};
	int want_prev_merges = mi && (mi->format & HISTORICAL);
	int want_drafts = mi && (mi->format & (DRAFT));

	assert((!want_drafts || want_prev_merges) && "Should ask for drafts only if wanting prev_merges. Without want_prev_merges, scan aborts when first base is found.");

	timestamp_t draft_limit = (want_drafts && common_ancestor) ?
		commit_graph_generation(r, common_ancestor) : GENERATION_NUMBER_INFINITY;
	int notfound;

#if TRACE
fprintf(stderr, " CA draft_limit=%lu %zx want_prev_merges=%i want_drafts=%i mi_format=%x\n", draft_limit, draft_limit, want_prev_merges, want_drafts, mi ? mi->format : -1);
#endif

	trace2_region_enter("reach", "Select Merged Bases", NULL);
	/*
	 * i = enumerates direct descendants of HEAD
	 */
	for (struct commit *i = head;
			i && i->parents && (i->object.flags & PARENT1);
			i = i->parents->item) {
// fprintf(stderr,_("report from %s at %s:%i h=%s\n"), __FUNCTION__, __FILE__, __LINE__,chex(i));
		/*
		 * p = enumerates all branches merged into HEAD
		 */
		unsigned pn = 0;
		for (struct commit_list *p = i->parents->next; p; p = p->next, ++pn) {

			// The commit whose tree was originally merged in.
			const struct object_id *repl = lookup_replace_object(r, &p->item->object.oid);
			struct commit *origin_commit = p->item;
			if (repl != &origin_commit->object.oid) {
				origin_commit = lookup_commit(r, repl);
				repo_parse_commit_or_die(r, p->item);
			}
			if (origin_commit->object.flags & PARENT2) {
				unmark_uninteresting(origin_commit, NULL, "%s mb1 %s %05x\n", 0);
				draft_counter.draftttt.mergenum++;
				//draft_counter.draftttt.id = mi->pivots[P_PREVMERGE].count;
//fprintf(stderr,_("report from %s at %s:%i %s\n"), __FUNCTION__, __FILE__, __LINE__,chex(i));
				if (!base) {
					base = p->item;
					if (!want_prev_merges)
						/* prev_merges not wanted. Don't scan any further. */
						return base;
				} else if (want_prev_merges) {
					f_prev_merge.prevmerge.parentnum = pn;

					unmark_uninteresting(i, NULL, "%s mb2 %s %05x\n", 0);
					p->item->object.flags |= HISTORICAL;
					i->object.flags |= HISTORICAL;
#if TRACE
		fprintf(stderr, _("report from %s at %s:%i     HISTORICAL %s\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&i->object.oid, 7));
		fprintf(stderr, _("report from %s at %s:%i     HISTORICAL %s\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&p->item->object.oid, 7));
#endif
				}
				struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_PREVMERGE], p->item, i, f_prev_merge);
				if (want_prev_merges) {
					f_prev_merge.prevmerge.parentnum = pn;
					if (mi->have_gen & mi->want_mermaid_graph) {
						t->anchor_seq = commit_graph_generation(r, i);
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);

						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, p->item), mi, P_PREVMERGE, t)->exit = 1;
						index_commit_tuple(&mi->head_pivots, t->anchor_seq, mi, P_PREVMERGE, t)->exit = 0;
					}
				}

				break;
			} else if (want_drafts) {
				/*
				 * Search for draft merges. Ie, a merge into HEAD from a branch of the merged branch
				 */
				/* FIXME: This can drill down to the beginning of the repo.
				 * provide a version which uses the commit graph to limit the
				 * search space
				 */
				if ((!(p->item->object.flags & DRAFTDONE)) & (mi && mi->describe.slab_size))
					describe_init_head(r, &mi->describe, p->item, DECORATION_NONE);

				for(struct commit *j = p->item;
						j && !(j->object.flags & (PARENT1|DRAFTDONE));
						j = j->parents->item) {
//					assert(commit_graph_generation(r, j) != GENERATION_NUMBER_INFINITY);
					num_parsed += !j->object.parsed;
					num_visited++;
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     %8s @ i=%s > p=%s > j=%s\n"), __FUNCTION__, __FILE__, __LINE__,
		j->object.parsed ? "revisit" : "load",
		find_unique_abbrev(&i->object.oid, 7),
		find_unique_abbrev(&p->item->object.oid, 7),
		find_unique_abbrev(&j->object.oid, 7));
#endif
					j->object.flags |= DRAFTDONE;
					/* FIXME Memory leak:
					 * GIT_PAGER=cat valgrind --leak-check=full -v ~/proj/git/git -C /mnt/build/radu/linux show -s v2.6.38-54-g7a6362800cb7
					 */
					notfound = repo_parse_commit_gently(r,j,0);
					assert(!notfound);
					if (notfound)
						repo_parse_commit_or_die(r, j);
					timestamp_t j_gen = commit_graph_generation(r, j);
#if TRACE
if (j->parents) {
	repo_parse_commit_or_die(r, j->parents->item);
	fprintf(stderr, " draft SRC j=%lu j->parent=%lu will-visit=%d f=%05x\n", j_gen, commit_graph_generation(r, j->parents->item),
		draft_limit <= commit_graph_generation(r, j->parents->item), j->parents->item->object.flags);
} else
	fprintf(stderr, " draft SRC j=%lu j->parent=NULL will-visit=NO\n", j_gen);
#endif

					if (draft_limit != GENERATION_NUMBER_INFINITY && j_gen <= draft_limit)
						break;

					if (j->parents) {
						assert(mi);
						if (mi->describe.slab_size)
							describe_update_data(r, &mi->describe, j, j->parents, DECORATION_NONE);
						if (j->parents->item->object.flags & PARENT1) {
							/* This branch is an unrelated topic */
							break;
						} else if (j->parents->item->object.flags & PARENT2) {
							/*
							 * j is found to be a draft branch.
							 */
//		unmark_uninteresting(p->item, NULL, "%s mb3 %s %05x\n", 0);
	//						p->item->object.flags &= ~UNINTERESTING;
//							p->item->object.flags |= DRAFT;
							j->parents->item->object.flags |= DRAFT;
							mark_merged_uninteresting(r, j->parents->item, NULL, "%s Mb5 %s %05x\n", 0);
							struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_DRAFT], j->parents->item, i, draft_counter);
							// draft_counter.draftttt.id++;
							if (mi->have_gen & mi->want_mermaid_graph) {
								timestamp_t i_gen = commit_graph_generation(r, i);
								timestamp_t jp_gen = commit_graph_generation(r, j->parents->item);
								t->anchor_seq = i_gen;
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);
								index_commit_tuple(&mi->branch_pivots, jp_gen, mi, P_DRAFT, t)->exit = 1;
								index_commit_tuple(&mi->head_pivots, i_gen, mi, P_DRAFT, t)->exit = 0;
							}

							/*
							 * Mark all commits on the draft branch with the DRAFT flag
							 */
							for (struct commit *k = p->item;
									k != j->parents->item && !(k->object.flags & DRAFT);
									k = k->parents->item) {
								k->object.flags |= DRAFT;
								k->object.flags &= ~UNINTERESTING;
#if TRACE
		fprintf(stderr, _("report from %s at %s:%i     DRAFT %s j->parents->item=%s %05x\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&k->object.oid, 7),
			find_unique_abbrev(&j->parents->item->object.oid, 7), j->parents->item->object.flags);
#endif
								/* FIXME: eliminate mark_merged_uninteresting, join with this */
								/*
								 * Schedule all merges into the draft branch for cross merge search,
								 * to find backports and topics merged into draft branches
								 */
								unsigned pn = 0;
								for(struct commit_list *b = k->parents->next;
									b;
									b = b->next, ++pn) {

									*cmam_tailp = parent_list_append(k, *cmam_tailp, pn);
									*cmaq_tailp = commit_list_append(b->item, *cmaq_tailp);
								}
								unmark_uninteresting(k, NULL, "%s mb4 %s %05x\n", 0);
								mark_merged_uninteresting(r, k, NULL, "%s Mb3 %s %05x\n", 0);
							}
							break;
						}
					} else break;
				}
			}
		}
	}
	trace2_region_leave_printf("reach", "Select Merged Bases", NULL,
			"%d/%d commits loaded", num_parsed, num_visited);
	return base;
}

/*
 * Search the branches merged into the merged branch for common ancestors
 * with the HEAD branch (ie, backport branches)
 * The most recently merged backport branch is shown to the user as
 * such if the merge graph or cross-merge hazard warning is needed.
 * If verbosity is low enough (0), the cross-merge hazard is disabled
 * and this search is not called.
 * The search result does not participate in the merge, only in
 * the reported status/diagnostics.
 * Example search with results displayed (FIXME: update this after bugfix):
 * Merge graph:
 *     *   v5.1-12-g007dc78fea62 (Linus Torvalds) Merge branch 'locking-core-for-linus' of git://git.kernel.org/pub/scm/linux/kernel/git/tip/tip (This Commit, refs/conflicts/l/v1/007dc78fea62610bf06829e38f1d8c69b6ea5af6)
 *     |\
 *     | * v5.1-rc3-30-gd671002be6bd (zhengbin) locking/lockdep: Remove unnecessary unlikely() (Branch)
 *     | * v5.1-rc3-29-g94b5f312cfb4 (Jakub Kicinski) locking/static_key: Don't take sleeping locks in __static_key_slow_dec_deferred()
 *     | * v5.1-rc3-28-gb92e793bbe4a (Jakub Kicinski) locking/static_key: Factor out the fast path of static_key_slow_dec()
 *     | * v5.1-rc3-27-gad282a8117d5 (Jakub Kicinski) locking/static_key: Add support for deferred static branches
 *     | * v5.1-rc3-26-g948f83768a18 (Frederic Weisbecker) locking/lockdep: Test all incompatible scenarios at once in check_irq_usage()
 *     | * v5.1-rc3-25-g3771b0fe9dfc (Arnd Bergmann) locking/lockdep: Avoid bogus Clang warning
 *     | * v5.1-rc3-24-g8808a7c65423 (Peter Zijlstra) locking/lockdep: Generate LOCKF_ bit composites
 *     | * v5.1-rc3-23-g627f364d24c0 (Frederic Weisbecker) locking/lockdep: Use expanded masks on find_usage_*() functions
 *     | * v5.1-rc3-22-gc902a1e8d9c9 (Frederic Weisbecker) locking/lockdep: Map remaining magic numbers to lock usage mask names
 *     | * v5.1-rc3-21-g0d2cc3b34532 (Frederic Weisbecker) locking/lockdep: Move valid_state() inside CONFIG_TRACE_IRQFLAGS && CONFIG_PROVE_LOCKING
 *     | * v5.1-rc3-20-g26536e7c242e (Waiman Long) locking/rwsem: Prevent unneeded warning during locking selftest
 *     | * v5.1-rc3-19-g364f784f048c (Waiman Long) locking/rwsem: Optimize rwsem structure for uncontended lock acquisition
 *     | * v5.1-rc3-18-ga8654596f037 (Waiman Long) locking/rwsem: Enable lock event counting
 *     | * v5.1-rc3-17-gbf20616f46e5 (Waiman Long) locking/lock_events: Don't show pvqspinlock events on bare metal
 *     | * v5.1-rc3-16-gfb346fd9fc08 (Waiman Long) locking/lock_events: Make lock_events available for all archs & other locks
 *     | * v5.1-rc3-15-gad53fa10fa9e (Waiman Long) locking/qspinlock_stat: Introduce generic lockevent_*() counting APIs
 *     | * v5.1-rc3-14-g3b4ba6643d26 (Waiman Long) locking/rwsem: Enhance DEBUG_RWSEMS_WARN_ON() macro
 *     | * v5.1-rc3-13-ga68e2c4c6379 (Waiman Long) locking/rwsem: Add debug check for __down_read*()
 *     | * v5.1-rc3-12-ga338ecb07a33 (Waiman Long) locking/rwsem: Micro-optimize rwsem_try_read_lock_unqueued()
 *     | * v5.1-rc3-11-g12a30a7fc142 (Waiman Long) locking/rwsem: Move rwsem internal function declarations to rwsem-xadd.h
 *     | * v5.1-rc3-10-gc7580c1e8443 (Waiman Long) locking/rwsem: Move owner setting code from rwsem.c to rwsem.h
 *     | * v5.1-rc3-9-geecec78f7777 (Waiman Long) locking/rwsem: Relocate rwsem_down_read_failed()
 *     | * v5.1-rc3-8-gf7c2b7477bdc (Ingo Molnar) Merge branch 'lkmm-for-mingo' of git://git.kernel.org/pub/scm/linux/kernel/git/paulmck/linux-rcu into locking/core
 *     | *   v5.1-rc3-7-g54bbfe75cbb1 (Ingo Molnar) Merge branch 'linus' into locking/core, to pick up fixes (Backport Merge)
 *     | |\
 *     | * | v5.1-rc3-6-gddb20d1d3aed (Waiman Long) locking/rwsem: Optimize down_read_trylock() (Cross Merge Head)
 *     | * | v5.1-rc3-5-g390a0c62c23c (Waiman Long) locking/rwsem: Remove rwsem-spinlock.c & use rwsem-xadd.c for all archs
 *     | * | v5.1-rc3-4-g46ad0840b158 (Waiman Long) locking/rwsem: Remove arch specific rwsem files
 *     | * | v5.1-rc3-3-ga1247d06d010 (Peter Zijlstra) locking/static_key: Fix false positive warnings on concurrent dec/inc
 *     * | | v5.1-11-g2f1835dffa94 (Linus Torvalds) Merge branch 'irq-core-for-linus' of git://git.kernel.org/pub/scm/linux/kernel/git/tip/tip (Merge Head)
 *     | |/
 *     |/|
 *     * | v5.1-rc4-8-g771acc7e4a6e (Brian Norris) Bluetooth: btusb: request wake pin with NOAUTOEN (Backport Origin)
 *     |/
 *     * v5.1-rc3-2-g5e7a8ca31926 (Linus Torvalds) Merge branch 'work.aio' of git://git.kernel.org/pub/scm/linux/kernel/git/viro/vfs (Common Ancestor)
 * 
 */
static void scan_for_cross_merge(
		struct repository *r,
		struct commit_list *cmaq,
		struct parent_list *cmam,
		struct commit *common_ancestor,
		struct commit *h,
		struct merge_insight *mi)
{
	/* FIXME: Expand common ancestor's history in sync with the cross merge,
	 * otherwise expanding only the x merge risks reaching to the beginning of the repo
	 * if a related feature is being merged rather than a backport
	 */

	/* FIXME: Also search for display "drafts"
	 * Eg. in linux tree, git show ffe7e4063987 should show
	 * commit 6107159 "Minor cleanup" as a pre-port into the main trunk.
	 * this commit lies on a branch of the merged branch, and if the merged
	 * branch is later updated with changes to the cleaned up sections,
	 * there would be a merge conflict when merging into main.
	 *
	 * This requires scanning the main trunk for merges from commits which are
	 * descendants of PARENT2, but are not on the merged branch.
	 *
	 * Showcase:
	 * 00af672 = merge linux updates and dev work into drm-misc
	 * 304ac8 = merge drm-misc into linux
	 * b6c24725 = merg drm-misc-fixes into Dave Airlie's drm-next branch
	 * 304ac8032d = merge drm-next into linux
	 * f78e9de8 = multiple merge updates from dtor/input
	 * 5593a733 = one draft merge, for which the commit message was re-written in the final branch
	 *            with the signoff line "Fixes: 56974a6fcfef" removed.
	 * f54ca91 = merge 'net-5.16-rc1' into linux. The 'diagnosis' is short and sweet, showing a number
	 *				of subtopics, but no drafts of backports done by Willem de Bruijn, the branch owner
	 *			 the 'purpose' shows a lot of changes being made to the tree.
	 *			 the 'effect' shows even more changes, including subtopics, and including
	 *			    an additional unrelated topic merge that appears to have been snuck in.
	 *              based on the labelling, the unrelated topic was originally meant to be included in
	 *				v5.15, but did not make the cut; the merge commit describes it as
	 *				"Misc & small latecomers"
	 *			 the 'summary' shows almost the same as 'purpose', but it reveals
	 *			    an additional topic merge has snuck in.
	 * 00af6729b = hairy mess, drm-next merged into drm-misc-next
	 * 			contains multiple backports, drafts, and even backports into drafts
	 * 			very hard to follow the history of this merge.
	 * 			summary = 6822 lines, diagnosis = 1692 lines, purpose = 69 lines,
	 * 			effect = 115123 lines, full = 117391 lines
	 *
	 * 00111076f = summary shows 3 historical draft merges that should have
	 * 			been avoided by rebasing, and that the current work being
	 *			proposed is a set of 11 changes
	 *			diagnosis shows a number of changes that are on a collision
	 *			course due to Draft Merge #3, and shape of draft merges #1
	 *			and #2.
	 *			It merges v2.6.31-rc4 on top of v2.6.31-rc2, and then v2.6.31-rc3
	 *			on top of v2.6.31-rc4
	 * 8bd0e1b = summary loads 34571 commits while looking for drafts, but it is a tiny
	 *          merge.
	 * 047f61c5d16d = many backports that are clearly unnecessary. They were merged on top
	 *          of topic changes, so it looks like the topic does not require them. These
	 * 			backports should have been based on the same common ancestor as 
	 * 00b14825 = git-merge-bases returns:
	 *			aba4e6ff (Trivial Backport #2 Origin)
	 *          7b9b04fb (Topic #1^2^2)
	 * bca21755b = octopus merge, incl topic updates
	 * 6f1e8b12eec = topic octopus merge, no updates
	 * v2.6.38-54-g7a6362800cb7 = big merge with many backports, topics, topic updates,
	 *			semantic change (Documentation/feature-removal-schedule.txt change), and conflict resolution.
	 *			Commits Topic #4 V8,V9 (fec branch) are labelled as Topic #4, but appear to be a distinct topic
	 *			from #4 (which is master@davem/net-2.6 branch, at V1-7). Should consider COMITTER as an additional
	 *			differentiator, so topic based on other topics are labelled distintly? But what if davem team's
	 *			produces commits on one topic but by distinct committers?
	 *			If davem were to make further changes to master@davem/net-2.6, they would be labeled as V8+
	 *			and the fec branch commits would be labelled Topic #6, which is correct, but how to avoid
	 *			the interim label of Topic #4 V8 which appears on commit v2.6.38-rc1-179-g29e1846a6ba8 in the
	 *			merge graph 7a636280 ?
	 *			Idea: would have to recognize the commit subjects like "Merge branch '...' of ..." as
	 *			automated git messages, and extract the fields.
	 * v2.6.12-rc5-133-g16a789c11df50 = simple backport example, early history
	 *
	 * FIXME: git show 00111076f725 does not find merge bases?
	 *
	 * FIXME: git show 009bd55 should show two backports
	 * FIXME: git show 00af672 should show two backports; CA should be ce397d2
	 * FIXME: git show 00b14825eead shows disconnected common ancestor
	 * FIXME: git show 00af6729b52e shows disconnected common ancestor
	 *
	 * FIXME: This cmd looks at too many commits (9M)
	 * GIT_PAGER=cat GIT_TRACE2_PERF=true ./git -C /mnt/build/radu/linux/ show -s 304ac8032d~6
	 * .... label:Select Merged Bases 73,040/9,268,652 commits loaded
	 *
	 * FIXME: git show 0082c16e3a6d - weird, small; both backport and Cross Merge Head
	 * 00fd72ccc928 - weird, small
	 * 018cbffe6819 - weird, big
	 * 4aed2fd8e318 - weird, huge blowup
	 *
	 * # Backport examples:
	 * 1 backport:
	 *  - 00bcf5cdd6c0
	 *  - 031616c434db weird
	 *  - 047f61c5d16d, weird, small - missing tags, octo merge @v2.6.38-rc6-17-gdd87cc53c42f
	 *  - 0586bed3e856, weird, small - not showing tags
	 * 2 backports
	 *  - 00e4db51259a (disconnected CA)
	 *  - 019abbc87025
	 *  - 01d5500f35ad
	 * 3 backports:
	 *  - 0191b625ca5a, weird
	 *  - 0355e22a4b4a, weird, small
	 * 6 backports:
	 *  - 00e897620066
	 * 7 backports:
	 *  - 00c06ed779be
	 * Hellacomplicated:
	 *  - 03b22057e8ed, weird
	 * backport from merge HEAD (what a MESS)
	 *  - 00fd72ccc928
	 *
	 * Backports are described as foxtrots at:
	 * http://bit-booster.blogspot.com/2016/02/no-foxtrots-allowed.html
	 * promotes: https://marketplace.atlassian.com/apps/1214545/pr-booster-for-bitbucket-data-center?tab=pricing&hosting=datacenter
	 *
	 * Notes for reorg chromium:
	 * https://gerrit-review.googlesource.com/Documentation/rest-api-changes.html#get-change
	 *
	 * curl -H "Accept: application/json" https://chromium-review.googlesource.com/changes/Iaf6f49c9ef7bf7a5fff91f798169a99ced70d580 | sed 1d | jq .
	 *
	 * Example release to stable (106 at this writing):
	 * https://chromium-review.googlesource.com/c/chromium/src/+/3979230
	 */

	// struct commit *h = common_ancestor;
	unsigned head_extension_flags = PARENT1;
	int num_visited = 0;
	int notfound = 1;
	trace2_region_enter("reach", "Classify Merges", NULL);
	union tuple_flags backport_counter = { .backport = { .id = 0, }};

	assert(mi);
	/* GOTCHA: When scanning for the first backport, technically it is possible
	 * to backport a new head version, then an old head version into the branch.
	 * The normal git blocks this with "ALREADY UP TO DATE", but the data format
	 * allows it, and would not cause problems (I think).
	 * Stopping the backport scan at the first backport is an optimization, that
	 * assumes newer backports always follow older backports.
	 */
	int want_first_backport = mi->format & MAYSCAN;
	/* For each cursor on a branch feeding into remotehead */
	struct commit_list *p;
	struct parent_list *pm;
	for (p = cmaq, pm = cmam;
		p && pm->item != common_ancestor;
		p = p->next, pm = pm->next) {
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     clasify branch @ %s parent = %s\n"), __FUNCTION__, __FILE__, __LINE__,
		find_unique_abbrev(&pm->item->object.oid, DEFAULT_ABBREV),
		find_unique_abbrev(&p->item->object.oid, DEFAULT_ABBREV));
#endif
		if (!want_first_backport && !(pm->item->object.flags & MAYSCAN)) {
#if TRACE
		fprintf(stderr, _("report from %s at %s:%i     not MAYSCAN %s\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&pm->item->object.oid, 7));
#endif
			continue;
		}
		if ((p->item->object.flags &
			(PARENT1 | UNINTERESTING)) == (PARENT1)) {
			/* backporting directly from the HEAD trunk,
				* without a backport branch
				*/
#if TRACE_BACKPORTS
fprintf(stderr, " ... is a trivial backport merged at %s from %s\n",
		chex(pm->item),	chex(p->item));
#endif
			backport_counter.backport.adapted = 0;
			backport_counter.backport.parentnum = pm->parentnum;
			struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_BACKPORT], p->item, pm->item, backport_counter);
			backport_counter.backport.id++;
			if (mi->have_gen & mi->want_mermaid_graph) {
				t->anchor_seq = commit_graph_generation(r, p->item);
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);
				index_commit_tuple(&mi->head_pivots, t->anchor_seq, mi, P_BACKPORT, t)->exit = 1;
				index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_BACKPORT, t)->exit = 0;
			}
			if (want_first_backport) break;
			continue;
		} else if (p->item->object.flags & OTHERTOPIC) {
			union tuple_flags f_topic_update = { .topic = { .update = 1, }, };
			f_topic_update.topic.id = *topic_peek(&mi->topic.slab, p->item);
			f_topic_update.topic.updateid = mi->topic.info[f_topic_update.topic.id].updates;
			assert(mi->topic.info);
			assert(mi->topic.count > f_topic_update.topic.id);
			mi->topic.info[f_topic_update.topic.id].updates++;


			struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f_topic_update);

			// timestamp_t i_gen = commit_graph_generation(r, i);
			// t->anchor_seq = i_gen;
			if (mi->have_gen & mi->want_mermaid_graph) {
				index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
				index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
			}
			unmark_uninteresting(p->item, NULL, "%s UTop %s %05x\n", 0);
			mark_merged_uninteresting(r, p->item, p->item, "%s utop %s %05x from %s %05x\n", 0);
			continue;
		} else if (p->item->object.flags & SUBTOPIC) {
			/* subtopic update */
			continue;
		}

		/* descend down history until h.date */
		for (struct commit_list *c = p; c && c->item->parents;
			c = c->item->parents) {

			if (mi->want_merge_graph)
			/* Store as topic ID */
			*topic_at(&mi->topic.slab, c->item) = mi->topic.count;

			notfound = repo_parse_commit_gently(r,c->item->parents->item,1);
			assert(!notfound);

			if (notfound)
				repo_parse_commit_or_die(r, c->item->parents->item);
			num_visited++;

			/* Scan the HEAD branch down to meet the cross merge cursor */
			/* FIXME: Limit this search when the commit graph is available ?
			 * may not be effective, because a search needs to go down to beginning of time
			 * it what's being merged is a topic from an unrelated branch.
			 * It may be possible that the unrelated branch is really deep. Limit the search
			 * by an absolute depth? Maybe 1000 or 10000 commits, or 1year, and if the topic is deeper,
			 * just declare it a "Old Topic"?
			 * As it is, the search will take some time in the worst case, but the labelling will
			 * be consistent, "Topic #xx"
			 */
			assert(c);
			assert(c->item);
			assert(c->item->parents);
			if (h)
			/* FIXME: This is broken for use without commit graph. an out of order commit date in HEAD will screw up the search
			 * commits below common ancestor will not be marked with extension:

				* assume branch commits are all 2002.
				- a backport from A to the branch will not be found
				because commit A will not be marked with the extension flags
			 	* D commit on head
				* C (common ancestor)
				* B commit-date = 1999
				* A commit-date = 2002
			 */
			for (;h->parents && compare_commits_by_commit_date(h, c->item->parents->item, NULL) < 0;) {
					num_visited++;
// fprintf(stderr, "%s h=%s %05x\n", __FUNCTION__, rua(r, h), h->object.flags);
					h = h->parents->item;
					if (!(h->object.flags & DRAFT))
						h->object.flags |= head_extension_flags;
					if (h == common_ancestor)
						head_extension_flags = (PARENT1 | UNINTERESTING);

					notfound = repo_parse_commit_gently(r,h,1);
					assert(!notfound);

					if (notfound)
						repo_parse_commit_or_die(r, h);
			}
#if TRACE
fprintf(stderr, "___e1 %s h.date=%lu %05x b(%s).date=%lu %05x branch at %s\n",
		find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV), h->date,
		h->object.flags,
		find_unique_abbrev(&c->item->parents->item->object.oid, DEFAULT_ABBREV), c->item->parents->item->date,
		c->item->parents->item->object.flags,
		find_unique_abbrev(&p->item->object.oid, DEFAULT_ABBREV));
#endif
			if (c->item->parents->item->object.flags & OTHERTOPIC) {

				union tuple_flags f_topic =
					{ .topic = { .update = 0, .id = mi->topic.count, }, };
				struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f_topic);
				if (mi->have_gen & mi->want_mermaid_graph) {
					index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
					index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
				}

				for (struct commit_list *i = p; i && i != c->item->parents;
					i = i->item->parents) {
#if TRACE
fprintf(stderr, " ... %s is additional change %05x\n",
			find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV), i->item->object.flags);
#endif
					unmark_uninteresting(i->item, NULL, "%s BTop %s %05x\n", 0);
					mark_merged_uninteresting(r, i->item, i->item, "%s btop %s %05x from %s %05x\n", 0);
					i->item->object.flags |= OTHERTOPIC;
				}
				REALLOC_ARRAY(mi->topic.info, mi->topic.count+1);
				struct topic_info zero = {0};
				mi->topic.info[mi->topic.count++] = zero;
				break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | UNINTERESTING)) == (PARENT1)) {
#if TRACE_BACKPORTS
fprintf(stderr, " ... is an adapted backport merged at %s from %s\n",
			chex(pm->item), chex(c->item->parents->item));
#endif
//				mark_uninteresting(ph->item, c->item, "%scm %s %05x to %s %05x\n", 0);
//				mark_merged_uninteresting(c->item, *cross_merged_at, "%s CMA %s %05x at %s %05x\n", 0);

				// add_commit_pair(adapted_backports, c->item->parents->item, pm->item);
				if (mi->format & DRAFT) {
					backport_counter.backport.adapted = 1;
					backport_counter.backport.parentnum = pm->parentnum;

					struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_BACKPORT], c->item->parents->item, pm->item, backport_counter);
					backport_counter.backport.id++;
					if (mi->have_gen & mi->want_mermaid_graph) {
						t->anchor_seq = commit_graph_generation(r, c->item->parents->item);
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);
						index_commit_tuple(&mi->head_pivots, t->anchor_seq, mi, P_BACKPORT, t)->exit = 1;
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_BACKPORT, t)->exit = 0;
					}
					unmark_uninteresting(p->item, pm->item, "%s Ibp %s %05x at %s %05x\n", 0);
					for (struct commit_list *i = p; i && i != c->item->parents;
						i = i->item->parents) {
						i->item->object.flags |= DRAFT;
						mark_merged_uninteresting(r, i->item, p->item, "%s adapted %s %05x from %s %05x\n", 0);
					}
				}

//				if (c->item->parents->item->parents->next)
//					mark_merged_uninteresting(c->item->parents->item, c->item, "%s why? %s %05x at %s %05x\n", 0);
#if 0
				for (struct commit_list *i = ph; i && i != c;
					i = i->item->parents) {
					i->item->object.flags |= PARENT2;
#if TRACE
fprintf(stderr, "___i2 %s\n", find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV));
#endif

//					unmark_uninteresting(h, NULL, "%s Icm %s %05x\n", 0);
//					i->item->object.flags &= ~UNINTERESTING;
					mark_merged_uninteresting(i->item, c->item, "%s CMB %s %05x at %s %05x\n", 0);
				}
#endif
				break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | UNINTERESTING)) == (PARENT1 | UNINTERESTING)) {
				/* cross merging from before the common ancestor is not a backport,
				 * but a merge of an additional feature; ignore it.
				 */
#if TRACE_OTHERTOPIC
fprintf(stderr, " ... %s is additional feature. not a backport due to %s\n",
			chex(p->item), chex(c->item->parents->item));
#endif
#define SHOW_ADDITIONAL_TOPICS
#ifdef SHOW_ADDITIONAL_TOPICS
				union tuple_flags f =
					{ .topic = { .update = 0, .id = mi->topic.count, }, };

				struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f);
				if (mi->have_gen & mi->want_mermaid_graph) {
					index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
					index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
				}
				unmark_uninteresting(p->item, pm->item, "%s TOP %s %05x from %s %05x\n", 0);
				// mark_merged_uninteresting(ph->item, pm->item, "%s Top %s %05x from %s %05x\n", 0);

				for (struct commit_list *i = p; i && i != c->item->parents;
					i = i->item->parents) {
#if TRACE
fprintf(stderr, " ... %s is additional change %05x\n",
			find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV), i->item->object.flags);
#endif
					unmark_uninteresting(i->item, NULL, "%s Top %s %05x\n", 0);
					mark_merged_uninteresting(r, i->item, i->item, "%s top %s %05x from %s %05x\n", 0);
					i->item->object.flags |= OTHERTOPIC;
				}
#endif
				REALLOC_ARRAY(mi->topic.info, mi->topic.count+1);
				struct topic_info zero = {0};
				mi->topic.info[mi->topic.count++] = zero;
				break;
//				mark_merged_uninteresting(c->item, *cross_merged_at, "%s CMA %s %05x at %s %05x\n", 0);
//				if (c->item == common_ancestor)
					/* cross merging from the same ancestor is not a backport,
					* but a merge of an additional feature; ignore it.
					*/
//					break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | PARENT2)) == PARENT2) {
#if TRACE
fprintf(stderr, " ... not originating at HEAD trunk. this is a sub-topic.\n");
#endif
				/* If the cross merge does not originate in the HEAD trunk,
				 * it is not a backport, but branch developemnt; ignore it
				 */
				if (mi->format & SUBTOPIC) {
					struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_SUBTOPIC], p->item, pm->item, f_none);
					if (mi->have_gen & mi->want_merge_graph) {
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, p->item), mi, P_SUBTOPIC, t)->exit = 1;
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_SUBTOPIC, t)->exit = 0;
					}

					unmark_uninteresting(p->item, NULL, "%s subtop %s %05x\n", 0);
					for (struct commit_list *i = p; i && i != c->item->parents;
						i = i->item->parents) {
						i->item->object.flags |= SUBTOPIC;
						mark_merged_uninteresting(r, i->item, p->item, "%s subtop %s %05x from %s %05x\n", 0);
					}
				}
				// mark_merged_uninteresting(c->item, p->item, "%s subtop %s %05x from %s %05x\n", 0);
				break;
			} else {
				/* Intermediate commit, not particularly significant */
#if TRACE
// fprintf(stderr, " ... intermediate commit %s parent %s parent flags %05x\n",
// 		find_unique_abbrev(&c->item->object.oid, DEFAULT_ABBREV),
// 		find_unique_abbrev(&c->item->parents->item->object.oid, DEFAULT_ABBREV),
// 		c->item->parents->item->object.flags & (PARENT1 | PARENT2 | UNINTERESTING)
// 		);
#endif
			}
		}
	}
	trace2_region_leave_printf("reach", "Classify Merges", NULL,
		"%d commits visited", num_visited);
}

static void scan_for_cross_merge_gen(
		struct repository *r,
		struct commit_list *cmaq,
		struct parent_list *cmam,
		struct commit *common_ancestor,
		struct commit *h,
		struct merge_insight *mi)
{

	// struct commit *h = common_ancestor;
	unsigned head_extension_flags = PARENT1;
	int num_visited = 0;
	int notfound = 1;
	trace2_region_enter("reach", "Classify Merges", NULL);
	union tuple_flags backport_counter = { .backport = { .id = 0, }};

	assert(mi);
	int want_first_backport = mi->format & MAYSCAN;
	/* For each cursor on a branch feeding into remotehead */
	struct commit_list *p;
	struct parent_list *pm;
	for (p = cmaq, pm = cmam;
		p && pm->item != common_ancestor;
		p = p->next, pm = pm->next) {
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     clasify branch @ %s parent = %s\n"), __FUNCTION__, __FILE__, __LINE__,
		find_unique_abbrev(&pm->item->object.oid, DEFAULT_ABBREV),
		find_unique_abbrev(&p->item->object.oid, DEFAULT_ABBREV));
#endif
		if (!want_first_backport && !(pm->item->object.flags & MAYSCAN)) {
#if TRACE
		fprintf(stderr, _("report from %s at %s:%i     not MAYSCAN %s\n"), __FUNCTION__, __FILE__, __LINE__,
			find_unique_abbrev(&pm->item->object.oid, 7));
#endif
			continue;
		}

		if ((p->item->object.flags &
			(PARENT1 | UNINTERESTING)) == (PARENT1)) {
			/* backporting directly from the HEAD trunk,
				* without a backport branch
				*/
#if TRACE_BACKPORTS
fprintf(stderr, " ... is a trivial backport merged at %s from %s\n",
		chex(pm->item),	chex(p->item));
#endif
			backport_counter.backport.adapted = 0;
			backport_counter.backport.parentnum = pm->parentnum;
			struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_BACKPORT], p->item, pm->item, backport_counter);
			backport_counter.backport.id++;
			if (mi->have_gen & mi->want_mermaid_graph) {
				t->anchor_seq = commit_graph_generation(r, p->item);
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);
				index_commit_tuple(&mi->head_pivots, t->anchor_seq, mi, P_BACKPORT, t)->exit = 1;
				index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_BACKPORT, t)->exit = 0;
			}

#ifdef FIXME_WIP_T6103
			/* special case?? for unrelated merge where head commit dates are all smaller than the branch,
				* so the head trunk is not traversed to common_ancestor; descriptions would be missing
				* on branch heads that are backported into the branch.
				* Without this, t6103."Integrate unrelated topic outdated" shows missing label on adapted commit
				* Should be:
				* |Anonymous (1cffd95e59f0ef33cfd24ebe9c2f31b36b71c002) :warning:|v2 (`start-4-gc88ef86` - c88ef861e81a7bec8220b9904923e0b8c7a160f0)|v3 (`A-V3` - 1cffd95e59f0ef33cfd24ebe9c2f31b36b71c002)|[`v2`..`v3`](../compare/c88ef861e81a7bec8220b9904923e0b8c7a160f0..1cffd95e59f0ef33cfd24ebe9c2f31b36b71c002)|:stop_sign:|
				*                                                                      ^^^^^^^^^
				*/
			if (!common_ancestor & !!mi & !!mi->describe.slab_size) {
				struct commit *bphead = fixme_get_merge_parent(c->item, FIXME_MERGE_PARENT_NUM);
				notfound = repo_parse_commit_gently(r, bphead, 0);
				assert(!notfound);
				if (notfound)
					repo_parse_commit_or_die(r, bphead);
				describe_update_data(r, &mi->describe, bphead, c->item->parents->next);
			}
#endif
			if (want_first_backport) break;
			continue;
		} else if (p->item->object.flags & OTHERTOPIC) {
			union tuple_flags f_topic_update = { .topic = { .update = 1, }, };
			/* FIXME: Remove topic update, replace with lookup_prev_merge */
			if (mi->want_merge_graph) {
				f_topic_update.topic.id = *topic_peek(&mi->topic.slab, p->item);
				f_topic_update.topic.updateid = mi->topic.info[f_topic_update.topic.id].updates;
	//	fprintf(stderr,_("report from %s at %s:%i topic.id=%u\n"), __FUNCTION__, __FILE__, __LINE__, f_topic_update.topic.id);
				assert(mi->topic.info);
				assert(mi->topic.count > f_topic_update.topic.id);
				mi->topic.info[f_topic_update.topic.id].updates++;
			}


			struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f_topic_update);

			// timestamp_t i_gen = commit_graph_generation(r, i);
			// t->anchor_seq = i_gen;
			if (mi->have_gen & mi->want_mermaid_graph) {
				index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
				index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
			}
			unmark_uninteresting(p->item, NULL, "%s UTop %s %05x\n", 0);
			mark_merged_uninteresting(r, p->item, p->item, "%s utop %s %05x from %s %05x\n", 0);
			continue;
		} else if (p->item->object.flags & SUBTOPIC) {
			/* subtopic update */
			continue;
		}

		/* descend down history until h.date */
		for (struct commit_list *c = p; c && c->item->parents;
			c = c->item->parents) {

			if (mi->want_merge_graph)
			/* Store as topic ID */
			*topic_at(&mi->topic.slab, c->item) = mi->topic.count;

			notfound = repo_parse_commit_gently(r,c->item->parents->item,1);
			assert(!notfound);
			if (notfound)
				repo_parse_commit_or_die(r, c->item->parents->item);
			num_visited++;

			//if (mi && mi->describe.slab_size)
			//	describe_update_data(r, &mi->describe, c->item->parents->item, c->item->parents);

			/* Scan the HEAD branch down to meet the cross merge cursor */
			/* FIXME: Limit this search when the commit graph is available ?
			 * may not be effective, because a search needs to go down to beginning of time
			 * it what's being merged is a topic from an unrelated branch.
			 * It may be possible that the unrelated branch is really deep. Limit the search
			 * by an absolute depth? Maybe 1000 or 10000 commits, or 1year, and if the topic is deeper,
			 * just declare it a "Old Topic"?
			 * As it is, the search will take some time in the worst case, but the labelling will
			 * be consistent, "Topic #xx"
			 */
			assert(c);
			assert(c->item);
			assert(c->item->parents);
			timestamp_t citem_gen = commit_graph_generation(r, c->item->parents->item);
			if (h)
			for (;h->parents && citem_gen < commit_graph_generation(r, h);) {
				num_visited++;
				if (mi && mi->describe.slab_size)
					describe_update_data(r, &mi->describe, h, h->parents, DECORATION_REF_TAG);
				h = h->parents->item;
				h->object.flags |= head_extension_flags;
				if (h == common_ancestor)
					head_extension_flags = (PARENT1 | UNINTERESTING);

				notfound = repo_parse_commit_gently(r,h,1);
				assert(!notfound);
				if (notfound)
					repo_parse_commit_or_die(r, h);
			}
			// assert(commit_graph_generation(r, h) <= citem_gen);
#if TRACE_OTHERTOPIC
if (mi->want_merge_graph)
fprintf(stderr, "___e1 %s h.date=%lu %05x b(%s).date=%lu %05x branch at %s\n",
		find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV), h->date,
		h->object.flags,
		find_unique_abbrev(&c->item->parents->item->object.oid, DEFAULT_ABBREV), c->item->parents->item->date,
		c->item->parents->item->object.flags,
		find_unique_abbrev(&p->item->object.oid, DEFAULT_ABBREV));
#endif

			if (c->item->parents->item->object.flags & OTHERTOPIC) {

				union tuple_flags f_topic =
					{ .topic = { .update = 0, .id = mi->topic.count, }, };
				struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f_topic);
				if (mi->have_gen & mi->want_mermaid_graph) {
					index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
					index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
				}

				for (struct commit_list *i = p; i && i != c->item->parents;
					i = i->item->parents) {
#if TRACE
fprintf(stderr, " ... %s is additional change %05x\n",
			find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV), i->item->object.flags);
#endif
					unmark_uninteresting(i->item, NULL, "%s BTop %s %05x\n", 0);
					mark_merged_uninteresting(r, i->item, i->item, "%s btop %s %05x from %s %05x\n", 0);
					i->item->object.flags |= OTHERTOPIC;
				}
				REALLOC_ARRAY(mi->topic.info, mi->topic.count+1);
				struct topic_info zero = {0};
				mi->topic.info[mi->topic.count++] = zero;
				break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | UNINTERESTING)) == (PARENT1)) {
#if TRACE_BACKPORTS
fprintf(stderr, " ... is an adapted backport merged at %s from %s\n",
			chex(pm->item), chex(c->item->parents->item));
#endif
//				mark_uninteresting(ph->item, c->item, "%scm %s %05x to %s %05x\n", 0);
//				mark_merged_uninteresting(c->item, *cross_merged_at, "%s CMA %s %05x at %s %05x\n", 0);

				// add_commit_pair(adapted_backports, c->item->parents->item, pm->item);
				if (mi->format & DRAFT) {
					backport_counter.backport.adapted = 1;
					backport_counter.backport.parentnum = pm->parentnum;

					struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_BACKPORT], c->item->parents->item, pm->item, backport_counter);
					backport_counter.backport.id++;
					if (mi->have_gen & mi->want_mermaid_graph) {
						t->anchor_seq = commit_graph_generation(r, c->item->parents->item);
//	fprintf(stderr,_("report from %s at %s:%i t->anchor_seq=%zu\n"), __FUNCTION__, __FILE__, __LINE__,t->anchor_seq);
						index_commit_tuple(&mi->head_pivots, t->anchor_seq, mi, P_BACKPORT, t)->exit = 1;
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_BACKPORT, t)->exit = 0;
					}
					unmark_uninteresting(p->item, pm->item, "%s Ibp %s %05x at %s %05x\n", 0);
					for (struct commit_list *i = p; i && i != c->item->parents;
						i = i->item->parents) {
						i->item->object.flags |= DRAFT;
						mark_merged_uninteresting(r, i->item, p->item, "%s adapted %s %05x from %s %05x\n", 0);
					}
				}

//				if (c->item->parents->item->parents->next)
//					mark_merged_uninteresting(c->item->parents->item, c->item, "%s why? %s %05x at %s %05x\n", 0);
#if 0
				for (struct commit_list *i = ph; i && i != c;
					i = i->item->parents) {
					i->item->object.flags |= PARENT2;
#if TRACE
fprintf(stderr, "___i2 %s\n", find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV));
#endif

//					unmark_uninteresting(h, NULL, "%s Icm %s %05x\n", 0);
//					i->item->object.flags &= ~UNINTERESTING;
					mark_merged_uninteresting(i->item, c->item, "%s CMB %s %05x at %s %05x\n", 0);
				}
#endif
				break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | UNINTERESTING)) == (PARENT1 | UNINTERESTING)) {
				/* cross merging from before the common ancestor is not a backport,
				 * but a merge of an additional feature; ignore it.
				 */
#if TRACE_OTHERTOPIC
fprintf(stderr, " ... %s is additional feature. not a backport due to %s\n",
			chex(p->item), chex(c->item->parents->item));
#endif
#define SHOW_ADDITIONAL_TOPICS
#ifdef SHOW_ADDITIONAL_TOPICS
				union tuple_flags f =
					{ .topic = { .update = 0, .id = mi->topic.count, }, };

				struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_TOPIC], p->item, pm->item, f);
				if (mi->have_gen & mi->want_mermaid_graph) {
					index_commit_tuple(&mi->head_pivots, GENERATION_NUMBER_ZERO, mi, P_TOPIC, t)->exit = 1;
					index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_TOPIC, t)->exit = 0;
				}
				unmark_uninteresting(p->item, pm->item, "%s TOP %s %05x from %s %05x\n", 0);
				// mark_merged_uninteresting(ph->item, pm->item, "%s Top %s %05x from %s %05x\n", 0);

				for (struct commit_list *i = p; i && i != c->item->parents;
					i = i->item->parents) {
#if TRACE
fprintf(stderr, " ... %s is additional change %05x\n",
			find_unique_abbrev(&i->item->object.oid, DEFAULT_ABBREV), i->item->object.flags);
#endif
					unmark_uninteresting(i->item, NULL, "%s Top %s %05x\n", 0);
					mark_merged_uninteresting(r, i->item, i->item, "%s top %s %05x from %s %05x\n", 0);
					i->item->object.flags |= OTHERTOPIC;
				}
#endif
				REALLOC_ARRAY(mi->topic.info, mi->topic.count+1);
				struct topic_info zero = {0};
				mi->topic.info[mi->topic.count++] = zero;
				break;
//				mark_merged_uninteresting(c->item, *cross_merged_at, "%s CMA %s %05x at %s %05x\n", 0);
//				if (c->item == common_ancestor)
					/* cross merging from the same ancestor is not a backport,
					* but a merge of an additional feature; ignore it.
					*/
//					break;
			} else if ((c->item->parents->item->object.flags &
				(PARENT1 | PARENT2)) == PARENT2) {
#if TRACE
fprintf(stderr, " ... not originating at HEAD trunk. this is a sub-topic.\n");
#endif
				/* If the cross merge does not originate in the HEAD trunk,
				 * it is not a backport, but branch developemnt; ignore it
				 */
				if (mi->format & SUBTOPIC) {
					struct commit_tuple *t = add_commit_tuple(&mi->pivots[P_SUBTOPIC], p->item, pm->item, f_none);
					if (mi->have_gen & mi->want_merge_graph) {
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, p->item), mi, P_SUBTOPIC, t)->exit = 1;
						index_commit_tuple(&mi->branch_pivots, commit_graph_generation(r, pm->item), mi, P_SUBTOPIC, t)->exit = 0;
					}

					unmark_uninteresting(p->item, NULL, "%s subtop %s %05x\n", 0);
					for (struct commit_list *i = p; i && i != c->item->parents;
						i = i->item->parents) {
						i->item->object.flags |= SUBTOPIC;
						mark_merged_uninteresting(r, i->item, p->item, "%s subtop %s %05x from %s %05x\n", 0);
					}
				}
				// mark_merged_uninteresting(c->item, p->item, "%s subtop %s %05x from %s %05x\n", 0);
				break;
			} else {
				/* Intermediate commit, not particularly significant */
#if TRACE
// fprintf(stderr, " ... intermediate commit %s parent %s parent flags %05x\n",
// 		find_unique_abbrev(&c->item->object.oid, DEFAULT_ABBREV),
// 		find_unique_abbrev(&c->item->parents->item->object.oid, DEFAULT_ABBREV),
// 		c->item->parents->item->object.flags & (PARENT1 | PARENT2 | UNINTERESTING)
// 		);
#endif
			}
		}
	}
	trace2_region_leave_printf("reach", "Classify Merges", NULL,
		"%d commits visited", num_visited);
}

struct pivot_sorting_ctx {
	void (*action) (const void *, VISIT, int);
};

/**
 * @brief Ordering by gen, then by kind
 *
 * @param _a left side
 * @param _b  right side
 * @return int -1 if left is less than right, 1 if left is more than right
 */
int merged_insight_pivot_cmp_after(const void *_a, const void *_b)
{
#if 0
	struct pivot_info *a = (struct pivot_info *)_a;
	struct pivot_info *b = (struct pivot_info *)_b;

	int a_cmp_b = (a->gen>b->gen) - (b->gen>a->gen);

#else
	timestamp_t a = ((struct pivot_info*)_a)->gen;
	timestamp_t b = ((struct pivot_info*)_b)->gen;

	int a_cmp_b = (a>b) - (b>a);
	return a_cmp_b + !a_cmp_b;
#endif
	if (!a_cmp_b) {
		int ak = ((struct pivot_info*)_a)->kind;
		int bk = ((struct pivot_info*)_b)->kind;

		int ak_cmp_bk = (ak>bk) - (bk>ak);

		fprintf(stderr,_("report from %s at %s:%i %lu.%u ? %lu.%u = %i\n"), __FUNCTION__, __FILE__, __LINE__,
			a, ak, b, bk, ak_cmp_bk + !ak_cmp_bk);
		assert(ak_cmp_bk - !ak_cmp_bk);
		return ak_cmp_bk - !ak_cmp_bk;
	}
	fprintf(stderr,_("report from %s at %s:%i %lu ? %lu = %i\n"), __FUNCTION__, __FILE__, __LINE__, a, b, a_cmp_b);
	return a_cmp_b;
}

int merged_insight_pivot_cmp_before(const void *_a, const void *_b)
{
#if 0
	struct pivot_info *a = (struct pivot_info *)_a;
	struct pivot_info *b = (struct pivot_info *)_b;

	int a_cmp_b = (a->gen>b->gen) - (b->gen>a->gen);

#else
	timestamp_t a = ((struct pivot_info*)_a)->gen;
	timestamp_t b = ((struct pivot_info*)_b)->gen;

	int a_cmp_b = (a>b) - (b>a);
	return a_cmp_b - !a_cmp_b;
#endif
	if (!a_cmp_b) {
		int ak = ((struct pivot_info*)_a)->kind;
		int bk = ((struct pivot_info*)_b)->kind;

		int ak_cmp_bk = (ak>bk) - (bk>ak);

		fprintf(stderr,_("report from %s at %s:%i %lu.%u ? %lu.%u = %i\n"), __FUNCTION__, __FILE__, __LINE__,
			a, ak, b, bk, ak_cmp_bk + !ak_cmp_bk);
		assert(ak_cmp_bk - !ak_cmp_bk);
		return ak_cmp_bk - !ak_cmp_bk;
	}
	fprintf(stderr,_("report from %s at %s:%i %lu ? %lu = %i\n"), __FUNCTION__, __FILE__, __LINE__, a, b, a_cmp_b);
	return a_cmp_b;
}

static struct mip_data {
	struct merge_insight *mi;
	timestamp_t merging_seq;
	unsigned draftnum, topicnum;
} mip;

static void merge_insight_pivots_number_drafts(const void *np, VISIT which, int depth)
{
	struct pivot_info *i;

	switch (which) {
		case preorder:
		case endorder:
			break;
		case postorder:
		case leaf:
			i = *(struct pivot_info**) np;
			switch (i->kind) {
				case P_DRAFT:
					if (!i->exit) {
						i->tuple->flags.draftttt.id = mip.mi->pivots[i->kind].count - ++mip.draftnum;
//fprintf(stderr, "merge %i enter %i count %u\n", i->tuple->flags.draftttt.mergenum, i->tuple->flags.draftttt.id, mip.mi->pivots[i->kind].count);
					}
					break;
				case P_PREVMERGE:
					if (!i->exit) {
						mip.draftnum = 0;
//fprintf(stderr, "draft reset\n");
					}
					break;
				default:
					break;
			}
			break;
	}
}

/**
 * @brief Merges events from the branch pivots collection into the
 * 			head collection, so they are aligned on the same gen timeline.
 * @raisewarning: not reentrant; uses statics mip_mi and merging_seq
 *
 */
static void merge_insight_pivots(const void *np, VISIT which, int depth)
{
	struct pivot_info *i;
	struct pivot_info **at;

	switch (which) {
		case preorder:
		case endorder:
			return;
		case postorder:
		case leaf:
			i = *(struct pivot_info**) np;
			switch (i->kind) {
				case P_SUBTOPIC:
					/*
					 * the i->gen is on the merged branch timeline, not comparable with
					 * seq, which is on the head timeline.
					 * Use flags.subtopic.exit to mark the exit/branch and entrance/merge
					 * points, and assign an exit_seq from the head timeline.
					 */
					//if (!i->tuple->flags.subtopic.exit) {
					//	i->exit = 1;
					//	i->tuple->exit_seq = seq;
					//	i->tuple->flags.subtopic.exit = 1;
					//}
					/* fallthrough */
					// at = tfind(&i->tuple->anchor_seq, &mip.mi->head_pivots, timestamp_cmp);
					// assert(at);

					i->gen = mip.merging_seq;
//	fprintf(stderr,_("report from %s at %s:%i insert %lu %u\n"), __FUNCTION__, __FILE__, __LINE__, i->gen, i->exit);
					if (unlikely(!(at = tsearch(i, &mip.mi->head_pivots, merged_insight_pivot_cmp_after))))
						die("out of memory");
					assert(*at == i && "inserting branch events into head_pivots should not lose events");
					break;


				case P_TOPIC:
//fprintf(stderr, _("report from %s at %s:%i @ %lu %u\n"), __FUNCTION__, __FILE__, __LINE__, mip.merging_seq, i->exit);
					if (!i->exit & !mip.mi->topic.info[i->tuple->flags.topic.id].order) {
						//*topic_at(&mip.mi->topic.slab, i->tuple->at->parents->next->item) = ++mip.topicnum;
						mip.mi->topic.info[i->tuple->flags.topic.id].order = ++mip.topicnum;
						// i->tuple->flags.topic.id = mip.topicnum;
					//} else if (!i->exit & i->tuple->flags.topic.update) {
					//	mip.mi->topic.info[i->tuple->flags.topic.id].order = mip.topicnum;
					}

					i->gen = mip.merging_seq;
//	fprintf(stderr,_("report from %s at %s:%i insert %lu\n"), __FUNCTION__, __FILE__, __LINE__, i->gen);
					if (unlikely(!(at = tsearch(i, &mip.mi->head_pivots, merged_insight_pivot_cmp_after))))
						die("out of memory");
					assert(*at == i && "inserting branch events into head_pivots should not lose events");
					break;
				case P_BACKPORT:
				case P_PREVMERGE:
					mip.merging_seq = i->tuple->anchor_seq > mip.merging_seq ? i->tuple->anchor_seq : mip.merging_seq;
					i->gen = mip.merging_seq;
//	fprintf(stderr,_("report from %s at %s:%i insert %lu\n"), __FUNCTION__, __FILE__, __LINE__, i->gen);
					if (unlikely(!(at = tsearch(i, &mip.mi->head_pivots, merged_insight_pivot_cmp_after))))
						die("out of memory");
					assert(*at == i && "inserting branch events into head_pivots should not lose events");
					break;
				case P_DRAFT:
					// at = tfind(&i->tuple->anchor_seq, &mip.mi->head_pivots, merged_insight_pivot_cmp_after);
					// assert(at);
					// assert(at->gen == i->tuple->anchor_seq);
					i->gen = mip.merging_seq - 1;
//					i->gen = i->tuple->anchor_seq > mip.merging_seq ? i->tuple->anchor_seq - 1: mip.merging_seq - 1;
					// i->gen = i->tuple->anchor_seq;
					// i->gen = i->tuple->anchor_seq;
					// mip.merging_seq = i->tuple->anchor_seq > mip.merging_seq ? i->tuple->anchor_seq : mip.merging_seq;
					i->gen = mip.merging_seq;
					// mip.merging_seq = i->tuple->anchor_seq > mip.merging_seq ? i->tuple->anchor_seq : mip.merging_seq;
//	fprintf(stderr,_("report from %s at %s:%i insert %lu\n"), __FUNCTION__, __FILE__, __LINE__, i->gen);
					if (unlikely(!(at = tsearch(i, &mip.mi->head_pivots, merged_insight_pivot_cmp_after))))
						die("out of memory");
					assert(*at == i && "inserting branch events into head_pivots should not lose events");
					break;
			}
/*
			if (!mip.merging_seq) {
				// 1st branch event
				mip.merging_seq = i->gen;
			}
*/
			break;
	}

}

static void nop(void *p) {}
static void merge_insights(struct merge_insight *mi)
{
	/* FIXME: head_pivots are merged, but not used in "git show..."
	 */
	struct mip_data d = {.mi = mi, .merging_seq = GENERATION_NUMBER_ZERO,
		.draftnum = 0,
		.topicnum = 0,};
	mip = d;
	twalk(mi->branch_pivots, merge_insight_pivots);
	tdestroy(mi->branch_pivots, nop);
	mi->branch_pivots = NULL;
	if (mi->pivots[P_DRAFT].count)
		twalk(mi->head_pivots, merge_insight_pivots_number_drafts);


}

/*
 * Adds the given flags to a commit, but also for replacements (grafts),
 * it adds the HISTLINK flag to mark the repository (history-link) boundary,
 * and records the graft mapping.
 */
static void mark_as_parent(struct repository *r, struct grafts *grafts, struct commit *h, unsigned int flags)
{
	/* If the PARENT1 commit is a graft, work on the original instead */
	const struct object_id *repl = lookup_replace_object(r, &h->object.oid);
	if (repl != &h->object.oid) {
		struct commit *rh = lookup_commit(r, repl);
		/* techically, this is merely a graft - the flag should mean "HISTLINK_OR_GRAFT"*/
		/* FIXME: I think the search can end at this graft. */
		h->object.flags |= HISTLINK;
		rh->object.flags |= flags;
		/*
		 * The grafts are recorded to track nested linked histories
		 */
		*grafts_at(grafts, rh) = h;
	}
	h->object.flags |= flags;
}

/* FIXME: if the common_ancestor is not needed (ie, merge base found first), eg.
 * if not displaying a merge graph or showing exact conflict labels, the search
 * can end as soon as the merge base is found.
 * If insight != NULL, ALL P_BACKPORTS and P_TOPIC will be reported.
 * if insight->format & HISTORICAL, tree will be scanned. P_PREVMERGES reported
 * if HISTORICAL & DRAFT, P_DRAFTS will also be reported
 * if format & SUBTOPICS, P_SUBTOPICS will also be reported
 *
 * TODO: add a mode to stop searching backports when 1st is found, for depend.c
 */
static struct commit *repo_get_merge_pivots_by_gen(struct repository *r,
					 int *visited,
					 struct commit *head,
					 struct commit *branch,
					 struct commit **base_ptr,
					 struct merge_insight *insight)
{
	struct commit *h = head;
	struct commit *b = branch;
	struct commit *common_ancestor;
	int num_visited = 0;
	int notfound;
	int want_cross_merge_info = !!insight;

	/* cross-merge-at: q=queue, qc=queue cursor; cmam = cross merge at merge */
	struct commit_list *cmaq = NULL, **cmaq_tail = &cmaq;
	// struct commit_list *cmaq = NULL, *cmaqc = NULL, **cmaq_tail = &cmaq, **cmaqc_tail = &cmaqc;
	struct parent_list *cmam = NULL, **cmam_tail = &cmam;
	// struct commit *cma, *cmf;

	struct grafts grafts;
	assert(base_ptr);
//	assert(corrected_commit_dates_enabled(r));
	notfound = repo_parse_commit_gently(r, b, 0);
	assert(!notfound);
	if (notfound)
		if (repo_parse_commit(r, b))
			return NULL;
	assert(b->object.parsed);
	*base_ptr = NULL;

	init_grafts(&grafts);

//	b->object.flags |= PARENT2;
	do {
		mark_as_parent(r, &grafts, h, PARENT1);
#if TRACE
fprintf(stderr, " consider H: %s\n", find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV));
if (h->object.flags & UNINTERESTING) {
	fprintf(stderr, "was UNINTERESTING: %s\n", find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV));
}
#endif
		unmark_uninteresting(h, NULL, "%s  IH %s %05x\n", 0);
		notfound = repo_parse_commit_gently(r, h, 0);
		assert(!notfound);
		if (notfound)
			repo_parse_commit_or_die(r, h);

		/* workaround for commit-graph to reuse the same commit cache */
		if (h->parents)
			h->parents->item->object.flags &= ~PARENT1;

		num_visited++;
		mark_merged_uninteresting_non_parent2(r, h, h, "%s   H %s %05x from %s %05x\n", 0);
		// mark_merged_uninteresting(r, h, h, "%s   H %s %05x from %s %05x\n", 0);
		timestamp_t h_gen = commit_graph_generation(r, h);
		timestamp_t b_gen;
		for (b_gen = commit_graph_generation(r, b);
			h_gen <= b_gen;	b_gen = commit_graph_generation(r, b), num_visited++)
		{
			mark_as_parent(r, &grafts, b, PARENT2);
			unmark_uninteresting(b, NULL, "%s  IB %s %05x\n", 0);
#if TRACE
fprintf(stderr, "___2 %s f=%05x\n", find_unique_abbrev(&b->object.oid, DEFAULT_ABBREV), b->object.flags);
				// unmark_uninteresting(b->parents->item, NULL, "%s  IBP %s %05x\n", 0);
#endif
			if (b->parents && b->parents->next) {
				// unmark_uninteresting(b->parents->item, NULL, "%s  IBP %s %05x\n", 0);
				mark_merged_uninteresting(r, b, b, "%s CMHp %s %05x from %s %05x\n", 0);
				if (want_cross_merge_info) {
					unsigned pn = 0;
					for(struct commit_list *p = b->parents->next; p ; p = p->next, ++pn) {
						repo_parse_commit_or_die(r, p->item), num_visited++;

						// mark_uninteresting(p->item, b, "%s CMH %s %05x from %s %05x\n", 0);
						// FIXME: store pn together with cmam
						cmam_tail = parent_list_append(b, cmam_tail, pn);
						cmaq_tail = commit_list_append(p->item, cmaq_tail);
						//cmaqc_tail = commit_list_append(p->item, cmaqc_tail);
					}
				}
			}
#if TRACE
fprintf(stderr, _("report from %s at %s:%i h=%s b=%s (b == h)=%i\n"), __FUNCTION__, __FILE__, __LINE__, rua(r, h), rua(r, b), (b == h));
#endif
			if ((!!b->parents & !!insight) && insight->describe.slab_size)
				describe_update_data(r, &insight->describe, b, b->parents, DECORATION_NONE);

//			if (b->object.flags & PARENT1) {
//				assert (b == h);
			if (b == h) {
				assert(b->object.flags & PARENT2);
				h = b;
				break;
			}
			if (!b->parents)
				break;

//			describe_update_data(r, &insight->describe, b, b->parents);

#if TRACE
fprintf(stderr, "___2 next = %s\n", find_unique_abbrev(&b->parents->item->object.oid, DEFAULT_ABBREV));
#endif

			b = b->parents->item;
			notfound = repo_parse_commit_gently(r,b,0);
			assert(!notfound);
			if (notfound)
				repo_parse_commit_or_die(r, b);
		}
		if (!h->parents)
			break;
		if (h_gen <= b_gen)
			break;
		if (insight && insight->describe.slab_size)
			describe_update_data(r, &insight->describe, h, h->parents, DECORATION_REF_TAG);
		h = h->parents->item;
	} while (1);

	if (h == b) {
		struct commit **ca_graft_location = grafts_peek(&grafts, h);
		common_ancestor = ca_graft_location ? *ca_graft_location : h;
	} else
		common_ancestor = NULL;

	/*
	 * Classify and select commits to display (only if graph is requested)
	 */
	if (want_cross_merge_info) {
		*base_ptr = select_merged_bases(r, head, common_ancestor,
			&cmaq_tail, &cmam_tail,
			insight);

		select_merged_work(branch, *base_ptr);
		if (insight->format & HISTORICAL)
			scan_for_cross_merge_gen(r, cmaq, cmam, common_ancestor, head, insight);
	} else
		*base_ptr = select_merged_bases(r, head, NULL, NULL, NULL, NULL);

	if (*base_ptr) {
//	(*base_ptr)->object.flags &= ~UNINTERESTING;
		unmark_uninteresting(*base_ptr, NULL, "%s IMB %s %05x\n", 0);
#if TRACE
fprintf(stderr, "___IMB2 %s %05x\n", find_unique_abbrev(&(*base_ptr)->object.oid, DEFAULT_ABBREV), (*base_ptr)->object.flags);
#endif
	}

	free_parent_list(cmam);
	free_commit_list(cmaq);

	if (h->parents) {
//		mark_uninteresting(h->parents->item, h, "%s  CA %s %05x at %s %05x\n", 0);
//		mark_merged_uninteresting(h, h, "%s  CA %s %05x at %s %05x\n", 0);
		for(struct commit_list *i = h->parents; i ; i = i->next)
			i->item->object.flags |= UNINTERESTING;
	}

	unmark_uninteresting(h, NULL, "%s ICA %s %05x\n", 0);
	*visited = num_visited;
	if (insight && insight->want_mermaid_graph)
		merge_insights(insight);
#if 0
	util_debug_interrupted_head(head, common_ancestor);
#endif
//	h->object.flags &= ~UNINTERESTING;
	assert(!base_ptr || !*base_ptr || !((*base_ptr)->object.flags & UNINTERESTING));
	assert((!(branch->object.flags & UNINTERESTING) || (insight && !(insight->format & RESULT)))
		&& "Don't look at UNINTERESTING branches unless in order to compute merge_count (ie, RESULT not set)");
#ifdef TRACE_BASE_CA
	fprintf(stderr, "%s: : : %s into %s > base = %s ca = %s\n",
		__FUNCTION__,
		chex(branch), chex(head),
		base_ptr && *base_ptr ? chex(*base_ptr) : "none",
		common_ancestor ? chex(common_ancestor) : "none");
#endif
	clear_grafts(&grafts);
	return common_ancestor;
}

/*
 * Commit-graph creation calls repo_get_merge_pivots_unsorted with dirty flags.
 * this function clears the PARENT1 flags to allow
 * repo_get_merge_pivots_unsorted to work when called repeatedly.
 */
static void workaround_for_merge_counts(struct commit *branch)
{
	for (struct commit *c = branch; (!!c->parents) & c->object.parsed; c = c->parents->item)
		c->object.flags &= ~PARENT1;
}

/*
 * FIXME: When called from log-tree.c (git show), fail
 * gently. tell caller that operation cannot be completed
 * This function *will fail* if any cached commits have the PARENT1
 * flag set before it is called.
 * FIXME: why does v5.18-rc4-32-gda1b4042bde22 show da609e as a backport of the CA?
 *
 * Merge graph:
    *   v5.18-rc4-32-gda1b4042bde22 (Linus Torvalds) Merge tag 'usb-5.18-rc5' of git://git.kernel.org/pub/scm/linux/kernel/git/gregkh/usb (This Commit)
    |\
    | * v5.18-rc1-28-g03e607cbb2931 (Sean Anderson / Greg Kroah-Hartman) usb: phy: generic: Get the vbus supply (Branch)
    | *   v5.18-rc1-25-gda609eda81a8b (Greg Kroah-Hartman) Merge tag 'usb-serial-5.18-rc4' of https://git.kernel.org/pub/scm/linux/kernel/git/johan/usb-serial into usb-linus (Adapted Backport #1 Merge)
    | |\
    | | * e23e50e7acc8d (Kees Cook / Johan Hovold) USB: serial: whiteheat: fix heap overflow in WHITEHEAT_GET_DTR_RTS
    | | * 35a923a0b329c (Bruno Thomsen / Johan Hovold) USB: serial: cp210x: add PIDs for Kamstrup USB Meter Reader
    | | * b4a64ed6e7b85 (Slark Xiao / Johan Hovold) USB: serial: option: add support for Cinterion MV32-WA/MV32-WB
    | | * f32c5a0423400 (Daniele Palmas / Johan Hovold) USB: serial: option: add Telit 0x1057, 0x1058, 0x1075 compositions
    | |/
    * / v5.18-rc4-31-ge9512f3668b70 (Linus Torvalds) Merge tag 'scsi-fixes' of git://git.kernel.org/pub/scm/linux/kernel/git/jejb/scsi (Merge Head)
    |/
    * v5.18-rc1 (Linus Torvalds) Linux 5.18-rc1 (Common Ancestor, Adapted Backport #1 Origin, tag: v5.18-rc1)
 */

/* FIXME: This commit shows an incomplete purpose, with adapted backport from CA:

    *   v5.18-rc4-21-g38d741cb70b30 (Linus Torvalds) Merge tag 'drm-fixes-2022-04-29' of git://anongit.freedesktop.org/drm/drm (This Commit)
    |\
    | *   v5.18-rc4-3-g9d9f720733b7e (Dave Airlie) Merge tag 'amd-drm-fixes-5.18-2022-04-27' of https://gitlab.freedesktop.org/agd5f/linux into drm-fixes (Branch, Add Topic #2)
    | |\
    | | * fb8cc3318e47e (Prike Liang / Alex Deucher) drm/amdgpu: keep mmhub clock gating being enabled during s2idle suspend (Topic #2)
    | *   v5.18-rc4-2-g22c73ba44bb05 (Dave Airlie) Merge tag 'drm-intel-fixes-2022-04-28' of git://anongit.freedesktop.org/drm/drm-intel into drm-fixes (Adapted Backport #1 Merge)
    | |\
    | | * f7e1089f43761 (Ville Syrj<C3><A4>l<C3><A4> / Joonas Lahtinen) drm/i915/fbc: Consult hw.crtc instead of uapi.crtc
    | | * 4ae4dd2e26fdf (Imre Deak / Joonas Lahtinen) drm/i915: Fix SEL_FETCH_PLANE_*(PIPE_B+) register addresses
    | | * c05d8332f5d23 (Jouni H<C3><B6>gander / Joonas Lahtinen) drm/i915: Check EDID for HDR static metadata when choosing blc
    | | * ed911c9f9dcb2 (Hans de Goede / Joonas Lahtinen) drm/i915: Fix DISP_POS_Y and DISP_HEIGHT defines
    | * |   v5.18-rc4-1-g43f2c104f0e8a (Dave Airlie) Merge tag 'drm-misc-fixes-2022-04-27' of git://anongit.freedesktop.org/drm/drm-misc into drm-fixes (Add Topic #1, refs/conflicts/l/v1/43f2c104f0e8a723d
a72cf2b63f85008ec827fe2)
    | |\ \
    | | |/
    | |/|
    | | * dc3ae06c5f217 (Samuel Holland / Maxime Ripard) drm/sun4i: Remove obsolete references to PHYS_OFFSET (Topic #1)
    * | v5.18-rc4-20-g249aca0d3d631 (Linus Torvalds) Merge tag 'net-5.18-rc5' of git://git.kernel.org/pub/scm/linux/kernel/git/netdev/net (Merge Head)
    |/
    * v5.18-rc4 (Linus Torvalds) Linux 5.18-rc4 (Common Ancestor, Adapted Backport #1 Origin, tag: v5.18-rc4)
*/
static struct commit *repo_get_merge_pivots_unsorted(
					 struct repository *r,
					 int *visited,
					 struct commit *head,
					 struct commit *branch,
					 struct commit **base_ptr,
					 struct merge_insight *insight)
{
	struct commit *h = head;
	struct commit *b = branch;
	struct commit *common_ancestor = NULL;
	int num_visited = 0;
	int want_cross_merge_info = !!insight;

	/* cross-merge-at: q=queue, cmam = cross merge at merge */
	struct commit_list *cmaq = NULL,**cmaq_tail = &cmaq;
	struct parent_list *cmam = NULL, **cmam_tail = &cmam;

	struct grafts grafts;
	assert(base_ptr);
	*base_ptr = NULL;

	if (repo_parse_commit(r, b))
		return NULL;

	init_grafts(&grafts);
	workaround_for_merge_counts(branch);
	mark_as_parent(r, &grafts, b, PARENT2);
	do {
		mark_as_parent(r, &grafts, h, PARENT1);
		// h->object.flags |= PARENT1;
#if TRACE
fprintf(stderr, " consider H: %s date=%li\n", find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV), h->date);
if (h->object.flags & UNINTERESTING) {
	fprintf(stderr, "was UNINTERESTING: %s\n", find_unique_abbrev(&h->object.oid, DEFAULT_ABBREV));
}
#endif
//		h->object.flags &= ~UNINTERESTING;
		unmark_uninteresting(h, NULL, "%s  IH %s %05x\n", 0);
		assert (h->object.flags & PARENT1);
		repo_parse_commit_or_die(r, h);
		num_visited++;
//		if (h->parents)
		// mark_merged_uninteresting_non_parent2(r, h, h, "%s   H %s %05x from %s %05x\n", 0);
		mark_merged_uninteresting(r, h, h, "%s   H %s %05x from %s %05x\n", 0);
		for(int keep_going = 1; !!b & !!keep_going;)
		{
			mark_as_parent(r, &grafts, b, PARENT2);
#if TRACE
fprintf(stderr, "___2 %s f=%05x date=%li\n", find_unique_abbrev(&b->object.oid, DEFAULT_ABBREV), b->object.flags, b->date);
#endif
			/* To collect insight on the shape and nature of the main merge,
			 * into HEAD, each merge commit on the merged branch is explored.
			 * For each explored merge, store:
			 *   - the commit where it was merged into b (cmam, cmam_tail)
			 *   - the commit that was merged into b (cmaq, cmaq_tail)
			 *   - a cursor traversing ancestors (cmaqc, cmaqc_tail)
			 * 
			 * At each b, advance the search cursors to the same date as h. When any
			 * cursor is a commit on H, that's the commit of H that was cross-merged into
			 * b (along with the commits from H the cmaq commit)
			 */
			if (b->parents && b->parents->next) {
				mark_merged_uninteresting(r, b, b, "%s CMHp %s %05x from %s %05x\n", 0);
				if (want_cross_merge_info) {
					unsigned pn = 0;
					for(struct commit_list *p = b->parents->next; p ; p = p->next, ++pn) {
						repo_parse_commit_or_die(r, p->item), num_visited++;
						// mark_uninteresting(p->item, b, "%s CMH %s %05x from %s %05x\n", 0);
						cmam_tail = parent_list_append(b, cmam_tail, pn);
						cmaq_tail = commit_list_append(p->item, cmaq_tail);
					}
				}
			}
			if (insight && ((!!b->parents) & (!!insight->describe.slab_size)))
				describe_update_data(r, &insight->describe, b, b->parents, DECORATION_NONE);
			if (b->object.flags & PARENT1) {
				assert(b->object.flags & PARENT2);
				h = b;
				break;
			}
			int cmpres = compare_commits_by_commit_date(b, h, NULL);
			if (!b->parents || (cmpres > 0))
				keep_going = 0;
			if (b->parents)
				b = b->parents->item;

			repo_parse_commit_or_die(r, b);
			num_visited++;
#if TRACE
fprintf(stderr, "___2 next = %s\n", find_unique_abbrev(&b->parents->item->object.oid, DEFAULT_ABBREV));
#endif
		}
		if (h->object.flags & PARENT2) {
			struct commit **ca_graft_location = grafts_peek(&grafts, h);
			common_ancestor = ca_graft_location ? *ca_graft_location : h;
			break;
		}
		if (!h->parents) {
			if (!b->parents)
				break;
		}
		else {
			if (insight && insight->describe.slab_size)
				describe_update_data(r, &insight->describe, h, h->parents, DECORATION_REF_TAG);
			h = h->parents->item;
		}
	} while (1);

	/*
	 * Classify and select commits to display (only if graph is requested)
	 */
	if (insight) {
		*base_ptr = select_merged_bases(r, head, common_ancestor,
			&cmaq_tail, &cmam_tail,
			insight);
		select_merged_work(branch, *base_ptr);
		if (insight->format & HISTORICAL)
			scan_for_cross_merge(r, cmaq, cmam, common_ancestor, head, insight);
	} else
		*base_ptr = select_merged_bases(r, head, NULL, NULL, NULL, NULL);

	if (*base_ptr) {
//	(*base_ptr)->object.flags &= ~UNINTERESTING;
		unmark_uninteresting(*base_ptr, NULL, "%s IMB %s %05x\n", 0);
#if TRACE
fprintf(stderr, "___IMB2 %s %05x\n", find_unique_abbrev(&(*base_ptr)->object.oid, DEFAULT_ABBREV), (*base_ptr)->object.flags);
#endif
	}

	free_parent_list(cmam);
	free_commit_list(cmaq);

	if (h->parents) {
//		mark_uninteresting(h->parents->item, h, "%s  CA %s %05x at %s %05x\n", 0);
//		mark_merged_uninteresting(h, h, "%s  CA %s %05x at %s %05x\n", 0);
		for(struct commit_list *i = h->parents; i ; i = i->next)
			i->item->object.flags |= UNINTERESTING;
	}

	unmark_uninteresting(h, NULL, "%s ICA %s %05x\n", 0);

	*visited = num_visited;
#if 0
	util_debug_interrupted_head(head, common_ancestor);
#endif
//	h->object.flags &= ~UNINTERESTING;
	/* Check that I did not mark previous merges as UNINTERESTING
	 * but only if RESULTs will be displayed (eg, during git-merge, git log, etc)
	 * If pivots are calculated during commit-graph write, it does not
	 * matter if this UNINTERESTING flag was set previously, because no
	 * graph will be displayed/affected.
	 */
	assert(!base_ptr || !*base_ptr || !((*base_ptr)->object.flags & UNINTERESTING) || (insight && !(insight->format & RESULT)));
	/* If rebasing, a previously merged branch may be considered for merge again. This is not an error,
	 * and should yield an empty commit, just like a previously applied cherry-pick.
	 */
	assert((!(branch->object.flags & UNINTERESTING) || (insight && (!(insight->format & RESULT))))
		&& "Don't look at UNINTERESTING branches unless in order to compute merge_count (ie, RESULT not set) or if rebasing");

#ifdef TRACE_BASE_CA
	fprintf(stderr, "%s: : : %s into %s > base = %s ca = %s\n",
		__FUNCTION__,
		chex(branch), chex(head),
		base_ptr && *base_ptr ? chex(*base_ptr) : "none",
		common_ancestor ? chex(common_ancestor) : "none");
#endif
	clear_grafts(&grafts);
	return common_ancestor;
}

/* Return *the* common ancestor between head and branch.
 * If they don't have one, return the earliest ancestor of head.
 * also return the last seen merge point between these two
 * trunks. The merge_base is the commit on the "head" trunk where
 * the 2nd parent is on the trunk of "branch"
 * If the branch has not been merged into head before,
 * merge_base will be set to NULL
 */
struct commit *repo_get_merge_pivots(struct repository *r,
					 struct commit *head,
					 struct commit *branch,
					 struct commit **base_ptr,
					 struct merge_insight *insight)
{
	assert(base_ptr);
	trace2_region_enter("reach", "Calculate Merge Pivots", r);
	int num_visited;
	/* Load commit-graph from disk if not already done */
	int commit_graph_enabled = generation_numbers_enabled(r);
	int have_gen = commit_graph_enabled &&
		(commit_graph_generation(r, head) != GENERATION_NUMBER_INFINITY) &&
		(commit_graph_generation(r, branch) != GENERATION_NUMBER_INFINITY);

// have_gen = 0;
	if (insight) {
		insight->have_gen = have_gen;
		if (insight->show_topical_commit_ids)
			describe_init_head(r, &insight->describe, head, DECORATION_REF_TAG);
	}
	if (commit_graph_enabled && !have_gen)
		warning(_("Commit graph is stale,"
		" when calculating merge insight for %s vs %s"), chex(head), chex(branch));

	struct commit *result = have_gen ?
		repo_get_merge_pivots_by_gen(r, &num_visited,
			head, branch, base_ptr, insight) :
		repo_get_merge_pivots_unsorted(r, &num_visited,
			head, branch, base_ptr, insight);
	/*
	 * The number of commits participate include only the pivots,
	 * not the additional commits visited for diagnostic/graph reasons.
	 * Those are reported separately under their own categories.
	 */
	trace2_region_leave_printf("reach", "Calculate Merge Pivots", r,
		"%d commits participated", num_visited);
	return result;
}

inline static int repo_is_ancestor_unsorted(struct repository *r,
					 struct commit *commit,
					 struct commit *base)
{
	struct commit *c = commit;

	do {
		if (c == base) return 1;
		if (repo_parse_commit(r, c))
			die("unable to parse commit %s", oid_to_hex(&c->object.oid));
		if (!c->parents)
			break;
		else
			c = c->parents->item;
	} while (1);
	return 0;
}

inline static int repo_is_ancestor_sorted(struct repository *r,
					 struct commit *commit,
					 struct commit *base)
{
	struct commit *c = commit;
	timestamp_t base_gen = commit_graph_generation(r, base);
	do {
		if (c == base) return 1;
		if (!c->parents || base_gen >= commit_graph_generation(r, c))
			break;
		else
			c = c->parents->item;
	} while (1);
	return 0;
}

int repo_is_ancestor(struct repository *r,
					 struct commit *commit,
					 struct commit *base)
{
	return corrected_commit_dates_enabled(r) ?
		repo_is_ancestor_sorted(r, commit, base) :
		repo_is_ancestor_unsorted(r, commit, base);
}

static struct commit_list *merge_bases_many(struct repository *r,
					    struct commit *one, int n,
					    struct commit **twos)
{
	struct commit_list *list = NULL;
	struct commit_list *result = NULL;
	int i;

	for (i = 0; i < n; i++) {
		if (one == twos[i])
			/*
			 * We do not mark this even with RESULT so we do not
			 * have to clean it up.
			 */
			return commit_list_insert(one, &result);
	}

	if (repo_parse_commit(r, one))
		return NULL;
	for (i = 0; i < n; i++) {
		if (repo_parse_commit(r, twos[i]))
			return NULL;
	}

	list = paint_down_to_common(r, one, n, twos, 0);

	while (list) {
		struct commit *commit = pop_commit(&list);
		if (!(commit->object.flags & STALE))
			commit_list_insert_by_date(commit, &result);
	}
	return result;
}

struct commit_list *get_octopus_merge_bases(struct commit_list *in)
{
	struct commit_list *i, *j, *k, *ret = NULL;

	if (!in)
		return ret;

	commit_list_insert(in->item, &ret);

	for (i = in->next; i; i = i->next) {
		struct commit_list *new_commits = NULL, *end = NULL;

		for (j = ret; j; j = j->next) {
			struct commit_list *bases;
			bases = get_merge_bases(i->item, j->item);
			if (!new_commits)
				new_commits = bases;
			else
				end->next = bases;
			for (k = bases; k; k = k->next)
				end = k;
		}
		ret = new_commits;
	}
	return ret;
}

static int remove_redundant_no_gen(struct repository *r,
				   struct commit **array, int cnt)
{
	struct commit **work;
	unsigned char *redundant;
	int *filled_index;
	int i, j, filled;

	CALLOC_ARRAY(work, cnt);
	redundant = xcalloc(cnt, 1);
	ALLOC_ARRAY(filled_index, cnt - 1);

	for (i = 0; i < cnt; i++)
		repo_parse_commit(r, array[i]);
	for (i = 0; i < cnt; i++) {
		struct commit_list *common;
		timestamp_t min_generation = commit_graph_generation(r, array[i]);

		if (redundant[i])
			continue;
		for (j = filled = 0; j < cnt; j++) {
			timestamp_t curr_generation;
			if (i == j || redundant[j])
				continue;
			filled_index[filled] = j;
			work[filled++] = array[j];

			curr_generation = commit_graph_generation(r, array[j]);
			if (curr_generation < min_generation)
				min_generation = curr_generation;
		}
		common = paint_down_to_common(r, array[i], filled,
					      work, min_generation);
		if (array[i]->object.flags & PARENT2)
			redundant[i] = 1;
		for (j = 0; j < filled; j++)
			if (work[j]->object.flags & PARENT1)
				redundant[filled_index[j]] = 1;
		clear_commit_marks(array[i], all_flags);
		clear_commit_marks_many(filled, work, all_flags);
		free_commit_list(common);
	}

	/* Now collect the result */
	COPY_ARRAY(work, array, cnt);
	for (i = filled = 0; i < cnt; i++)
		if (!redundant[i])
			array[filled++] = work[i];
	free(work);
	free(redundant);
	free(filled_index);
	return filled;
}

static int remove_redundant_with_gen(struct repository *r,
				     struct commit **array, int cnt)
{
	int i, count_non_stale = 0, count_still_independent = cnt;
	timestamp_t min_generation = GENERATION_NUMBER_INFINITY;
	struct commit **walk_start, **sorted;
	size_t walk_start_nr = 0, walk_start_alloc = cnt;
	int min_gen_pos = 0;
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     may RESULT\n"), __FUNCTION__, __FILE__, __LINE__);
#endif

	/*
	 * Sort the input by generation number, ascending. This allows
	 * us to increase the "min_generation" limit when we discover
	 * the commit with lowest generation is STALE. The index
	 * min_gen_pos points to the current position within 'array'
	 * that is not yet known to be STALE.
	 */
	ALLOC_ARRAY(sorted, cnt);
	COPY_ARRAY(sorted, array, cnt);
	QSORT_R(sorted, cnt, compare_commits_by_gen, r);
	min_generation = commit_graph_generation(r, sorted[0]);

	ALLOC_ARRAY(walk_start, walk_start_alloc);

	/* Mark all parents of the input as STALE */
	for (i = 0; i < cnt; i++) {
		struct commit_list *parents;

		repo_parse_commit(r, array[i]);
		array[i]->object.flags |= RESULT;
		parents = array[i]->parents;

		while (parents) {
			repo_parse_commit(r, parents->item);
			if (!(parents->item->object.flags & STALE)) {
				parents->item->object.flags |= STALE;
				ALLOC_GROW(walk_start, walk_start_nr + 1, walk_start_alloc);
				walk_start[walk_start_nr++] = parents->item;
			}
			parents = parents->next;
		}
	}

	QSORT_R(walk_start, walk_start_nr, compare_commits_by_gen, r);

	/* remove STALE bit for now to allow walking through parents */
	for (i = 0; i < walk_start_nr; i++)
		walk_start[i]->object.flags &= ~STALE;

	/*
	 * Start walking from the highest generation. Hopefully, it will
	 * find all other items during the first-parent walk, and we can
	 * terminate early. Otherwise, we will do the same amount of work
	 * as before.
	 */
	for (i = walk_start_nr - 1; i >= 0 && count_still_independent > 1; i--) {
		/* push the STALE bits up to min generation */
		struct commit_list *stack = NULL;

		commit_list_insert(walk_start[i], &stack);
		walk_start[i]->object.flags |= STALE;

		while (stack) {
			struct commit_list *parents;
			struct commit *c = stack->item;

			repo_parse_commit(r, c);

			if (c->object.flags & RESULT) {
				c->object.flags &= ~RESULT;
				if (--count_still_independent <= 1)
					break;
				if (oideq(&c->object.oid, &sorted[min_gen_pos]->object.oid)) {
					while (min_gen_pos < cnt - 1 &&
					       (sorted[min_gen_pos]->object.flags & STALE))
						min_gen_pos++;
					min_generation = commit_graph_generation(r, sorted[min_gen_pos]);
				}
			}

			if (commit_graph_generation(r, c) < min_generation) {
				pop_commit(&stack);
				continue;
			}

			parents = c->parents;
			while (parents) {
				if (!(parents->item->object.flags & STALE)) {
					parents->item->object.flags |= STALE;
					commit_list_insert(parents->item, &stack);
					break;
				}
				parents = parents->next;
			}

			/* pop if all parents have been visited already */
			if (!parents)
				pop_commit(&stack);
		}
		free_commit_list(stack);
	}
	free(sorted);

	/* clear result */
	for (i = 0; i < cnt; i++)
		array[i]->object.flags &= ~RESULT;

	/* rearrange array */
	for (i = count_non_stale = 0; i < cnt; i++) {
		if (!(array[i]->object.flags & STALE))
			array[count_non_stale++] = array[i];
	}

	/* clear marks */
	clear_commit_marks_many(walk_start_nr, walk_start, STALE);
	free(walk_start);

	return count_non_stale;
}

static int remove_redundant(struct repository *r, struct commit **array, int cnt)
{
	/*
	 * Some commit in the array may be an ancestor of
	 * another commit.  Move the independent commits to the
	 * beginning of 'array' and return their number. Callers
	 * should not rely upon the contents of 'array' after
	 * that number.
	 */
	if (generation_numbers_enabled(r)) {
		int i;

		/*
		 * If we have a single commit with finite generation
		 * number, then the _with_gen algorithm is preferred.
		 */
		for (i = 0; i < cnt; i++) {
			if (commit_graph_generation(r, array[i]) < GENERATION_NUMBER_INFINITY)
				return remove_redundant_with_gen(r, array, cnt);
		}
	}

	return remove_redundant_no_gen(r, array, cnt);
}

static struct commit_list *get_merge_bases_many_0(struct repository *r,
						  struct commit *one,
						  int n,
						  struct commit **twos,
						  int cleanup)
{
	struct commit_list *list;
	struct commit **rslt;
	struct commit_list *result;
	int cnt, i;

	result = merge_bases_many(r, one, n, twos);
	for (i = 0; i < n; i++) {
		if (one == twos[i])
			return result;
	}
	if (!result || !result->next) {
		if (cleanup) {
			clear_commit_marks(one, all_flags);
			clear_commit_marks_many(n, twos, all_flags);
		}
		return result;
	}

	/* There are more than one */
	cnt = commit_list_count(result);
	CALLOC_ARRAY(rslt, cnt);
	for (list = result, i = 0; list; list = list->next)
		rslt[i++] = list->item;
	free_commit_list(result);

	clear_commit_marks(one, all_flags);
	clear_commit_marks_many(n, twos, all_flags);

	cnt = remove_redundant(r, rslt, cnt);
	result = NULL;
	for (i = 0; i < cnt; i++)
		commit_list_insert_by_date(rslt[i], &result);
	free(rslt);
	return result;
}

struct commit_list *repo_get_merge_bases_many(struct repository *r,
					      struct commit *one,
					      int n,
					      struct commit **twos)
{
	return get_merge_bases_many_0(r, one, n, twos, 1);
}

struct commit_list *repo_get_merge_bases_many_dirty(struct repository *r,
						    struct commit *one,
						    int n,
						    struct commit **twos)
{
	return get_merge_bases_many_0(r, one, n, twos, 0);
}

struct commit_list *repo_get_merge_bases(struct repository *r,
					 struct commit *one,
					 struct commit *two)
{
	return get_merge_bases_many_0(r, one, 1, &two, 1);
}

/*
 * Is "commit" a descendant of one of the elements on the "with_commit" list?
 */
int repo_is_descendant_of(struct repository *r,
			  struct commit *commit,
			  struct commit_list *with_commit)
{
	if (!with_commit)
		return 1;

	if (generation_numbers_enabled(the_repository)) {
		struct commit_list *from_list = NULL;
		int result;
		commit_list_insert(commit, &from_list);
		result = can_all_from_reach(r, from_list, with_commit, 0);
		free_commit_list(from_list);
		return result;
	} else {
		while (with_commit) {
			struct commit *other;

			other = with_commit->item;
			with_commit = with_commit->next;
			if (repo_in_merge_bases_many(r, other, 1, &commit))
				return 1;
		}
		return 0;
	}
}

/*
 * Is "commit" an ancestor of one of the "references"?
 */
int repo_in_merge_bases_many(struct repository *r, struct commit *commit,
			     int nr_reference, struct commit **reference)
{
	struct commit_list *bases;
	int ret = 0, i;
	timestamp_t generation, max_generation = GENERATION_NUMBER_ZERO;

	if (repo_parse_commit(r, commit))
		return ret;
	for (i = 0; i < nr_reference; i++) {
		if (repo_parse_commit(r, reference[i]))
			return ret;
		//assert(r == the_repository);
		assert(r->commit_graph_data_slab.slab_size);
		generation = commit_graph_generation(r, reference[i]);
		if (generation > max_generation)
			max_generation = generation;
	}

	generation = commit_graph_generation(r, commit);
	if (generation > max_generation)
		return ret;

	/* Paint to common is not a good choice, searches further than the commit */
	bases = paint_down_to_common(r, commit,
				     nr_reference, reference,
				     generation);
	if (commit->object.flags & PARENT2)
		ret = 1;
	clear_commit_marks(commit, all_flags);
	clear_commit_marks_many(nr_reference, reference, all_flags);
	free_commit_list(bases);
	return ret;
}

/*
 * Is "commit" an ancestor of (i.e. reachable from) the "reference"?
 */
int repo_in_merge_bases(struct repository *r,
			struct commit *commit,
			struct commit *reference)
{
	int res;
	struct commit_list *list = NULL;
	struct commit_list **next = &list;

	next = commit_list_append(commit, next);
	res = repo_is_descendant_of(r, reference, list);
	free_commit_list(list);

	return res;
}

struct commit_list *reduce_heads(struct commit_list *heads)
{
	struct commit_list *p;
	struct commit_list *result = NULL, **tail = &result;
	struct commit **array;
	int num_head, i;

	if (!heads)
		return NULL;

	/* Uniquify */
	for (p = heads; p; p = p->next)
		p->item->object.flags &= ~STALE;
	for (p = heads, num_head = 0; p; p = p->next) {
		if (p->item->object.flags & STALE)
			continue;
		p->item->object.flags |= STALE;
		num_head++;
	}
	CALLOC_ARRAY(array, num_head);
	for (p = heads, i = 0; p; p = p->next) {
		if (p->item->object.flags & STALE) {
			array[i++] = p->item;
			p->item->object.flags &= ~STALE;
		}
	}
	num_head = remove_redundant(the_repository, array, num_head);
	for (i = 0; i < num_head; i++)
		tail = &commit_list_insert(array[i], tail)->next;
	free(array);
	return result;
}

void reduce_heads_replace(struct commit_list **heads)
{
	struct commit_list *result = reduce_heads(*heads);
	free_commit_list(*heads);
	*heads = result;
}

int ref_newer(const struct object_id *new_oid, const struct object_id *old_oid)
{
	struct object *o;
	struct commit *old_commit, *new_commit;
	struct commit_list *old_commit_list = NULL;
	int ret;

	/*
	 * Both new_commit and old_commit must be commit-ish and new_commit is descendant of
	 * old_commit.  Otherwise we require --force.
	 */
	o = deref_tag(the_repository, parse_object(the_repository, old_oid),
		      NULL, 0);
	if (!o || o->type != OBJ_COMMIT)
		return 0;
	old_commit = (struct commit *) o;

	o = deref_tag(the_repository, parse_object(the_repository, new_oid),
		      NULL, 0);
	if (!o || o->type != OBJ_COMMIT)
		return 0;
	new_commit = (struct commit *) o;

	if (parse_commit(new_commit) < 0)
		return 0;

	commit_list_insert(old_commit, &old_commit_list);
	ret = repo_is_descendant_of(the_repository,
				    new_commit, old_commit_list);
	free_commit_list(old_commit_list);
	return ret;
}

/*
 * Mimicking the real stack, this stack lives on the heap, avoiding stack
 * overflows.
 *
 * At each recursion step, the stack items points to the commits whose
 * ancestors are to be inspected.
 */
struct contains_stack {
	int nr, alloc;
	struct contains_stack_entry {
		struct commit *commit;
		struct commit_list *parents;
	} *contains_stack;
};

static int in_commit_list(const struct commit_list *want, struct commit *c)
{
	for (; want; want = want->next)
		if (oideq(&want->item->object.oid, &c->object.oid))
			return 1;
	return 0;
}

/*
 * Test whether the candidate is contained in the list.
 * Do not recurse to find out, though, but return -1 if inconclusive.
 */
static enum contains_result contains_test(struct repository *r,
					  struct commit *candidate,
					  const struct commit_list *want,
					  struct contains_cache *cache,
					  timestamp_t cutoff)
{
	enum contains_result *cached = contains_cache_at(cache, candidate);

	/* If we already have the answer cached, return that. */
	if (*cached)
		return *cached;

	/* or are we it? */
	if (in_commit_list(want, candidate)) {
		*cached = CONTAINS_YES;
		return CONTAINS_YES;
	}

	/* Otherwise, we don't know; prepare to recurse */
	parse_commit_or_die(candidate);

	if (commit_graph_generation(r, candidate) < cutoff)
		return CONTAINS_NO;

	return CONTAINS_UNKNOWN;
}

static void push_to_contains_stack(struct commit *candidate, struct contains_stack *contains_stack)
{
	ALLOC_GROW(contains_stack->contains_stack, contains_stack->nr + 1, contains_stack->alloc);
	contains_stack->contains_stack[contains_stack->nr].commit = candidate;
	contains_stack->contains_stack[contains_stack->nr++].parents = candidate->parents;
}

static enum contains_result contains_tag_algo(struct commit *candidate,
					      const struct commit_list *want,
					      struct contains_cache *cache)
{
	struct contains_stack contains_stack = { 0, 0, NULL };
	enum contains_result result;
	timestamp_t cutoff = GENERATION_NUMBER_INFINITY;
	const struct commit_list *p;

	for (p = want; p; p = p->next) {
		timestamp_t generation;
		struct commit *c = p->item;
		load_commit_graph_info(the_repository, c);
		generation = commit_graph_generation(the_repository, c);
		if (generation < cutoff)
			cutoff = generation;
	}

	result = contains_test(the_repository, candidate, want, cache, cutoff);
	if (result != CONTAINS_UNKNOWN)
		return result;

	push_to_contains_stack(candidate, &contains_stack);
	while (contains_stack.nr) {
		struct contains_stack_entry *entry = &contains_stack.contains_stack[contains_stack.nr - 1];
		struct commit *commit = entry->commit;
		struct commit_list *parents = entry->parents;

		if (!parents) {
			*contains_cache_at(cache, commit) = CONTAINS_NO;
			contains_stack.nr--;
		}
		/*
		 * If we just popped the stack, parents->item has been marked,
		 * therefore contains_test will return a meaningful yes/no.
		 */
		else switch (contains_test(the_repository, parents->item, want, cache, cutoff)) {
		case CONTAINS_YES:
			*contains_cache_at(cache, commit) = CONTAINS_YES;
			contains_stack.nr--;
			break;
		case CONTAINS_NO:
			entry->parents = parents->next;
			break;
		case CONTAINS_UNKNOWN:
			push_to_contains_stack(parents->item, &contains_stack);
			break;
		}
	}
	free(contains_stack.contains_stack);
	return contains_test(the_repository, candidate, want, cache, cutoff);
}

int commit_contains(struct ref_filter *filter, struct commit *commit,
		    struct commit_list *list, struct contains_cache *cache)
{
	if (filter->with_commit_tag_algo)
		return contains_tag_algo(commit, list, cache) == CONTAINS_YES;
	return repo_is_descendant_of(the_repository, commit, list);
}

int can_all_from_reach_with_flag(struct repository *r,
				 struct object_array *from,
				 unsigned int with_flag,
				 unsigned int assign_flag,
				 time_t min_commit_date,
				 timestamp_t min_generation)
{
	struct commit **list = NULL;
	int i;
	int nr_commits;
	int result = 1;
#if TRACE
fprintf(stderr, _("report from %s at %s:%i     may RESULT\n"), __FUNCTION__, __FILE__, __LINE__);
#endif

	ALLOC_ARRAY(list, from->nr);
	nr_commits = 0;
	for (i = 0; i < from->nr; i++) {
		struct object *from_one = from->objects[i].item;

		if (!from_one || from_one->flags & assign_flag)
			continue;

		from_one = deref_tag(the_repository, from_one,
				     "a from object", 0);
		if (!from_one || from_one->type != OBJ_COMMIT) {
			/*
			 * no way to tell if this is reachable by
			 * looking at the ancestry chain alone, so
			 * leave a note to ourselves not to worry about
			 * this object anymore.
			 */
			from->objects[i].item->flags |= assign_flag;
			continue;
		}

		list[nr_commits] = (struct commit *)from_one;
		if (parse_commit(list[nr_commits]) ||
		    commit_graph_generation(r, list[nr_commits]) < min_generation) {
			result = 0;
			goto cleanup;
		}

		nr_commits++;
	}

	QSORT_R(list, nr_commits, compare_commits_by_gen, r);

	for (i = 0; i < nr_commits; i++) {
		/* DFS from list[i] */
		struct commit_list *stack = NULL;

		list[i]->object.flags |= assign_flag;
		commit_list_insert(list[i], &stack);

		while (stack) {
			struct commit_list *parent;

			if (stack->item->object.flags & (with_flag | RESULT)) {
				pop_commit(&stack);
				if (stack)
					stack->item->object.flags |= RESULT;
				continue;
			}

			for (parent = stack->item->parents; parent; parent = parent->next) {
				if (parent->item->object.flags & (with_flag | RESULT))
					stack->item->object.flags |= RESULT;

				if (!(parent->item->object.flags & assign_flag)) {
					parent->item->object.flags |= assign_flag;

					if (parse_commit(parent->item) ||
					    parent->item->date < min_commit_date ||
					    commit_graph_generation(r, parent->item) < min_generation)
						continue;

					commit_list_insert(parent->item, &stack);
					break;
				}
			}

			if (!parent)
				pop_commit(&stack);
		}

		if (!(list[i]->object.flags & (with_flag | RESULT))) {
			result = 0;
			goto cleanup;
		}
	}

cleanup:
	clear_commit_marks_many(nr_commits, list, RESULT | assign_flag);
	free(list);

	for (i = 0; i < from->nr; i++)
		from->objects[i].item->flags &= ~assign_flag;

	return result;
}

int can_all_from_reach(struct repository *r,
			   struct commit_list *from, struct commit_list *to,
		       int cutoff_by_min_date)
{
	struct object_array from_objs = OBJECT_ARRAY_INIT;
	time_t min_commit_date = cutoff_by_min_date ? from->item->date : 0;
	struct commit_list *from_iter = from, *to_iter = to;
	int result;
	timestamp_t min_generation = GENERATION_NUMBER_INFINITY;

	while (from_iter) {
		add_object_array(&from_iter->item->object, NULL, &from_objs);

		if (!parse_commit(from_iter->item)) {
			timestamp_t generation;
			if (from_iter->item->date < min_commit_date)
				min_commit_date = from_iter->item->date;

			generation = commit_graph_generation(r, from_iter->item);
			if (generation < min_generation)
				min_generation = generation;
		}

		from_iter = from_iter->next;
	}

	while (to_iter) {
		if (!parse_commit(to_iter->item)) {
			timestamp_t generation;
			if (to_iter->item->date < min_commit_date)
				min_commit_date = to_iter->item->date;

			generation = commit_graph_generation(r, to_iter->item);
			if (generation < min_generation)
				min_generation = generation;
		}

		to_iter->item->object.flags |= PARENT2;

		to_iter = to_iter->next;
	}

	result = can_all_from_reach_with_flag(r, &from_objs, PARENT2, PARENT1,
					      min_commit_date, min_generation);

	while (from) {
		clear_commit_marks(from->item, PARENT1);
		from = from->next;
	}

	while (to) {
		clear_commit_marks(to->item, PARENT2);
		to = to->next;
	}

	object_array_clear(&from_objs);
	return result;
}

struct commit_list *get_reachable_subset(struct repository *r,
					 struct commit **from, int nr_from,
					 struct commit **to, int nr_to,
					 unsigned int reachable_flag)
{
	struct commit **item;
	struct commit *current;
	struct commit_list *found_commits = NULL;
	struct commit **to_last = to + nr_to;
	struct commit **from_last = from + nr_from;
	timestamp_t min_generation = GENERATION_NUMBER_INFINITY;
	int num_to_find = 0;

	struct prio_queue queue = {
		.compare = compare_commits_by_gen_then_commit_date,
		.cb_data = r, };

	for (item = to; item < to_last; item++) {
		timestamp_t generation;
		struct commit *c = *item;

		parse_commit(c);
		generation = commit_graph_generation(r, c);
		if (generation < min_generation)
			min_generation = generation;

		if (!(c->object.flags & PARENT1)) {
			c->object.flags |= PARENT1;
			num_to_find++;
		}
	}

	for (item = from; item < from_last; item++) {
		struct commit *c = *item;
		if (!(c->object.flags & PARENT2)) {
			c->object.flags |= PARENT2;
			parse_commit(c);

			prio_queue_put(&queue, *item);
		}
	}

	while (num_to_find && (current = prio_queue_get(&queue)) != NULL) {
		struct commit_list *parents;

		if (current->object.flags & PARENT1) {
			current->object.flags &= ~PARENT1;
			current->object.flags |= reachable_flag;
			commit_list_insert(current, &found_commits);
			num_to_find--;
		}

		for (parents = current->parents; parents; parents = parents->next) {
			struct commit *p = parents->item;

			parse_commit(p);

			if (commit_graph_generation(r, p) < min_generation)
				continue;

			if (p->object.flags & PARENT2)
				continue;

			p->object.flags |= PARENT2;
			prio_queue_put(&queue, p);
		}
	}

	clear_commit_marks_many(nr_to, to, PARENT1);
	clear_commit_marks_many(nr_from, from, PARENT2);

	return found_commits;
}

void init_merge_insight(struct merge_insight *insight)
{
	struct oid_array oids = OID_ARRAY_INIT;

	for (int i = 0; i < ARRAY_SIZE(insight->pivots); ++i)
		INIT_LIST_HEAD(&insight->pivots[i].list);
	if (insight->want_merge_graph)
		init_topic(&insight->topic.slab);
	if (insight->want_merge_graph && insight->show_topical_commit_ids)
		init_describe_slab(&insight->describe);
	if (insight->format & RESULT) {
		init_pivot(&insight->pivot);
		insight->trees = oids;
	}
}

void free_merge_insight(struct merge_insight *insight)
{
#if 0
	struct list_head *t;
	list_for_each(t, &insight->topics) {
		struct commit_tuple *ct = list_entry(t, struct commit_tuple, list);
		assert(*topic_peek(&insight->topic_slab, ct->at) != NULL);
		free(*topic_peek(&insight->topic_slab, ct->at));
	}
#endif
	for (int i = 0; i < ARRAY_SIZE(insight->pivots); ++i)
		clear_commit_tuples(&insight->pivots[i]);
	clear_topic(&insight->topic.slab);
	assert (insight->want_mermaid_graph || !insight->head_pivots);
	tdestroy(insight->head_pivots, free);
	assert(!insight->branch_pivots && "branch_pivots should have been destroyed in mgm");
	tdestroy(insight->branch_pivots, free);
	clear_pivot(&insight->pivot);
	free(insight->topic.info);
	oid_array_clear(&insight->trees);
	if (insight->describe.slab_count)
		free_describe_slab(&insight->describe);
}

struct commit_tuple * add_commit_tuple(	struct counted_list *list,
	struct commit *from, struct commit *at, union tuple_flags flags)
{
	struct commit_tuple *e = xmalloc(sizeof(*e));
	e->from = from;
	e->at = at;
	e->flags = flags;
	list_add_tail(&e->list, &list->list);
	list->count++;
	return e;
}

struct pivot_info * index_commit_tuple(
	void **tree,
	timestamp_t gen,
	struct merge_insight *mi,
	enum pivot_kind k,
	struct commit_tuple *t)
{
	assert(gen != GENERATION_NUMBER_INFINITY);
	assert(mi->want_mermaid_graph && "Expect to use index_commit_tuple only when generating mermaid graph for json PR review");
	struct pivot_info *i = xmalloc(sizeof(*i));
	i->gen = gen;
	i->kind = k;
	i->tuple = t;
	struct pivot_info **found = tsearch(i, tree, merged_insight_pivot_cmp_before);
	if (unlikely(!found))
		die("out of memory");

	assert (*found == i);
	return i;
}

