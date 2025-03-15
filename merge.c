#include "cache.h"
#include "diff.h"
#include "diffcore.h"
#include "lockfile.h"
#include "alloc.h"
#include "cache-tree.h"
#include "commit.h"
#include "commit-slab.h"
#include "config.h"
#include "graph.h"
#include "object.h"
#include "merge.h"
#include "remote.h"
#include "replace-object.h"
#include "run-command.h"
#include "resolve-undo.h"
#include "revision.h"
#include "unpack-trees.h"
#include "trailer.h"
#include "dir.h"
#include "xdiff-interface.h"
#include "commit-reach.h"
#include "log-tree.h"
#include "refs.h"

#define HISTORY_LINK_TRAILER "HLink"

implement_shared_commit_slab(topic, unsigned int);
implement_shared_commit_slab(pivot, struct pivot_info);

static const char HIST_LINK_REMOVE[] = "";
/* Sets the link option to a magic value that means "remove linking" */
void remove_history_link(struct merge_xopts_common *xc)
{ xc->option_link = HIST_LINK_REMOVE; }

/* Returns true if link removal was requested */
static int is_history_link_removal(const struct merge_xopts_common *xc)
{ return xc->option_link == HIST_LINK_REMOVE; }

/* Returns true if a link is wanted (either set or preserved) */
static int want_history_link(const struct merge_xopts_common *xc)
{ return xc->option_link != HIST_LINK_REMOVE; }

