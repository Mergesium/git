#include "cache.h"
#include "diff.h"
#include "diffcore.h"
#include "lockfile.h"
#include "commit.h"
#include "commit-reach.h"
#include "config.h"
#include "merge.h"
#include "run-command.h"
#include "resolve-undo.h"
#include "tree-walk.h"
#include "unpack-trees.h"
#include "dir.h"
#include "xdiff-interface.h"
#include "refs.h"

static const char *merge_argument(struct commit *commit)
{
	return oid_to_hex(commit ? &commit->object.oid : the_hash_algo->empty_tree);
}

int try_merge_command(struct repository *r,
		      const char *strategy, size_t xopts_nr,
		      const char **xopts, struct commit_list *common,
		      const char *head_arg, struct commit_list *remotes)
{
	struct strvec args = STRVEC_INIT;
	int i, ret;
	struct commit_list *j;

	strvec_pushf(&args, "merge-%s", strategy);
	for (i = 0; i < xopts_nr; i++)
		strvec_pushf(&args, "--%s", xopts[i]);
	for (j = common; j; j = j->next)
		strvec_push(&args, merge_argument(j->item));
	strvec_push(&args, "--");
	strvec_push(&args, head_arg);
	for (j = remotes; j; j = j->next)
		strvec_push(&args, merge_argument(j->item));

	ret = run_command_v_opt(args.v, RUN_GIT_CMD);
	strvec_clear(&args);

	discard_index(r->index);
	if (repo_read_index(r) < 0)
		die(_("failed to read the cache"));
	resolve_undo_clear_index(r->index);

	return ret;
}

static int checkout_fast_forward_nolock(struct repository *r,
			  const struct object_id *head,
			  const struct object_id *remote,
			  int overwrite_ignore)
{
	struct tree *trees[MAX_UNPACK_TREES];
	struct unpack_trees_options opts;
	struct tree_desc t[MAX_UNPACK_TREES];
	int i, nr_trees = 0;

	refresh_index(r->index, REFRESH_QUIET, NULL, NULL, NULL);

	memset(&trees, 0, sizeof(trees));
	memset(&t, 0, sizeof(t));

	trees[nr_trees] = parse_tree_indirect(head);
	if (!trees[nr_trees++]) {
		return -1;
	}
	trees[nr_trees] = parse_tree_indirect(remote);
	if (!trees[nr_trees++]) {
		return -1;
	}
	for (i = 0; i < nr_trees; i++) {
		parse_tree(trees[i]);
		init_tree_desc(t+i, trees[i]->buffer, trees[i]->size);
	}

	memset(&opts, 0, sizeof(opts));
	opts.preserve_ignored = !overwrite_ignore;

	opts.src_index = r->index;
	opts.dst_index = r->index;
	opts.update = 1;
	opts.verbose_update = 1;
	opts.merge = 1;
	opts.fn = twoway_merge;
	init_checkout_metadata(&opts.meta, NULL, remote, NULL);
	setup_unpack_trees_porcelain(&opts, "merge");

	if (unpack_trees(nr_trees, t, &opts)) {
		clear_unpack_trees_porcelain(&opts);
		return -1;
	}
	clear_unpack_trees_porcelain(&opts);
	return 0;
}

int checkout_fast_forward(struct repository *r,
			  const struct object_id *head,
			  const struct object_id *remote,
			  int overwrite_ignore)
{
	struct lock_file lock_file = LOCK_INIT;

	if (repo_hold_locked_index(r, &lock_file, LOCK_REPORT_ON_ERROR) < 0)
		return -1;
	if (!checkout_fast_forward_nolock(r, head, remote, overwrite_ignore)) {
		if (write_locked_index(r->index, &lock_file, COMMIT_LOCK))
			return error(_("unable to write new index file"));
	} else {
		rollback_lock_file(&lock_file);
		return 1;
	}
	return 0;
}

static enum ll_merge_result merge_common_scenarios_checkFF(
	const struct merge_options_common *oc,
	struct commit *head_commit,
	struct commit_list *remoteheads,
	struct commit *base)
{
	assert(base);
	assert(remoteheads);
	assert(!remoteheads->next);

	struct commit *branch = remoteheads->item;
	if (oc->fast_forward != FF_NO &&
			same_commit(head_commit, base)) {
		if (oc->bo.verbosity >= 0) {
			printf(_("Updating %s..%s\n"),
					find_unique_abbrev(&head_commit->object.oid,
							DEFAULT_ABBREV),
					find_unique_abbrev(&remoteheads->item->object.oid,
							DEFAULT_ABBREV));
		}
		if (!checkout_fast_forward_nolock(the_repository, &head_commit->object.oid,
				&branch->object.oid, oc->overwrite_ignore))
			return LL_MERGE_OK_FF;
		else
			return LL_MERGE_EEXIST;
	} else if (oc->fast_forward == FF_ONLY)
		return LL_MERGE_CANT_FASTFORWARD;

	return LL_MERGE_CONFLICTS_UNRESOLVED;
}

enum ll_merge_result merge_common_scenarios_multibase (
	const struct merge_options_common *oc,
	struct merge_xopts_common *xc,
	struct commit *head_commit,
	struct commit_list *remoteheads,
	struct commit_list *bases)
{
	if (!remoteheads)
		return LL_MERGE_UPTODATE;

	if (remoteheads->next) {
		error(_("Not handling anything other than two heads merge."));
		return LL_MERGE_EINVAL;
	}

	if (!bases) {
		if (!oc->allow_unrelated_histories)
			return LL_MERGE_UNRELATED;
		return LL_MERGE_CONFLICTS_UNRESOLVED;
	} else
		return merge_common_scenarios_checkFF(oc, head_commit, remoteheads, bases->item);
}

enum ll_merge_result merge_common_scenarios(
	const struct merge_options_common *oc,
	struct merge_xopts_common *xc,
	struct commit *head_commit,
	struct commit_list *remoteheads,
	struct commit *common_ancestor,
	struct commit *base)
{
	if (!remoteheads)
		return LL_MERGE_UPTODATE;

	if (remoteheads->next) {
		error(_("Not handling anything other than two heads merge."));
		return LL_MERGE_EINVAL;
	}

	if (!base && !common_ancestor) {
		if (!oc->allow_unrelated_histories)
			return LL_MERGE_UNRELATED;
	}
	if (common_ancestor)
		return merge_common_scenarios_checkFF(oc, head_commit, remoteheads, common_ancestor);
	else
		return LL_MERGE_CONFLICTS_UNRESOLVED;
}

struct commit_list **append_parent(struct repository *r,
					  struct commit_list **tail,
					  const struct object_id *oid)
{
	struct commit *parent;

	parent = lookup_commit_reference(r, oid);
	if (!parent)
		die("no such commit %s", oid_to_hex(oid));
	return &commit_list_insert(parent, tail)->next;
}

void append_merge_parents(struct repository *r,
				 struct commit_list **tail)
{
	int merge_head;
	struct strbuf line = STRBUF_INIT;

	merge_head = open(git_path_merge_head(r), O_RDONLY);
	if (merge_head < 0) {
		if (errno == ENOENT)
			return;
		die("cannot open '%s' for reading",
		    git_path_merge_head(r));
	}

	while (!strbuf_getwholeline_fd(&line, merge_head, '\n')) {
		struct object_id oid;
		if (get_oid_hex(line.buf, &oid))
			die("unknown line in '%s': %s",
			    git_path_merge_head(r), line.buf);
		tail = append_parent(r, tail, &oid);
	}
	close(merge_head);
	strbuf_release(&line);
}

struct commit_list * write_merge_heads(const struct merge_options_common *oc,
		const struct merge_xopts_common *xc,
		struct commit_list *remoteheads)
{
	struct commit_list *j;
	struct commit_list *replaced_heads = NULL;
	struct strbuf buf = STRBUF_INIT;

	for (j = remoteheads; j; j = j->next) {
		const struct object_id *oid;
		struct commit *c = j->item;
		struct merge_remote_desc *desc;

		desc = merge_remote_util(c);
		if (desc && desc->obj) {
			oid = &desc->obj->oid;
		} else {
			oid = &c->object.oid;
		}
		// FIXME: Memory leak in 6443.3
		commit_list_insert(lookup_commit(oc->repo, oid), &replaced_heads);
		strbuf_addf(&buf, "%s\n", oid_to_hex(oid));
	}
	write_file_buf(git_path_merge_head(the_repository), buf.buf, buf.len);

	strbuf_reset(&buf);
	if (oc->fast_forward == FF_NO)
		strbuf_addstr(&buf, "no-ff");
	write_file_buf(git_path_merge_mode(the_repository), buf.buf, buf.len);
	strbuf_release(&buf);
	// free_commit_list(replaced_heads);
	return replaced_heads;
}