int option_parse_link(const struct option *opt,
			     const char *arg, int unset)
{
	const char **option_link = opt->value;
	if (!arg) {
		*option_link = unset ? HIST_LINK_REMOVE : ".";
	}

	/* No sanitization done when the link is put in a commit.
	 * Sanitization is done when the commit is interpreted, before fetching
	 * from a remote.
	 */
	else if ((!strcmp(arg, ".")))
		*option_link = arg;
	else if (arg[0] == '=') {
		*option_link = arg + 1;
	} else {
		struct remote *remote = remote_get(arg);
		if (!remote || (remote->url_nr && !strcmp(*remote->url, arg)))
			return error(_("remote `%s' not found"), arg);
		if (!remote->url_nr)
			return error(_("remote %s has no configured URL"), arg);
		*option_link = *remote->url;
	}
	return 0;
}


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
		if (oc->allow_unrelated_histories <= 0) { /* auto or disallow */
			if (!xc->option_link && !oc->allow_unrelated_histories)
				return LL_MERGE_UNRELATED;
			else if (want_history_link(xc) || (bases && !oc->allow_unrelated_histories))
				/* Link the unrelated history */
				remoteheads->item->object.flags |= HISTLINK;
		}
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

	if (!common_ancestor) {
		/* Rebase sets allow_unrelated_histories to auto (-1), merge sets it to
		 * 0 by default, 1 with --allow-unrelated-histories
		 * So on rebase it is allowed because the merge already happened,
		 * but it can be overriden by option_link to upgrade to a link instead.
		 */
		if (oc->allow_unrelated_histories <= 0) { /* auto or disallow */
			if (!xc->option_link && !base && !oc->allow_unrelated_histories)
				return LL_MERGE_UNRELATED;
			else if (want_history_link(xc) || (base && !oc->allow_unrelated_histories))
				/* Link the unrelated history */
				remoteheads->item->object.flags |= HISTLINK;
		}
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

#define HLINK_LEN (sizeof ("\n" HISTORY_LINK_TRAILER ": ") - 1)
/* Reads the history link from the commit message and returns it in buf */
static int get_link_from_commit(const struct merge_options_common *oc,
	struct strbuf *buf, const struct commit *commit) {

	unsigned long body_len;
	enum object_type type;

	const char *commit_buffer = read_object_file_extended(oc->repo,
		&commit->object.oid, &type, &body_len, 0);
	if (!commit_buffer || type != OBJ_COMMIT || body_len == 0)
		return 0;
	const char *body = strstr(commit_buffer, "\n\n");
	if (!body)
		return 0;

	for (const char *c = body;
		c = memmem(c, body_len - (c - commit_buffer),
		 "\n"  HISTORY_LINK_TRAILER ": ", HLINK_LEN) ;
		c += HLINK_LEN)
	{
		const char *url = c + HLINK_LEN;
		while (*url && *url == ' ') url++;
		char *urlend = strchrnul(url, ' ');

		if (!url) continue;
		strbuf_add(buf, url, urlend - url);
		break;
	}

	unuse_commit_buffer(commit, commit_buffer);
	return (!!buf->len);
}

 /**
 * @brief Prepares the initial placeholder commit for history linking
 * Its message does not contain a list of merged commit, and it has
 * no parents.
 *
 * @param commit     The commit to replace with a placeholder
 * @return 0 if success, -1 if error.
 */
static int __attribute__((warn_unused_result)) prepare_histlink_commit(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit *commit,
	struct commit *base,
	struct object_id *placeholder)
{
	//struct commit *c = commit;
	struct strbuf buf = STRBUF_INIT;
	const char *buffer = get_commit_buffer(commit, NULL);
	size_t author_len;
	char *author_ident = NULL;
	const char *author = find_commit_header(buffer, "author", &author_len);
	const char *commit_oid = oid_to_hex(&commit->object.oid);
	const char *placeholder_oid;
	struct strbuf option_link_buf = STRBUF_INIT;
	const char *option_link = xc->option_link;
	struct commit_list *parent = NULL;

	if (!option_link) {
		if (base) {
			if (!get_link_from_commit(oc, &option_link_buf, base)) {
				return error(_("base commit %s has no history link trailer"),
					oid_to_hex(&base->object.oid));
			}
		} else if (oc->rebase_head) {
			if (!get_link_from_commit(oc, &option_link_buf, oc->rebase_head)) {
				return error(_("Rebased merge commit %s has no history link trailer"),
					oid_to_hex(&oc->rebase_head->object.oid));
			}
		} else
			die(_("History link must be set with -X link=<remote>"));
		option_link = option_link_buf.buf;
	}

	if (author)
		author_ident = xmemdupz(author, author_len);

	strbuf_addf(&buf, "History-Link: %s\n"
		"\n"
		HISTORY_LINK_TRAILER ": %s %s\n",
		find_unique_abbrev(&commit->object.oid, DEFAULT_ABBREV),
		option_link,
		commit_oid);

	/* We are going to make a new commit. */
	git_committer_info(IDENT_STRICT);

	/* Link to the merge base (may be previously merged placeholder
	 * or a merged commit from the linked tree) */
	if (base)
		commit_list_insert(base, &parent);

	if (commit_tree(buf.buf, buf.len, the_hash_algo->empty_tree, parent,
			placeholder, author_ident, oc->sign_commit)) {
		/* replacement commit already exist*/
		die(_("failed to write commit object"));
	}
	strbuf_release(&buf);

	placeholder_oid = oid_to_hex(placeholder);

	strbuf_addf(oc->merge_msg, "\n" HISTORY_LINK_TRAILER ": %s %s %s\n",
		option_link,
		commit_oid,
		placeholder_oid);

	/* Ignore error - the ref may already exist, the same commit is merged
	 * elsewhere at the same COMMIT_DATE_TIME
	 */
	replace_object_oid(
		placeholder_oid,  placeholder,
		commit_oid, &commit->object.oid,
		1, 0);
	free(author_ident);
	unuse_commit_buffer(commit, buffer);
	strbuf_release(&option_link_buf);
	return 0;
}


static int remove_invalid_link(
	const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit *commit)
{
	size_t link_len = xc->option_link ? strlen(xc->option_link) : 0;
	for (char *c = oc->merge_msg->buf;
		c = memmem(c, oc->merge_msg->len - (c - oc->merge_msg->buf),
		 "\n"  HISTORY_LINK_TRAILER ": ", HLINK_LEN) ;
		c += HLINK_LEN)
	{

		if (want_history_link(xc) && !strncmp(c + HLINK_LEN, xc->option_link, link_len))
		{
			return 1;
		} else {
			/* Remove existing wrong trailer */
			int linelen = strchrnul(c + HLINK_LEN + link_len, '\n') - c + 1;
			strbuf_remove(oc->merge_msg, c - oc->merge_msg->buf, linelen);
			// Ie, repeat at same location
			c -= HLINK_LEN;
		}
	}
	return 0;
}

struct commit_list * write_merge_heads(const struct merge_options_common *oc,
		const struct merge_xopts_common *xc,
		struct commit_list *remoteheads,
		struct commit_list *bases)
{
	struct commit_list *j;
	const struct commit_list *base;
	struct commit_list *replaced_heads = NULL;
	struct commit_list **replaced_heads_tail = &replaced_heads;
	struct strbuf buf = STRBUF_INIT;

	for (j = remoteheads, base = bases; j; j = j->next, base = base ? base->next : NULL) {
		const struct object_id *oid;
		struct commit *c = j->item;
		struct merge_remote_desc *desc;
		struct object_id placeholder;
		const struct object_id *repl;

		desc = merge_remote_util(c);
		if (desc && desc->obj) {
			oid = &desc->obj->oid;
		} else {
			oid = &c->object.oid;
		}
		if (c->object.flags & HISTLINK) {
			repl = lookup_replace_object(oc->repo,
				&c->object.oid);
			if (repl == &c->object.oid) {
				/* Only prepare a link if the existing item is not already
				 * a placeholder */
				if (prepare_histlink_commit(oc, xc, c, base ? base->item : NULL, &placeholder)) {
					die(_("failed to prepare history link"));
				}
				oid = &placeholder;
			} else if (xc->option_link && !remove_invalid_link(oc, xc, c)) {
				struct commit *orig_commit = lookup_commit(oc->repo, repl);
				if (prepare_histlink_commit(oc, xc, orig_commit, base->item, &placeholder)) {
					die(_("failed to prepare history link"));
				}
				oid = &placeholder;
			} else {
				assert(want_history_link(xc) &&
					"No commits should be marked HISTLINK when removing links");
				if (is_history_link_removal(xc))
					oid = repl;
			}
		} else if (oc->rebase_head) {
			remove_invalid_link(oc, xc, c);
			oid = lookup_replace_object(oc->repo,
				&j->item->object.oid);
		}
		// FIXME: Memory leak in 6443.3
		{
			struct object *obj = parse_object(oc->repo, oid);
			c = (struct commit *)repo_peel_to_type(oc->repo, NULL, 0, obj, OBJ_COMMIT);
			replaced_heads_tail = commit_list_append(c, replaced_heads_tail);
		}
		strbuf_addf(&buf, "%s\n", oid_to_hex(&c->object.oid));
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
	struct commit_list *bases,
	int add_nl)
{
	struct commit_list * replaced_heads =
		write_merge_heads(oc, xc, remoteheads, bases);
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
		opt->variant = MERGE_VARIANT_OURS;
	else if (!strcmp(s, "theirs"))
		opt->variant = MERGE_VARIANT_THEIRS;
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
	else if (!strcmp(s, "no-link"))
		remove_history_link(opt);
	else if (skip_prefix(s, "link=", &arg)) {
		struct option o = {
			.value = &opt->option_link,
		};
		if (option_parse_link(&o, arg, 0))
			return -1;
	} else
		return 0;
	return 1;
}


static void merge_get_graph(struct repository *r,
	struct describe *describe_slab,
	struct strbuf *sb,
	struct commit_list *heads,
	unsigned int simplify_by_flags)
{
	struct rev_info rev;
	struct pretty_print_context pp = {
		.color = GIT_COLOR_AUTO,
		.fmt = CMIT_FMT_USERFORMAT,
		.abbrev = DEFAULT_ABBREV,
		.rev = &rev,
		.tcid_slab = describe_slab,
	};

	struct commit *m1, *temphead;

	repo_init_revisions(r, &rev, NULL);
	rev.graph = graph_init(&rev);
	rev.commit_format = CMIT_FMT_ONELINE;

	if (heads->next) {
		temphead = m1 = alloc_commit_node(r);
		m1->object.parsed = 1;
		m1->object.flags = simplify_by_flags;

		struct commit_list **next = &m1->parents;
		for(struct commit_list *i = heads; i; i = i->next)
			next = commit_list_append(i->item, next);
	} else {
		m1 = heads->item;
		temphead = NULL;
	}
	m1->object.flags = simplify_by_flags;


	add_decoration(&rev.treesame, &m1->object, "thismerge");
	trace2_region_enter("merge", "graph", NULL);

	assert(!rev.commits);
	assert(rev.graph);
	add_object_array(&m1->object, "This-MERGE", &rev.pending);

#if 1
	/* SIMPLIFY by decoration */
		rev.simplify_by_flags = simplify_by_flags,
		rev.simplify_by_decoration = 0;
		/* FIXME: SEGV related to treesame if simplify_merges=1:
==22633== Invalid read of size 1
==22633==    at 0x67C985: leave_one_treesame_to_parent (revision.c:3066)
==22633==    by 0x67CD00: simplify_one (revision.c:3232)
==22633==    by 0x67CE87: simplify_merges (revision.c:3286)
==22633==    by 0x67E396: prepare_revision_walk (revision.c:3655)
==22633==    by 0x5EAE1C: merge_get_graph (merge.c:336)
==22633==    by 0x5DC4A7: merge_graph (merge-guided.c:1308)
==22633==    by 0x5DC727: merge_guided_internal (merge-guided.c:1363)
==22633==    by 0x5DD31F: merge_guided (merge-guided.c:1584)
==22633==    by 0x489B2C: try_merge_strategy (merge.c:742)
==22633==    by 0x48C10E: cmd_merge (merge.c:1546)
==22633==    by 0x4065EB: run_builtin (git.c:465)
==22633==    by 0x406A1F: handle_builtin (git.c:719)
==22633==  Address 0x4 is not stack'd, malloc'd or (recently) free'd
		 */
		rev.simplify_merges = 0;
		rev.topo_order = 1;
		rev.rewrite_parents = 1;
		rev.simplify_history = 0;
		rev.limited = 1;
		rev.prune = 1;
		// rev.sort_order = REV_SORT_BY_AUTHOR_DATE;
		// rev.sort_order = REV_SORT_IN_GRAPH_ORDER;

		/* Fix */
//		rev.sources = NULL;
//		rev.sort_order = REV_SORT_IN_GRAPH_ORDER;
//		rev.show_root_diff = 1;
//		rev.verbose_header = 1;
//		rev.always_show_header = 1;
//		rev.pretty_given = 1;
//		rev.abbrev_commit = 1;
//		rev.use_terminator = 1;
//		rev.encode_email_headers = 1;
#endif

	trace2_region_enter("merge", "prepare-walk", NULL);
	int rc = prepare_revision_walk(&rev);
	trace2_region_leave("merge", "prepare-walk", NULL);
	assert(rc != -1);

	struct commit *c;
	trace2_region_enter("merge", "create-graph", NULL);

	while ((c = get_revision(&rev)) != NULL) {
//		const char *z = "";
//		if (c->parents && c->parents->next) {
//			if (!(c->parents->next->item->object.flags & simplify_by_flags)) {
//				z = "z";
//				rewrite_parents(&rev, c, skip);
//			}
//		}
//		strbuf_addf(sb, "--------%s\n", z);
//		if (simplify_by_flags) {
//			if (!(c->object.flags & simplify_by_flags)) {
//				continue;
//			}
//		}
		while (!graph_is_commit_finished(rev.graph)) {

			strbuf_addcstr(sb, "    ");
			if (graph_next_line(rev.graph, sb)) {
				if (c == temphead) {
					strbuf_addstr(sb, _("<< This merge in progress >>"));
				} else {
					repo_format_commit_message(r, c,
							_("%C(auto,yellow)%it%C(auto) (%aN) %s%d"), sb, &pp);
				}
			}
			strbuf_addch(sb, '\n');
		}
	}

	trace2_region_leave("merge", "create-graph", NULL);
	trace2_region_enter("merge", "cleanup/free", NULL);
	free(rev.treesame.entries);
	diff_free(&rev.diffopt);
	graph_clear(rev.graph);
	free_revisions(&rev);
	trace2_region_leave("merge", "cleanup/free", NULL);
	trace2_region_leave("merge", "graph", NULL);
}

static inline void select_for_graph(
	struct repository *r,
	enum decoration_type type,
	const char *label,
	struct commit *commit)
{
	repo_add_name_decoration(r, type, label, &(commit->object));
	commit->object.flags |= SIGNIFICANT;
}

#if 0
void merge_insight_record_needed_object(
		struct repository *r,
		struct merge_insight *insight,
		struct oid *oid)
{
	if (object_is_absent(oid, r))
		oid_array_append(&insight->trees, oid);
}
#endif

void merge_graph(
	struct repository *r,
	struct strbuf *sb,
	struct commit *head,
	struct commit *branch,
	struct commit *base,
	struct commit *common_ancestor,
	struct merge_insight *insight,
	struct commit *commit,
	unsigned int simplify_by_flags)
{
	struct describe *topical_cid_slab;
	struct commit_list *heads = NULL;
	struct commit_list **next = &heads;
	if (commit) {
		next = commit_list_append(commit, next);
	} else {
		next = commit_list_append(head, next);
		next = commit_list_append(branch, next);
	}
	if (insight) {
		struct list_head *e;
		int i = 1;
		char label[128];
		list_for_each_prev(e, &insight->pivots[P_BACKPORT].list) {
			struct commit_tuple *p = list_entry(e, struct commit_tuple, list);
			snprintf(label, sizeof(label),
				p->flags.backport.adapted ?
					_("Adapted Backport #%i Origin") :
					_("Trivial Backport #%i Origin"), i);
			select_for_graph(r, DECORATION_LABEL, label, p->from);
			snprintf(label, sizeof(label),
				p->flags.backport.adapted ?
					_("Adapted Backport #%i Merge") :
					_("Trivial Backport #%i Merge"), i);
			select_for_graph(r, DECORATION_REF_REMOTE, label, p->at);
			i++;
		}
		i = 1;
		list_for_each_prev(e, &insight->pivots[P_DRAFT].list) {
			struct commit_tuple *p = list_entry(e, struct commit_tuple, list);
			snprintf(label, sizeof(label), _("Draft #%i Origin"), i);
			select_for_graph(r, DECORATION_LABEL, label, p->from);
			snprintf(label, sizeof(label), _("Draft #%i Merge"), i);
			select_for_graph(r, DECORATION_REF_REMOTE, label, p->at);
			i++;
		}
		i = 1;
		list_for_each_prev(e, &insight->pivots[P_SUBTOPIC].list) {
			struct commit_tuple *p = list_entry(e, struct commit_tuple, list);
			snprintf(label, sizeof(label), _("Subtopic #%d Branch"), i);
			select_for_graph(r, DECORATION_LABEL, label, p->from);
			snprintf(label, sizeof(label), _("Subtopic #%d Merge"), i);
			select_for_graph(r, DECORATION_REF_LOCAL, label, p->at);
			i++;
		}
		i = 0;
		list_for_each_prev(e, &insight->pivots[P_PREVMERGE].list) {
			struct commit_tuple *p = list_entry(e, struct commit_tuple, list);
			if (!i++) {
				select_for_graph(r, DECORATION_LABEL,
					_("Initial Merge"), p->at);
			} else {
				snprintf(label, sizeof(label), _("Incremental Merge #%d"), i);
				select_for_graph(r, DECORATION_LABEL, label, p->at);
			}
			snprintf(label, sizeof(label), _("Alt Merge Base #%d"), i);
			select_for_graph(r, DECORATION_LABEL, label, p->from);
		}
		i = 1;
		list_for_each(e, &insight->pivots[P_TOPIC].list) {
			struct commit_tuple *p = list_entry(e, struct commit_tuple, list);
			// unsigned int topic_id = *topic_peek(&insight->topic_slab, p->from);
			unsigned int id = insight->topic.count - p->flags.topic.id;
			if (insight->topic.info[p->flags.topic.id].updates) {
				snprintf(label, sizeof(label), _("Topic #%u V%u"), id,
					insight->topic.info[p->flags.topic.id].updates +
					!p->flags.topic.update);
			} else {
				snprintf(label, sizeof(label), _("Topic #%u"), id);
			}
			select_for_graph(r, DECORATION_LABEL, label, p->from);

			if (insight->topic.info[p->flags.topic.id].updates) {
				snprintf(label, sizeof(label),
					p->flags.topic.update ? (
							insight->topic.info[p->flags.topic.id].updates != 1 ?
								_("Incremental Topic #%u V%u Merge") :
								_("Initial Topic #%u V%u Merge")) :
						_("Final Topic #%u V%u Merge"), id,
							insight->topic.info[p->flags.topic.id].updates - p->flags.topic.updateid +
							!p->flags.topic.update);
							//insight->topic.info[p->flags.topic.id].updates +
							//!p->flags.topic.update);
				/* Fixme: don't write, only read this field */
				// insight->topic.info[p->flags.topic.id].updates -= p->flags.topic.update;
			} else {
				assert(!p->flags.topic.update);
				/*
				 * A topic which is subsequenty updated is tagged with V#,
				 * but one which is only merged once omits the V1
				 */
				snprintf(label, sizeof(label),
					p->flags.topic.update ? _("Add Topic #%u V1") :
						_("Add Topic #%u"), id);
			}
			select_for_graph(r, DECORATION_LABEL, label, p->at);
			i++;
		}
		topical_cid_slab = &insight->describe;
	} else
		topical_cid_slab = NULL;
	select_for_graph(r, DECORATION_LABEL, _("Merge Head"), head);
	select_for_graph(r, DECORATION_LABEL, _("Branch"), branch);
	if (common_ancestor)
		select_for_graph(r, DECORATION_LABEL, _("Common Ancestor"), common_ancestor);
	/* FIXME: Add label for the "Last Merge" which corresponds to the Merge Base */
	if (base)
		select_for_graph(r, DECORATION_LABEL, _("Merge Base"), base);
	if (commit)
		select_for_graph(r, DECORATION_LABEL, _("This Commit"), commit);

	/* Ouput a simplified map of the merge.
		* If at verbosity = MERGE_GRAPH_AT_VERB, show only the significant
		* commits above.
		* Above this verbosity, show all participating commits
		*/
	merge_get_graph(r, topical_cid_slab, sb, heads, simplify_by_flags | SIGNIFICANT);

	free_commit_list(heads);
}


inline static const char *first_tag(const struct commit *commit)
{
	const struct name_decoration *d;
	/*
	 * FIXME: If doing git log --format=%(describe:tags), this will do an unnecessary
	 * indirect lookup.
	 * if revs->repo == the_repository, do lookup_decoration instead, to avoid one
	 * lookup_object(the_repository)
	 */
	for (d = repo_lookup_name_decoration(the_repository, &commit->object);
		d && d->type != DECORATION_REF_TAG;
		d = d->next);
	return d ? d->name : NULL;
}
static int merge_graph_display_config(const char *k, const char *v, void *cb)
{
	enum merge_graph_format *format = cb;

	if (format && !strcmp(k, "merge.displaygraph")) {
		if (!v)
			return config_error_nonbool(k);
		*format = parse_merge_graph_format(v);
	}

	return 0;
}

void init_display_merge_graph(struct display_merge_graph_opt *opt,
	enum merge_graph_format default_format)
{
	struct display_merge_graph_opt def = {
			.format = default_format,
	};
	*opt = def;
// fprintf(stderr, "%s %i\n", __FUNCTION__, default_format);
}

void enable_display_merge_graph(struct display_merge_graph_opt *opt,
	int *show_merge_graph, enum merge_graph_format format)
{
	opt->format = format;
	*show_merge_graph = !!format;
}

void disable_display_merge_graph(struct display_merge_graph_opt *opt,
	int *show_merge_graph)
{
	opt->format = MERGE_GRAPH_OFF;
	*show_merge_graph = 0;
}

void load_display_merge_graph(struct display_merge_graph_opt *opt)
{
	git_config(merge_graph_display_config, &opt->format);
// fprintf(stderr, "%s %i\n", __FUNCTION__, opt->format);
}

enum merge_graph_format parse_merge_graph_format(const char *value)
{
	switch (git_parse_maybe_bool(value)) {
	case 1:
		return MERGE_GRAPH_SUMMARY;
	case 0:
		return MERGE_GRAPH_OFF;
	default:
		break;
	}
	if (!strcmp(value, "purpose"))
		return MERGE_GRAPH_PURPOSE;
	else if (!strcmp(value, "effect"))
		return MERGE_GRAPH_EFFECT;
	else if (!strcmp(value, "diagnosis"))
		return MERGE_GRAPH_DIAGNOSIS;
	else if (!strcmp(value, "summary"))
		return MERGE_GRAPH_SUMMARY;
	else if (!strcmp(value, "full"))
		return MERGE_GRAPH_FULL;
	/*
	 * Please update _git_log() in git-completion.bash when you
	 * add new merge graph formats.
	 */
	return -1;
}