struct commit_list * write_merge_state(const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	int add_nl)
{
	struct commit_list * replaced_heads = write_merge_heads(oc, xc, remoteheads);
	if (add_nl)
		strbuf_addch(oc->merge_msg, '\n');
	write_file_buf(git_path_merge_msg(the_repository), oc->merge_msg->buf,
		       oc->merge_msg->len);
	return replaced_heads;
}

static int git_merge_config(const char *var, const char *value, void *cb)
{
	struct merge_xopts_common *xc = cb;

	if (!strcmp(var, "merge.conflictlabels")) {
		if (!value)
			die("'%s' is not a boolean", var);
		if (!strcmp(value, "none"))
			xc->conflictLabels = MERGE_CONFLICT_LABELS_NONE;
		else if (!strcmp(value, "basic"))
			xc->conflictLabels = MERGE_CONFLICT_LABELS_BASIC;
		else if (!strcmp(value, "exact"))
			xc->conflictLabels = MERGE_CONFLICT_LABELS_EXACT;
		else if (!strcmp(value, "tags"))
			xc->conflictLabels = MERGE_CONFLICT_LABELS_TAGS;
		/*
		 * Please update _git_checkout() in
		 * git-completion.bash when you add new merge config
		 */
		else
			die("unknown conflict label option '%s' given for '%s'",
			    value, var);
		return 0;
	}
	return git_default_config(var, value, cb);
}

void merge_options_common_config(struct merge_options_common *opt)
{
	const char *merge_verbosity;
	int verbosity = DEFAULT_MERGE_VERBOSITY;
	git_config_get_int("merge.verbosity", &verbosity);
	opt->bo.verbosity = verbosity >= 5 ? 5 : verbosity;

	merge_verbosity = getenv("GIT_MERGE_VERBOSITY");
	if (merge_verbosity)
		opt->bo.verbosity = strtol(merge_verbosity, NULL, 10);
	opt->bo.buffer_output = opt->bo.verbosity > 5 ? 0 :
		DEFAULT_MERGE_OUTPUT_BUFFERING;
	strbuf_init(&opt->bo.obuf, 0);

	git_config(git_xmerge_config, NULL);
}

void merge_xopts_common_config(struct merge_xopts_common *xopt)
{
	int renormalize = DEFAULT_MERGE_RENORMALIZE;
	git_config_get_bool("merge.renormalize", &renormalize);
	xopt->renormalize = renormalize;

	git_config(git_merge_config, xopt);
}

/* return -1 for error, 0 for not processed, 1 for processed */
int parse_merge_common_opt(struct merge_xopts_common *opt, const char *s)
{
	const char *arg;

	if (!s || !*s)
		return -1;
	if (!strcmp(s, "ours"))
		opt->recursive_variant = MERGE_VARIANT_OURS;
	else if (!strcmp(s, "theirs"))
		opt->recursive_variant = MERGE_VARIANT_THEIRS;
	else if (!strcmp(s, "subtree"))
		opt->subtree_shift = "";
	else if (skip_prefix(s, "subtree=", &arg))
		opt->subtree_shift = arg;
	else if (!strcmp(s, "patience"))
		opt->xdl_opts = DIFF_WITH_ALG(opt, PATIENCE_DIFF);
	else if (!strcmp(s, "histogram"))
		opt->xdl_opts = DIFF_WITH_ALG(opt, HISTOGRAM_DIFF);
	else if (skip_prefix(s, "diff-algorithm=", &arg)) {
		long value = parse_algorithm_value(arg);
		if (value < 0)
			return -1;
		/* clear out previous settings */
		DIFF_XDL_CLR(opt, NEED_MINIMAL);
		opt->xdl_opts &= ~XDF_DIFF_ALGORITHM_MASK;
		opt->xdl_opts |= value;
	}
	else if (!strcmp(s, "ignore-space-change"))
		DIFF_XDL_SET(opt, IGNORE_WHITESPACE_CHANGE);
	else if (!strcmp(s, "ignore-all-space"))
		DIFF_XDL_SET(opt, IGNORE_WHITESPACE);
	else if (!strcmp(s, "ignore-space-at-eol"))
		DIFF_XDL_SET(opt, IGNORE_WHITESPACE_AT_EOL);
	else if (!strcmp(s, "ignore-cr-at-eol"))
		DIFF_XDL_SET(opt, IGNORE_CR_AT_EOL);
	else if (!strcmp(s, "renormalize"))
		opt->renormalize = 1;
	else if (!strcmp(s, "no-renormalize"))
		opt->renormalize = 0;
	else
		return 0;
	return 1;
}
