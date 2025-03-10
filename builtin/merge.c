/*
 * Builtin "git merge"
 *
 * Copyright (c) 2008 Miklos Vajna <vmiklos@frugalware.org>
 *
 * Based on git-merge.sh by Junio C Hamano.
 */

#define USE_THE_INDEX_COMPATIBILITY_MACROS
#include "cache.h"
#include "config.h"
#include "parse-options.h"
#include "builtin.h"
#include "lockfile.h"
#include "run-command.h"
#include "hook.h"
#include "diff.h"
#include "diff-merges.h"
#include "refs.h"
#include "refspec.h"
#include "cache.h"
#include "commit.h"
#include "diffcore.h"
#include "revision.h"
#include "unpack-trees.h"
#include "cache-tree.h"
#include "dir.h"
#include "utf8.h"
#include "log-tree.h"
#include "color.h"
#include "rerere.h"
#include "help.h"
#include "ll-merge.h"
#include "merge.h"
#include "merge-interface.h"
#include "merge-recursive.h"
#include "merge-ort-wrappers.h"
#include "resolve-undo.h"
#include "remote.h"
#include "fmt-merge-msg.h"
#include "gpg-interface.h"
#include "sequencer.h"
#include "string-list.h"
#include "packfile.h"
#include "tag.h"
#include "alias.h"
#include "branch.h"
#include "commit-reach.h"
#include "wt-status.h"
#include "commit-graph.h"

/* strategies which can be required by other strategies.
 * eg, the "resolve" is always preceded by the "trivial"
 * strategy.
 */
#define PREREQUISITES_SHIFT 16
#define REQUIRES(a) ((a) << PREREQUISITES_SHIFT)

#define DEFAULT_TWOHEAD (1<<0)
#define DEFAULT_OCTOPUS (1<<1)
#define NO_FAST_FORWARD (1<<2)
#define TRIVIAL      	(1<<3)
#define SUBTREE_MERGE	(1<<4)
#define OCTOPUS_MERGE	(1<<5)
#define DEFAULT_GUIDED  (1<<6)

typedef enum ll_merge_result (*merge_strategy_fn_t)(
	struct merge_options_common *opt,
	struct merge_xopts_common *xc,
	struct commit *head,
	struct commit_list *remoteheads,
	struct commit_list **bases);

struct strategy {
	const char *name;
	unsigned attr;
	merge_strategy_fn_t merge;
};

static const char * const builtin_merge_usage[] = {
	N_("git merge [<options>] [<commit>...]"),
	"git merge --abort",
	"git merge --continue",
	NULL
};

static int show_diffstat = 1, shortlog_len = -1, squash;
static int option_commit = -1;
static int option_edit = -1;
static const char *option_link = NULL;
static int have_message, verify_signatures;
static int check_trust_level = 1;
static int overwrite_ignore = 1;
static struct strbuf merge_msg = STRBUF_INIT;
static struct strategy **use_strategies;
static unsigned use_strategies_nr;
static size_t use_strategies_alloc;
static const char **xopts;
static size_t xopts_nr, xopts_alloc;
static const char *branch;
static char *branch_mergeoptions;
static int verbosity;
static int allow_rerere_auto;
static int abort_current_merge;
static int quit_current_merge;
static int continue_current_merge;
static int allow_unrelated_histories;
static int show_progress = -1;
static int default_to_upstream = 1;
static int signoff;
static const char *sign_commit;
static int autostash;
static int no_verify;
static char *into_name;
static int has_commit_graph;

static enum ll_merge_result merge_trivial(struct merge_options_common *oc,
	struct merge_xopts_common *xc,
	struct commit *head, struct commit_list *remoteheads,
	struct commit_list **bases);

static struct strategy all_strategy[] = {
	{ "recursive",  0,
		merge_recursive_wrap },
	{ "octopus",    DEFAULT_OCTOPUS | OCTOPUS_MERGE,
		NULL },
	{ "ort",        DEFAULT_TWOHEAD,
		merge_ort_wrap },
	{ "trivial",	TRIVIAL,
		merge_trivial },
	{ "resolve",    REQUIRES(TRIVIAL),
		NULL },
	{ "ours",       NO_FAST_FORWARD,
		NULL },
	{ "subtree",    NO_FAST_FORWARD | SUBTREE_MERGE,
		merge_recursive_wrap },
};

static const char *pull_twohead, *pull_octopus;

static enum ff_type fast_forward = FF_ALLOW;

static const char *cleanup_arg;
static enum commit_msg_cleanup_mode cleanup_mode;

static int option_parse_message(const struct option *opt,
				const char *arg, int unset)
{
	struct strbuf *buf = opt->value;

	if (unset)
		strbuf_setlen(buf, 0);
	else if (arg) {
		strbuf_addf(buf, "%s%s", buf->len ? "\n\n" : "", arg);
		have_message = 1;
	} else
		return error(_("switch `m' requires a value"));
	return 0;
}

static enum parse_opt_result option_read_message(struct parse_opt_ctx_t *ctx,
						 const struct option *opt,
						 const char *arg_not_used,
						 int unset)
{
	struct strbuf *buf = opt->value;
	const char *arg;

	BUG_ON_OPT_ARG(arg_not_used);
	if (unset)
		BUG("-F cannot be negated");

	if (ctx->opt) {
		arg = ctx->opt;
		ctx->opt = NULL;
	} else if (ctx->argc > 1) {
		ctx->argc--;
		arg = *++ctx->argv;
	} else
		return error(_("option `%s' requires a value"), opt->long_name);

	if (buf->len)
		strbuf_addch(buf, '\n');
	if (ctx->prefix && !is_absolute_path(arg))
		arg = prefix_filename(ctx->prefix, arg);
	if (strbuf_read_file(buf, arg, 0) < 0)
		return error(_("could not read file '%s'"), arg);
	have_message = 1;

	return 0;
}

static struct strategy *get_strategy(const char *name)
{
	int i;
	struct strategy *ret;
	static struct cmdnames main_cmds, other_cmds;
	static int loaded;

	if (!name)
		return NULL;

	for (i = 0; i < ARRAY_SIZE(all_strategy); i++)
		if (!strcmp(name, all_strategy[i].name))
			return &all_strategy[i];

	if (!loaded) {
		struct cmdnames not_strategies;
		loaded = 1;

		memset(&not_strategies, 0, sizeof(struct cmdnames));
		load_command_list("git-merge-", &main_cmds, &other_cmds);
		for (i = 0; i < main_cmds.cnt; i++) {
			int j, found = 0;
			struct cmdname *ent = main_cmds.names[i];
			for (j = 0; j < ARRAY_SIZE(all_strategy); j++)
				if (!strncmp(ent->name, all_strategy[j].name, ent->len)
						&& !all_strategy[j].name[ent->len])
					found = 1;
			if (!found)
				add_cmdname(&not_strategies, ent->name, ent->len);
		}
		exclude_cmds(&main_cmds, &not_strategies);
	}
	if (!is_in_cmdlist(&main_cmds, name) && !is_in_cmdlist(&other_cmds, name)) {
		fprintf(stderr, _("Could not find merge strategy '%s'.\n"), name);
		fprintf(stderr, _("Available strategies are:"));
		for (i = 0; i < main_cmds.cnt; i++)
			fprintf(stderr, " %s", main_cmds.names[i]->name);
		fprintf(stderr, ".\n");
		if (other_cmds.cnt) {
			fprintf(stderr, _("Available custom strategies are:"));
			for (i = 0; i < other_cmds.cnt; i++)
				fprintf(stderr, " %s", other_cmds.names[i]->name);
			fprintf(stderr, ".\n");
		}
		exit(1);
	}

	CALLOC_ARRAY(ret, 1);
	ret->name = xstrdup(name);
	return ret;
}

static void add_strategies(const char *string, unsigned attr);
static void append_strategy(struct strategy *s)
{
	if (s->attr >> PREREQUISITES_SHIFT)
		add_strategies(NULL, s->attr >> PREREQUISITES_SHIFT);
	ALLOC_GROW(use_strategies, use_strategies_nr + 1, use_strategies_alloc);
	use_strategies[use_strategies_nr++] = s;
}

static int option_parse_strategy(const struct option *opt,
				 const char *name, int unset)
{
	if (unset)
		return 0;

	append_strategy(get_strategy(name));
	return 0;
}

static int option_parse_x(const struct option *opt,
			  const char *arg, int unset)
{
	if (unset)
		return 0;

	ALLOC_GROW(xopts, xopts_nr + 1, xopts_alloc);
	xopts[xopts_nr++] = xstrdup(arg);
	return 0;
}

static int option_parse_n(const struct option *opt,
			  const char *arg, int unset)
{
	BUG_ON_OPT_ARG(arg);
	show_diffstat = unset;
	return 0;
}

static struct option builtin_merge_options[] = {
	OPT_CALLBACK_F('n', NULL, NULL, NULL,
		N_("do not show a diffstat at the end of the merge"),
		PARSE_OPT_NOARG, option_parse_n),
	OPT_BOOL(0, "stat", &show_diffstat,
		N_("show a diffstat at the end of the merge")),
	OPT_BOOL(0, "summary", &show_diffstat, N_("(synonym to --stat)")),
	{ OPTION_INTEGER, 0, "log", &shortlog_len, N_("n"),
	  N_("add (at most <n>) entries from shortlog to merge commit message"),
	  PARSE_OPT_OPTARG, NULL, DEFAULT_MERGE_LOG_LEN },
	OPT_BOOL(0, "squash", &squash,
		N_("create a single commit instead of doing a merge")),
	OPT_BOOL(0, "commit", &option_commit,
		N_("perform a commit if the merge succeeds (default)")),
	OPT_BOOL('e', "edit", &option_edit,
		N_("edit message before committing")),
	OPT_CLEANUP(&cleanup_arg),
	OPT_SET_INT(0, "ff", &fast_forward, N_("allow fast-forward (default)"), FF_ALLOW),
	OPT_SET_INT_F(0, "ff-only", &fast_forward,
		      N_("abort if fast-forward is not possible"),
		      FF_ONLY, PARSE_OPT_NONEG),
	OPT_RERERE_AUTOUPDATE(&allow_rerere_auto),
	OPT_BOOL(0, "verify-signatures", &verify_signatures,
		N_("verify that the named commit has a valid GPG signature")),
	OPT_CALLBACK('s', "strategy", &use_strategies, N_("strategy"),
		N_("merge strategy to use"), option_parse_strategy),
	OPT_CALLBACK('X', "strategy-option", &xopts, N_("option=value"),
		N_("option for selected merge strategy"), option_parse_x),
	OPT_CALLBACK('m', "message", &merge_msg, N_("message"),
		N_("merge commit message (for a non-fast-forward merge)"),
		option_parse_message),
	{ OPTION_LOWLEVEL_CALLBACK, 'F', "file", &merge_msg, N_("path"),
		N_("read message from file"), PARSE_OPT_NONEG,
		NULL, 0, option_read_message },
	OPT_STRING(0, "into-name", &into_name, N_("name"),
		   N_("use <name> instead of the real target")),
	OPT__VERBOSITY(&verbosity),
	OPT_BOOL(0, "abort", &abort_current_merge,
		N_("abort the current in-progress merge")),
	OPT_BOOL(0, "quit", &quit_current_merge,
		N_("--abort but leave index and working tree alone")),
	OPT_BOOL(0, "continue", &continue_current_merge,
		N_("continue the current in-progress merge")),
	OPT_BOOL(0, "allow-unrelated-histories", &allow_unrelated_histories,
		 N_("allow merging unrelated histories")),
	OPT_CALLBACK_F(0, "link", &option_link, N_("<remote>"),
		N_("create history-link commit (default for incremental merges)"),
		PARSE_OPT_OPTARG | PARSE_OPT_NONEG, option_parse_link),
	OPT_SET_INT(0, "progress", &show_progress, N_("force progress reporting"), 1),
	{ OPTION_STRING, 'S', "gpg-sign", &sign_commit, N_("key-id"),
	  N_("GPG sign commit"), PARSE_OPT_OPTARG, NULL, (intptr_t) "" },
	OPT_AUTOSTASH(&autostash),
	OPT_BOOL(0, "overwrite-ignore", &overwrite_ignore, N_("update ignored files (default)")),
	OPT_BOOL(0, "signoff", &signoff, N_("add a Signed-off-by trailer")),
	OPT_BOOL(0, "no-verify", &no_verify, N_("bypass pre-merge-commit and commit-msg hooks")),
	OPT_END()
};

static int save_state(struct object_id *stash)
{
	int len;
	struct child_process cp = CHILD_PROCESS_INIT;
	struct strbuf buffer = STRBUF_INIT;
	int rc = -1;

	strvec_pushl(&cp.args, "stash", "create", NULL);
	cp.out = -1;
	cp.git_cmd = 1;

	if (start_command(&cp))
		die(_("could not run stash."));
	len = strbuf_read(&buffer, cp.out, 1024);
	close(cp.out);

	if (finish_command(&cp) || len < 0)
		die(_("stash failed"));
	else if (!len)		/* no changes */
		goto out;
	strbuf_setlen(&buffer, buffer.len-1);
	if (get_oid(buffer.buf, stash))
		die(_("not a valid object: %s"), buffer.buf);
	rc = 0;
out:
	strbuf_release(&buffer);
	return rc;
}

static void read_empty(const struct object_id *oid, int verbose)
{
	int i = 0;
	const char *args[7];

	args[i++] = "read-tree";
	if (verbose)
		args[i++] = "-v";
	args[i++] = "-m";
	args[i++] = "-u";
	args[i++] = empty_tree_oid_hex();
	args[i++] = oid_to_hex(oid);
	args[i] = NULL;

	if (run_command_v_opt(args, RUN_GIT_CMD))
		die(_("read-tree failed"));
}

static void reset_hard(const struct object_id *oid, int verbose)
{
	int i = 0;
	const char *args[6];

	args[i++] = "read-tree";
	if (verbose)
		args[i++] = "-v";
	args[i++] = "--reset";
	args[i++] = "-u";
	args[i++] = oid_to_hex(oid);
	args[i] = NULL;

	if (run_command_v_opt(args, RUN_GIT_CMD))
		die(_("read-tree failed"));
}

static void restore_state(const struct object_id *head,
			  const struct object_id *stash)
{
	struct strbuf sb = STRBUF_INIT;
	const char *args[] = { "stash", "apply", NULL, NULL };

	if (is_null_oid(stash))
		return;

	reset_hard(head, 1);

	args[2] = oid_to_hex(stash);

	/*
	 * It is OK to ignore error here, for example when there was
	 * nothing to restore.
	 */
	run_command_v_opt(args, RUN_GIT_CMD);

	strbuf_release(&sb);
	refresh_cache(REFRESH_QUIET);
}

/* This is called when no merge was necessary. */
static void finish_up_to_date(void)
{
	if (verbosity >= 0) {
		if (squash)
			puts(_("Already up to date. (nothing to squash)"));
		else
			puts(_("Already up to date."));
	}
}

static void squash_message(struct commit *commit, struct commit_list *remoteheads,
	struct strbuf *out)
{
	struct rev_info rev;
	struct commit_list *j;
	struct pretty_print_context ctx = {0};

	printf(_("Squash commit -- not updating HEAD\n"));

	repo_init_revisions(the_repository, &rev, NULL);
	diff_merges_suppress(&rev);
	rev.commit_format = CMIT_FMT_MEDIUM;

	commit->object.flags |= UNINTERESTING;
	add_pending_object(&rev, &commit->object, NULL);

	for (j = remoteheads; j; j = j->next)
		add_pending_object(&rev, &j->item->object, NULL);

	setup_revisions(0, NULL, &rev, NULL);
	if (prepare_revision_walk(&rev))
		die(_("revision walk setup failed"));

	ctx.abbrev = rev.abbrev;
	ctx.date_mode = rev.date_mode;
	ctx.fmt = rev.commit_format;
	strbuf_addstr(out, "Squashed commit of the following:\n");
	while ((commit = get_revision(&rev)) != NULL) {
		strbuf_addch(out, '\n');
		strbuf_addf(out, "commit %s\n",
			oid_to_hex(&commit->object.oid));
		pretty_print_commit(&ctx, commit, out);
	}
}

static void finish(struct commit *head_commit,
		   struct commit_list *remoteheads,
		   const struct object_id *new_head, const char *msg)
{
	struct strbuf reflog_message = STRBUF_INIT;
	const struct object_id *head = &head_commit->object.oid;

	if (!msg)
		strbuf_addstr(&reflog_message, getenv("GIT_REFLOG_ACTION"));
	else {
		if (verbosity >= 0)
			printf("%s\n", msg);
		strbuf_addf(&reflog_message, "%s: %s",
			getenv("GIT_REFLOG_ACTION"), msg);
	}
	if (squash) {
		squash_message(head_commit, remoteheads, &merge_msg);
	} else {
		if (verbosity >= 0 && !merge_msg.len)
			printf(_("No merge message -- not updating HEAD\n"));
		else {
			update_ref(reflog_message.buf, "HEAD", new_head, head,
				   0, UPDATE_REFS_DIE_ON_ERR);
			/*
			 * We ignore errors in 'gc --auto', since the
			 * user should see them.
			 */
			run_auto_maintenance(verbosity < 0);
			/* FIXME: memleak auto-maintenance closes the object store if enabled */
			// initialize_the_repository();
		}
	}
	if (new_head && show_diffstat) {
		struct diff_options opts;
		repo_diff_setup(the_repository, &opts);
		opts.stat_width = -1; /* use full terminal width */
		opts.stat_graph_width = -1; /* respect statGraphWidth config */
		opts.output_format |=
			DIFF_FORMAT_SUMMARY | DIFF_FORMAT_DIFFSTAT;
		opts.detect_rename = DIFF_DETECT_RENAME;
		diff_setup_done(&opts);
		diff_tree_oid(head, new_head, "", &opts);
		diffcore_std(&opts);
		diff_flush(&opts);
	}

	/* Run a post-merge hook */
	run_hooks_l("post-merge", squash ? "1" : "0", NULL);

	apply_autostash(git_path_merge_autostash(the_repository));
	strbuf_release(&reflog_message);
}

/* Get the name for the merge commit's message. */
static void merge_name(const char *remote, struct strbuf *msg)
{
	struct commit *remote_head;
	struct object_id branch_head;
	struct strbuf buf = STRBUF_INIT;
	struct strbuf bname = STRBUF_INIT;
	struct merge_remote_desc *desc;
	const char *ptr;
	char *found_ref = NULL;
	int len, early;

	strbuf_branchname(&bname, remote, 0);
	remote = bname.buf;

	oidclr(&branch_head);
	remote_head = get_merge_parent(remote);
	if (!remote_head)
		die(_("'%s' does not point to a commit"), remote);

	if (dwim_ref(remote, strlen(remote), &branch_head, &found_ref, 0) > 0) {
		if (starts_with(found_ref, "refs/heads/")) {
			strbuf_addf(msg, "%s\t\tbranch '%s' of .\n",
				    oid_to_hex(&branch_head), remote);
			goto cleanup;
		}
		if (starts_with(found_ref, "refs/tags/")) {
			strbuf_addf(msg, "%s\t\ttag '%s' of .\n",
				    oid_to_hex(&branch_head), remote);
			goto cleanup;
		}
		if (starts_with(found_ref, "refs/remotes/")) {
			strbuf_addf(msg, "%s\t\tremote-tracking branch '%s' of .\n",
				    oid_to_hex(&branch_head), remote);
			goto cleanup;
		}
	}

	/* See if remote matches <name>^^^.. or <name>~<number> */
	for (len = 0, ptr = remote + strlen(remote);
	     remote < ptr && ptr[-1] == '^';
	     ptr--)
		len++;
	if (len)
		early = 1;
	else {
		early = 0;
		ptr = strrchr(remote, '~');
		if (ptr) {
			int seen_nonzero = 0;

			len++; /* count ~ */
			while (*++ptr && isdigit(*ptr)) {
				seen_nonzero |= (*ptr != '0');
				len++;
			}
			if (*ptr)
				len = 0; /* not ...~<number> */
			else if (seen_nonzero)
				early = 1;
			else if (len == 1)
				early = 1; /* "name~" is "name~1"! */
		}
	}
	if (len) {
		struct strbuf truname = STRBUF_INIT;
		strbuf_addf(&truname, "refs/heads/%s", remote);
		strbuf_setlen(&truname, truname.len - len);
		if (ref_exists(truname.buf)) {
			strbuf_addf(msg,
				    "%s\t\tbranch '%s'%s of .\n",
				    oid_to_hex(&remote_head->object.oid),
				    truname.buf + 11,
				    (early ? " (early part)" : ""));
			strbuf_release(&truname);
			goto cleanup;
		}
		strbuf_release(&truname);
	}

	desc = merge_remote_util(remote_head);
	if (desc && desc->obj && desc->obj->type == OBJ_TAG) {
		strbuf_addf(msg, "%s\t\t%s '%s'\n",
			    oid_to_hex(&desc->obj->oid),
			    type_name(desc->obj->type),
			    remote);
		goto cleanup;
	}

	strbuf_addf(msg, "%s\t\tcommit '%s'\n",
		oid_to_hex(&remote_head->object.oid), remote);
cleanup:
	free(found_ref);
	strbuf_release(&buf);
	strbuf_release(&bname);
}

static void parse_branch_merge_options(char *bmo)
{
	const char **argv;
	int argc;

	if (!bmo)
		return;
	argc = split_cmdline(bmo, &argv);
	if (argc < 0)
		die(_("Bad branch.%s.mergeoptions string: %s"), branch,
		    _(split_cmdline_strerror(argc)));
	REALLOC_ARRAY(argv, argc + 2);
	MOVE_ARRAY(argv + 1, argv, argc + 1);
	argc++;
	argv[0] = "branch.*.mergeoptions";
	parse_options(argc, argv, NULL, builtin_merge_options,
		      builtin_merge_usage, 0);
	free(argv);
}

static int git_merge_config(const char *k, const char *v, void *cb)
{
	int status;
	const char *str;

	if (branch &&
	    skip_prefix(k, "branch.", &str) &&
	    skip_prefix(str, branch, &str) &&
	    !strcmp(str, ".mergeoptions")) {
		free(branch_mergeoptions);
		branch_mergeoptions = xstrdup(v);
		return 0;
	}

	if (!strcmp(k, "merge.diffstat") || !strcmp(k, "merge.stat"))
		show_diffstat = git_config_bool(k, v);
	else if (!strcmp(k, "merge.verifysignatures"))
		verify_signatures = git_config_bool(k, v);
	else if (!strcmp(k, "pull.twohead"))
		return git_config_string(&pull_twohead, k, v);
	else if (!strcmp(k, "pull.octopus"))
		return git_config_string(&pull_octopus, k, v);
	else if (!strcmp(k, "commit.cleanup"))
		return git_config_string(&cleanup_arg, k, v);
	else if (!strcmp(k, "merge.ff")) {
		int boolval = git_parse_maybe_bool(v);
		if (0 <= boolval) {
			fast_forward = boolval ? FF_ALLOW : FF_NO;
		} else if (v && !strcmp(v, "only")) {
			fast_forward = FF_ONLY;
		} /* do not barf on values from future versions of git */
		return 0;
	} else if (!strcmp(k, "merge.defaulttoupstream")) {
		default_to_upstream = git_config_bool(k, v);
		return 0;
	} else if (!strcmp(k, "commit.gpgsign")) {
		sign_commit = git_config_bool(k, v) ? "" : NULL;
		return 0;
	} else if (!strcmp(k, "gpg.mintrustlevel")) {
		check_trust_level = 0;
	} else if (!strcmp(k, "merge.autostash")) {
		autostash = git_config_bool(k, v);
		return 0;
	}

	status = fmt_merge_msg_config(k, v, cb);
	if (status)
		return status;
	status = git_gpg_config(k, v, NULL);
	if (status)
		return status;
	return git_diff_ui_config(k, v, cb);
}


static int read_tree_trivial(struct object_id *common, struct object_id *head,
			     struct object_id *one)
{
	int i, nr_trees = 0;
	struct tree *trees[MAX_UNPACK_TREES];
	struct tree_desc t[MAX_UNPACK_TREES];
	struct unpack_trees_options opts;

	memset(&opts, 0, sizeof(opts));
	opts.src_index = &the_index;
	opts.dst_index = &the_index;
	opts.update = 1;
	opts.verbose_update = 1;
	opts.trivial_merges_only = 1;
	opts.merge = 1;
	opts.preserve_ignored = 0; /* FIXME: !overwrite_ignore */
	trees[nr_trees] = parse_tree_indirect(common);
	if (!trees[nr_trees++])
		return -1;
	trees[nr_trees] = parse_tree_indirect(head);
	if (!trees[nr_trees++])
		return -1;
	trees[nr_trees] = parse_tree_indirect(one);
	if (!trees[nr_trees++])
		return -1;
	opts.fn = threeway_merge;
	cache_tree_free(&active_cache_tree);
	for (i = 0; i < nr_trees; i++) {
		parse_tree(trees[i]);
		init_tree_desc(t+i, trees[i]->buffer, trees[i]->size);
	}
	return unpack_trees(nr_trees, t, &opts);
}

static void write_tree_trivial(struct object_id *oid)
{
	if (write_cache_as_tree(oid, 0, NULL))
		die(_("git write-tree failed to write a tree"));
}

/* NEEDSWORK: this fn is heavily hardcoded for recursive/ort,
 * should be more flexible to allow any strategy
 */
static enum ll_merge_result try_merge_strategy(const struct strategy *strategy,
				  struct merge_options_common *oc,
				  struct merge_xopts_common *xc,
			      struct commit_list *remoteheads,
			      struct commit *head,
			      struct commit_list **bases)
{
	struct lock_file lock = LOCK_INIT;

// fprintf(stderr,_("report from %s at %s:%i\n"), __FUNCTION__, __FILE__, __LINE__);
	if (!remoteheads)
		return LL_MERGE_UPTODATE;

// fprintf(stderr,_("report from %s at %s:%i\n"), __FUNCTION__, __FILE__, __LINE__);
	hold_locked_index(&lock, LOCK_DIE_ON_ERROR);

	if (strategy->merge) {
		enum ll_merge_result res;

		res = strategy->merge(oc, xc, head, remoteheads, bases);
		if (res <= LL_MERGE_ERROR || res >= LL_MERGE_REQUIRES_INDEX_V5)
			rollback_lock_file(&lock);
		else if (write_locked_index(oc->repo->index, &lock,
					COMMIT_LOCK | (SKIP_IF_UNCHANGED & ~!(res != LL_MERGE_OK_FF))))
			die(_("unable to write %s"), get_index_file());
		return res;
	} else {
		struct commit_list *common;

		if (!remoteheads->next)
			common = get_merge_bases(head, remoteheads->item);
		else {
			struct commit_list *list = remoteheads;
			commit_list_insert(head, &list);
			common = get_octopus_merge_bases(list);
			free(list);
		}

		enum ll_merge_result common_res =
			merge_common_scenarios_multibase(oc, xc, head, remoteheads, common);
		if (common_res <= LL_MERGE_ERROR || common_res >= LL_MERGE_REQUIRES_INDEX_V5) {
			rollback_lock_file(&lock);
			return common_res;
		} else if (common_res != LL_MERGE_CONFLICTS_UNRESOLVED) {
			if (write_locked_index(oc->repo->index, &lock,
					COMMIT_LOCK | (SKIP_IF_UNCHANGED & ~!(common_res != LL_MERGE_OK_FF))))
				die(_("unable to write %s"), get_index_file());
			return common_res;
		}
		rollback_lock_file(&lock);

		int cmd_res = try_merge_command(the_repository,
					 strategy->name, xopts_nr, xopts,
					 common, oc->head_label, remoteheads);

		free_commit_list(common);
		/*
		 * The backend exits with 1 when conflicts are
		 * left to be resolved, with 2 when it does not
		 * handle the given merge at all.
		 */
		return cmd_res == 2 ? LL_MERGE_EEXIST :
			cmd_res == 1 ? LL_MERGE_CONFLICTS_UNRESOLVED :
			!cmd_res ? LL_MERGE_OK :
			LL_MERGE_ERROR;
	}
}

static void count_diff_files(struct diff_queue_struct *q,
			     struct diff_options *opt, void *data)
{
	int *count = data;

	(*count) += q->nr;
}

static int count_unmerged_entries(void)
{
	int i, ret = 0;

	for (i = 0; i < active_nr; i++)
		if (ce_stage(active_cache[i]))
			ret++;

	return ret;
}

static void add_strategies(const char *string, unsigned attr)
{
	int i;

	if (string) {
		struct string_list list = STRING_LIST_INIT_DUP;
		struct string_list_item *item;
		string_list_split(&list, string, ' ', -1);
		for_each_string_list_item(item, &list)
			append_strategy(get_strategy(item->string));
		string_list_clear(&list, 0);
		return;
	}
	for (i = 0; i < ARRAY_SIZE(all_strategy); i++)
		if (all_strategy[i].attr & attr)
			append_strategy(&all_strategy[i]);

}

static void read_merge_msg(struct strbuf *msg)
{
	const char *filename = git_path_merge_msg(the_repository);
	strbuf_reset(msg);
	if (strbuf_read_file(msg, filename, 0) < 0)
		die_errno(_("Could not read from '%s'"), filename);
}

static void postpone_commit(const struct merge_options_common *oc,
	const char *err_msg)
{
	if (err_msg)
		error("%s", err_msg);
	fprintf(stderr,
		_("Not committing merge; use 'git commit' to complete the merge.\n"));
	strbuf_addch(oc->merge_msg, '\n');
	exit(1);
}

static const char merge_editor_comment[] =
N_("Please enter a commit message to explain why this merge is necessary,\n"
   "especially if it merges an updated upstream into a topic branch.\n"
   "\n");

static const char scissors_editor_comment[] =
N_("An empty message aborts the commit.\n");

static const char no_scissors_editor_comment[] =
N_("Lines starting with '%c' will be ignored, and an empty message aborts\n"
   "the commit.\n");

static struct commit_list *prepare_to_commit(const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	struct commit_list *bases)  __attribute__((warn_unused_result));
static struct commit_list *prepare_to_commit(const struct merge_options_common *oc,
	const struct merge_xopts_common *xc,
	struct commit_list *remoteheads,
	struct commit_list *bases)
{
	const char *index_file = get_index_file();

	// FIXME: writing remote heads to disk is not needed when auto-committing,
	// except if GPG signing fails and the commit must be postponed.
	// postpone_commit does a 2nd replacement!!!!
	struct commit_list *replaced_heads =
		write_merge_state(oc, xc, remoteheads, bases, 1);
	if (!no_verify) {
		int invoked_hook;

		if (run_commit_hook(0 < option_edit, index_file, &invoked_hook,
				    "pre-merge-commit", NULL))
			postpone_commit(oc, NULL);
		/*
		 * Re-read the index as pre-merge-commit hook could have updated it,
		 * and write it out as a tree.  We must do this before we invoke
		 * the editor and after we invoke run_status above.
		 */
		if (invoked_hook)
			discard_cache();
	}
	read_cache_from(index_file);
	if (squash)
		BUG("the control must not reach here under --squash");
	if (0 < option_edit) {
		strbuf_addch(oc->merge_msg, '\n');
		if (cleanup_mode == COMMIT_MSG_CLEANUP_SCISSORS) {
			wt_status_append_cut_line(oc->merge_msg);
			strbuf_commented_addf(oc->merge_msg, "\n");
		}
		strbuf_commented_addf(oc->merge_msg, _(merge_editor_comment));
		if (cleanup_mode == COMMIT_MSG_CLEANUP_SCISSORS)
			strbuf_commented_addf(oc->merge_msg, _(scissors_editor_comment));
		else
			strbuf_commented_addf(oc->merge_msg,
				_(no_scissors_editor_comment), comment_line_char);
	}
	if (signoff)
		append_signoff(oc->merge_msg, ignore_non_trailer(oc->merge_msg->buf, oc->merge_msg->len), 0);
	if (run_commit_hook(0 < option_edit, get_index_file(), NULL,
			    "prepare-commit-msg",
			    git_path_merge_msg(the_repository), "merge", NULL))
		postpone_commit(oc, NULL);
	if (0 < option_edit) {
		if (launch_editor(git_path_merge_msg(the_repository), NULL, NULL))
			postpone_commit(oc, NULL);
	}

	if (!no_verify && run_commit_hook(0 < option_edit, get_index_file(),
					  NULL, "commit-msg",
					  git_path_merge_msg(the_repository), NULL))
		postpone_commit(oc, NULL);

	read_merge_msg(oc->merge_msg);
	cleanup_message(oc->merge_msg, cleanup_mode, 0);
	if (!oc->merge_msg->len)
		postpone_commit(oc, _("Empty commit message."));
	return replaced_heads;
}

static enum ll_merge_result merge_trivial(struct merge_options_common *oc,
	struct merge_xopts_common *xc,
	struct commit *head, struct commit_list *remoteheads,
	struct commit_list **bases)
{
	struct commit_list *common;
	enum ll_merge_result res;

	if (!remoteheads->next)
		common = get_merge_bases(head, remoteheads->item);
	else {
		struct commit_list *list = remoteheads;
		commit_list_insert(head, &list);
		common = get_octopus_merge_bases(list);
		free(list);
	}

	if(common) {
		*bases = common;
		if (common->item != head || oc->fast_forward == FF_NO) {
			int r = read_tree_trivial(&common->item->object.oid, &head->object.oid, &remoteheads->item->object.oid);
			if (!r) {
				printf(_("Wonderful.\n"));
				return LL_MERGE_OK;
			}
			res = LL_MERGE_CONFLICTS_UNRESOLVED;
		} else {
			free_commit_list(common);
			res = LL_MERGE_EINVAL; /* refuse to do trivial if FF is possible */
		}
	} else
		res = LL_MERGE_UNRELATED;

	printf(_("Nope.\n"));
	return res;
}

static int finish_automerge(const struct merge_options_common *oc,
				const struct merge_xopts_common *xc,
				struct commit *head,
			    int head_subsumed,
			    struct commit_list *remoteheads,
			    struct commit_list *bases,
			    struct object_id *result_tree,
			    const struct strategy *wt_strategy)
{
	struct commit_list *parents = NULL, *replaced_heads;
	struct strbuf buf = STRBUF_INIT;
	struct object_id result_commit;

	/* We are going to make a new commit. */
	git_committer_info(IDENT_STRICT);

	write_tree_trivial(result_tree);
	parents = remoteheads;
	replaced_heads = prepare_to_commit(oc, xc, parents, bases);
	if (!head_subsumed || fast_forward == FF_NO)
		commit_list_insert(head, &replaced_heads);
	if (commit_tree(merge_msg.buf, merge_msg.len, result_tree, replaced_heads,
			&result_commit, NULL, sign_commit))
		die(_("failed to write commit object"));
	strbuf_addf(&buf, "Merge made by the '%s' strategy.", wt_strategy->name);
	finish(head, remoteheads, &result_commit, buf.buf);
	strbuf_release(&buf);
	remove_merge_branch_state(the_repository);
	free_commit_list(parents);
	return 0;
}

static int evaluate_result(void)
{
	int cnt = 0;
	struct rev_info rev;

	/* Check how many files differ. */
	repo_init_revisions(the_repository, &rev, "");
	setup_revisions(0, NULL, &rev, NULL);
	rev.diffopt.output_format |=
		DIFF_FORMAT_CALLBACK;
	rev.diffopt.format_callback = count_diff_files;
	rev.diffopt.format_callback_data = &cnt;
	run_diff_files(&rev, 0);

	/*
	 * Check how many unmerged entries are
	 * there.
	 */
	cnt += count_unmerged_entries();

	return cnt;
}

/*
 * Pretend as if the user told us to merge with the remote-tracking
 * branch we have for the upstream of the current branch
 */
static int setup_with_upstream(const char ***argv)
{
	struct branch *branch = branch_get(NULL);
	int i;
	const char **args;

	if (!branch)
		die(_("No current branch."));
	if (!branch->remote_name)
		die(_("No remote for the current branch."));
	if (!branch->merge_nr)
		die(_("No default upstream defined for the current branch."));

	args = xcalloc(st_add(branch->merge_nr, 1), sizeof(char *));
	for (i = 0; i < branch->merge_nr; i++) {
		if (!branch->merge[i]->dst)
			die(_("No remote-tracking branch for %s from %s"),
			    branch->merge[i]->src, branch->remote_name);
		args[i] = branch->merge[i]->dst;
	}
	args[i] = NULL;
	*argv = args;
	return i;
}

static int default_edit_option(void)
{
	static const char name[] = "GIT_MERGE_AUTOEDIT";
	const char *e = getenv(name);
	struct stat st_stdin, st_stdout;

	if (have_message)
		/* an explicit -m msg without --[no-]edit */
		return 0;

	if (e) {
		int v = git_parse_maybe_bool(e);
		if (v < 0)
			die(_("Bad value '%s' in environment '%s'"), e, name);
		return v;
	}

	/* Use editor if stdin and stdout are the same and is a tty */
	return (!fstat(0, &st_stdin) &&
		!fstat(1, &st_stdout) &&
		isatty(0) && isatty(1) &&
		st_stdin.st_dev == st_stdout.st_dev &&
		st_stdin.st_ino == st_stdout.st_ino &&
		st_stdin.st_mode == st_stdout.st_mode);
}

static struct commit_list *reduce_parents(struct commit *head_commit,
					  int *head_subsumed,
					  struct commit_list *remoteheads)
{
	struct commit_list *parents, **remotes;

	/*
	 * Is the current HEAD reachable from another commit being
	 * merged?  If so we do not want to record it as a parent of
	 * the resulting merge, unless --no-ff is given.  We will flip
	 * this variable to 0 when we find HEAD among the independent
	 * tips being merged.
	 */
	*head_subsumed = 1;

	/* Find what parents to record by checking independent ones. */
	parents = reduce_heads(remoteheads);

	remoteheads = NULL;
	remotes = &remoteheads;
	while (parents) {
		struct commit *commit = pop_commit(&parents);
		if (commit == head_commit)
			*head_subsumed = 0;
		else
			remotes = &commit_list_insert(commit, remotes)->next;
	}
	return remoteheads;
}

static void prepare_merge_message(struct strbuf *merge_names, struct strbuf *merge_msg)
{
	struct fmt_merge_msg_opts opts;

	memset(&opts, 0, sizeof(opts));
	opts.add_title = !have_message;
	opts.shortlog_len = shortlog_len;
	opts.credit_people = (0 < option_edit);
	opts.into_name = into_name;

	fmt_merge_msg(merge_names, merge_msg, &opts);
}

static void handle_fetch_head(struct commit_list **remotes, struct strbuf *merge_names)
{
	const char *filename;
	int fd, pos, npos;
	struct strbuf fetch_head_file = STRBUF_INIT;
	const unsigned hexsz = the_hash_algo->hexsz;

	if (!merge_names)
		merge_names = &fetch_head_file;

	filename = git_path_fetch_head(the_repository);
	fd = xopen(filename, O_RDONLY);

	if (strbuf_read(merge_names, fd, 0) < 0)
		die_errno(_("could not read '%s'"), filename);
	if (close(fd) < 0)
		die_errno(_("could not close '%s'"), filename);

	for (pos = 0; pos < merge_names->len; pos = npos) {
		struct object_id oid;
		char *ptr;
		struct commit *commit;

		ptr = strchr(merge_names->buf + pos, '\n');
		if (ptr)
			npos = ptr - merge_names->buf + 1;
		else
			npos = merge_names->len;

		if (npos - pos < hexsz + 2 ||
		    get_oid_hex(merge_names->buf + pos, &oid))
			commit = NULL; /* bad */
		else if (memcmp(merge_names->buf + pos + hexsz, "\t\t", 2))
			continue; /* not-for-merge */
		else {
			char saved = merge_names->buf[pos + hexsz];
			merge_names->buf[pos + hexsz] = '\0';
			commit = get_merge_parent(merge_names->buf + pos);
			merge_names->buf[pos + hexsz] = saved;
		}
		if (!commit) {
			if (ptr)
				*ptr = '\0';
			die(_("not something we can merge in %s: %s"),
			    filename, merge_names->buf + pos);
		}
		remotes = &commit_list_insert(commit, remotes)->next;
	}

	if (merge_names == &fetch_head_file)
		strbuf_release(&fetch_head_file);
}

static struct commit_list *collect_parents(
					   struct merge_options_common *oc,
					   struct commit *head_commit,
					   int *head_subsumed,
					   int argc, const char **argv,
					   struct strbuf *merge_msg)
{
	int i;
	struct commit_list *remoteheads = NULL;
	struct commit_list **remotes = &remoteheads;
	struct strbuf merge_names = STRBUF_INIT, *autogen = NULL;

	if (merge_msg && !squash && (!have_message || shortlog_len))
		autogen = &merge_names;

	if (head_commit)
		remotes = &commit_list_insert(head_commit, remotes)->next;

	if (argc == 1 && !strcmp(argv[0], "FETCH_HEAD")) {
		handle_fetch_head(remotes, autogen);
		remoteheads = reduce_parents(head_commit, head_subsumed, remoteheads);
	} else {
		for (i = 0; i < argc; i++) {
			struct commit *commit = get_merge_parent(argv[i]);
			if (!commit)
				help_unknown_ref(argv[i], "merge",
						 _("not something we can merge"));
			remotes = &commit_list_insert(commit, remotes)->next;
		}
		remoteheads = reduce_parents(head_commit, head_subsumed, remoteheads);
		if (autogen) {
			struct commit_list *p;
			for (p = remoteheads; p; p = p->next)
				merge_name(merge_remote_util(p->item)->name, autogen);
		}
	}

	if (autogen) {
		prepare_merge_message(autogen, merge_msg);
		strbuf_release(autogen);
	}

	return remoteheads;
}

static int merging_a_throwaway_tag(struct commit *commit)
{
	char *tag_ref;
	struct object_id oid;
	int is_throwaway_tag = 0;

	/* Are we merging a tag? */
	if (!merge_remote_util(commit) ||
	    !merge_remote_util(commit)->obj ||
	    merge_remote_util(commit)->obj->type != OBJ_TAG)
		return is_throwaway_tag;

	/*
	 * Now we know we are merging a tag object.  Are we downstream
	 * and following the tags from upstream?  If so, we must have
	 * the tag object pointed at by "refs/tags/$T" where $T is the
	 * tagname recorded in the tag object.  We want to allow such
	 * a "just to catch up" merge to fast-forward.
	 *
	 * Otherwise, we are playing an integrator's role, making a
	 * merge with a throw-away tag from a contributor with
	 * something like "git pull $contributor $signed_tag".
	 * We want to forbid such a merge from fast-forwarding
	 * by default; otherwise we would not keep the signature
	 * anywhere.
	 */
	tag_ref = xstrfmt("refs/tags/%s",
			  ((struct tag *)merge_remote_util(commit)->obj)->tag);
	if (!read_ref(tag_ref, &oid) &&
	    oideq(&oid, &merge_remote_util(commit)->obj->oid))
		is_throwaway_tag = 0;
	else
		is_throwaway_tag = 1;
	free(tag_ref);
	return is_throwaway_tag;
}

int cmd_merge(int argc, const char **argv, const char *prefix)
{
	struct object_id result_tree, stash, head_oid;
	struct commit *head_commit;
	struct strbuf buf = STRBUF_INIT;
	int i, ret = -1, head_subsumed;
	enum ll_merge_result best_ms = LL_MERGE_EINVAL;
	int best_cnt = -1;
	const struct strategy *best_strategy = NULL, *wt_strategy = NULL;
	struct commit_list *remoteheads = NULL, *p;
	struct commit_list **additional_remoteheads = NULL;
	void *branch_to_free;
	int orig_argc = argc;
	struct commit_list *bases = NULL;

	if (argc == 2 && !strcmp(argv[1], "-h"))
		usage_with_options(builtin_merge_usage, builtin_merge_options);

	prepare_repo_settings(the_repository);
	the_repository->settings.command_requires_full_index = 0;

	/*
	 * Check if we are _not_ on a detached HEAD, i.e. if there is a
	 * current branch.
	 */
	branch = branch_to_free = resolve_refdup("HEAD", 0, &head_oid, NULL);
	if (branch)
		skip_prefix(branch, "refs/heads/", &branch);

	init_diff_ui_defaults();
	git_config(git_merge_config, NULL);

	/* prepare_commit_graph */
	has_commit_graph = corrected_commit_dates_enabled(the_repository);
	if (!branch || is_null_oid(&head_oid))
		head_commit = NULL;
	else
		head_commit = lookup_commit_or_die(&head_oid, "HEAD");

	if (branch_mergeoptions)
		parse_branch_merge_options(branch_mergeoptions);
	argc = parse_options(argc, argv, prefix, builtin_merge_options,
			builtin_merge_usage, 0);
	if (shortlog_len < 0)
		shortlog_len = (merge_log_config > 0) ? merge_log_config : 0;

	if (verbosity < 0 && show_progress == -1)
		show_progress = 0;

	if (abort_current_merge) {
		int nargc = 2;
		const char *nargv[] = {"reset", "--merge", NULL};
		struct strbuf stash_oid = STRBUF_INIT;

		if (orig_argc != 2)
			usage_msg_opt(_("--abort expects no arguments"),
			      builtin_merge_usage, builtin_merge_options);

		if (!file_exists(git_path_merge_head(the_repository)))
			die(_("There is no merge to abort (MERGE_HEAD missing)."));

		if (read_oneliner(&stash_oid, git_path_merge_autostash(the_repository),
		    READ_ONELINER_SKIP_IF_EMPTY))
			unlink(git_path_merge_autostash(the_repository));

		/* Invoke 'git reset --merge' */
		ret = cmd_reset(nargc, nargv, prefix);

		if (stash_oid.len)
			apply_autostash_oid(stash_oid.buf);

		strbuf_release(&stash_oid);
		goto done;
	}

	if (quit_current_merge) {
		if (orig_argc != 2)
			usage_msg_opt(_("--quit expects no arguments"),
				      builtin_merge_usage,
				      builtin_merge_options);

		remove_merge_branch_state(the_repository);
		ret = 0;
		goto done;
	}

	if (continue_current_merge) {
		int nargc = 1;
		const char *nargv[] = {"commit", NULL};

		if (orig_argc != 2)
			usage_msg_opt(_("--continue expects no arguments"),
			      builtin_merge_usage, builtin_merge_options);

		if (!file_exists(git_path_merge_head(the_repository)))
			die(_("There is no merge in progress (MERGE_HEAD missing)."));

		/* Invoke 'git commit' */
		ret = cmd_commit(nargc, nargv, prefix);
		goto done;
	}

	if (read_cache_unmerged())
		die_resolve_conflict("merge");

	if (file_exists(git_path_merge_head(the_repository))) {
		/*
		 * There is no unmerged entry, don't advise 'git
		 * add/rm <file>', just 'git commit'.
		 */
		if (advice_enabled(ADVICE_RESOLVE_CONFLICT))
			die(_("You have not concluded your merge (MERGE_HEAD exists).\n"
				  "Please, commit your changes before you merge."));
		else
			die(_("You have not concluded your merge (MERGE_HEAD exists)."));
	}
	if (ref_exists("CHERRY_PICK_HEAD")) {
		if (advice_enabled(ADVICE_RESOLVE_CONFLICT))
			die(_("You have not concluded your cherry-pick (CHERRY_PICK_HEAD exists).\n"
			    "Please, commit your changes before you merge."));
		else
			die(_("You have not concluded your cherry-pick (CHERRY_PICK_HEAD exists)."));
	}
	resolve_undo_clear();

	if (option_edit < 0)
		option_edit = default_edit_option();

	cleanup_mode = get_cleanup_mode(cleanup_arg, 0 < option_edit);

	if (verbosity < 0)
		show_diffstat = 0;

	if (squash) {
		if (fast_forward == FF_NO)
			die(_("options '%s' and '%s' cannot be used together"), "--squash", "--no-ff.");
		if (option_commit > 0)
			die(_("options '%s' and '%s' cannot be used together"), "--squash", "--commit.");
		/*
		 * squash can now silently disable option_commit - this is not
		 * a problem as it is only overriding the default, not a user
		 * supplied option.
		 */
		option_commit = 0;
	}

	if (allow_unrelated_histories) {
		if (option_link)
			die(_("options '%s' and '%s' cannot be used together"), "--allow-unrelated-histories", "--link.");
	}

	if (option_commit < 0)
		option_commit = 1;

	if (!argc) {
		if (default_to_upstream)
			argc = setup_with_upstream(&argv);
		else
			die(_("No commit specified and merge.defaultToUpstream not set."));
	} else if (argc == 1 && !strcmp(argv[0], "-")) {
		argv[0] = "@{-1}";
	}

	if (!argc)
		usage_with_options(builtin_merge_usage,
			builtin_merge_options);

	struct merge_options_common oc = {
		.missing_objects = OID_ARRAY_INIT,
	};
	oc.repo = the_repository;
	oc.overwrite_ignore = overwrite_ignore;
	oc.allow_unrelated_histories = allow_unrelated_histories;
	oc.option_link = option_link;
	oc.option_commit = option_commit;
	oc.sign_commit = sign_commit;
	oc.fast_forward = fast_forward;
	oc.show_progress = show_progress;
	oc.xopts_nr = xopts_nr;
	oc.xopts = xopts;
	oc.head_label = "HEAD";
	oc.merge_msg = &merge_msg;
	merge_options_common_config(&oc);

	if (!head_commit) {
		/*
		 * If the merged head is a valid one there is no reason
		 * to forbid "git merge" into a branch yet to be born.
		 * We do the same for "git pull".
		 */
		struct object_id *remote_head_oid;
		if (squash)
			die(_("Squash commit into empty head not supported yet"));
		if (fast_forward == FF_NO)
			die(_("Non-fast-forward commit does not make sense into "
			    "an empty head"));
		remoteheads = collect_parents(&oc, head_commit, &head_subsumed,
					      argc, argv, NULL);
		if (!remoteheads)
			die(_("%s - not something we can merge"), argv[0]);
		if (remoteheads->next)
			die(_("Can merge only exactly one commit into empty head"));

		if (verify_signatures)
			verify_merge_signature(remoteheads->item, verbosity,
					       check_trust_level);

		remote_head_oid = &remoteheads->item->object.oid;
		read_empty(remote_head_oid, 0);
		update_ref("initial pull", "HEAD", remote_head_oid, NULL, 0,
			   UPDATE_REFS_DIE_ON_ERR);
		ret = 0;
		goto done;
	}

	/*
	 * All the rest are the commits being merged; prepare
	 * the standard merge summary message to be appended
	 * to the given message.
	 */
	trace2_region_enter("merge", "collect_parents", the_repository);
	remoteheads = collect_parents(&oc, head_commit, &head_subsumed,
				      argc, argv, &merge_msg);
	trace2_region_leave("merge", "collect_parents", the_repository);

	if (!head_commit || !argc)
		usage_with_options(builtin_merge_usage,
			builtin_merge_options);

	if (verify_signatures) {
		for (p = remoteheads; p; p = p->next) {
			verify_merge_signature(p->item, verbosity,
					       check_trust_level);
		}
	}

	strbuf_addstr(&buf, "merge");
	for (p = remoteheads; p; p = p->next)
		strbuf_addf(&buf, " %s", merge_remote_util(p->item)->name);
	setenv("GIT_REFLOG_ACTION", buf.buf, 0);
	strbuf_reset(&buf);

	/* The GITHEAD_* envars are only used for git-merge-octopus */
	for (p = remoteheads; p; p = p->next) {
		struct commit *commit = p->item;
		strbuf_addf(&buf, "GITHEAD_%s",
			    oid_to_hex(&commit->object.oid));
		setenv(buf.buf, merge_remote_util(commit)->name, 1);
		strbuf_reset(&buf);
		if (fast_forward != FF_ONLY && merging_a_throwaway_tag(commit))
			fast_forward = FF_NO;
		/* The merge strategy will append more heads, like guides,
		 * if it uses them in the merge. It becomes an octopus merge.
		 */
		additional_remoteheads = &p->next;
	}

	if (!use_strategies) {
		if (!remoteheads)
			best_ms = LL_MERGE_UPTODATE; /* already up-to-date */
		else if (!remoteheads->next)
			add_strategies(pull_twohead, DEFAULT_TWOHEAD);
		else
			add_strategies(pull_octopus, DEFAULT_OCTOPUS);
	}

	struct merge_xopts_common xc = {
		.renormalize = 1,
		.option_link = option_link,
	};

	if (use_strategies_nr) {
		for (i = 0; i < use_strategies_nr; i++) {
			if (use_strategies[i]->attr & NO_FAST_FORWARD)
				fast_forward = FF_NO;
		}

		update_ref("updating ORIG_HEAD", "ORIG_HEAD",
		&head_commit->object.oid, NULL, 0, UPDATE_REFS_DIE_ON_ERR);

		if (autostash)
			create_autostash(the_repository,
					git_path_merge_autostash(the_repository));

		/*
		* At this point, we need a real merge.  No matter what strategy
		* we use, it would operate on the index, possibly affecting the
		* working tree, and when resolved cleanly, have the desired
		* tree in the index -- this means that the index must be in
		* sync with the head commit.  The strategies are responsible
		* to ensure this.
		*/
		if (use_strategies_nr == 1 ||
			/*
			* Stash away the local changes so that we can try more than one.
			*/
			save_state(&stash))
			oidclr(&stash);

		for (i = 0; i < use_strategies_nr && best_ms >= LL_MERGE_CONFLICTS_UNRESOLVED; i++) {
			enum ll_merge_result ms;
			if (i & (ms < LL_MERGE_EINVAL)) {
				printf(_("Rewinding the tree to pristine...\n"));
				restore_state(&head_commit->object.oid, &stash);
			}
			if (use_strategies_nr != 1)
				printf(_("Trying merge strategy %s...\n"),
					use_strategies[i]->name);
			/*
			* Remember which strategy left the state in the working
			* tree.
			*/
			wt_strategy = use_strategies[i];

			oc.subtree_shift = !!(wt_strategy->attr & SUBTREE_MERGE);
			oc.fast_forward = (wt_strategy->attr & NO_FAST_FORWARD) ? FF_NO : fast_forward;
			free_commit_list(bases); bases = NULL;
			ms = try_merge_strategy(wt_strategy, &oc, &xc,
						remoteheads,
						head_commit,
						&bases);

			if (ms < best_ms) best_ms = ms;
			if (ms < LL_MERGE_EINVAL) {
				int cnt = (use_strategies_nr > 1) ? evaluate_result() : 0;
				if (best_cnt <= 0 || cnt <= best_cnt) {
					best_strategy = wt_strategy;
					best_cnt = cnt;
				}
			}
		}
	}

	/*
	 * Report to the user; ret is set here where known, deferred
	 * if it depends on a later step like applying stash
	 */
	switch (best_ms) {
		case LL_MERGE_ERROR:
			exit(128);
			break;
		case LL_MERGE_UPTODATE: /* Already up to date */
			finish_up_to_date();
		case LL_MERGE_OK_EXTERNAL: /* Done by external command. say nothing. */
			ret = 0;
			break;
		case LL_MERGE_OK_FF: /* Fast forward */
			{
				struct strbuf msg = STRBUF_INIT;
				strbuf_addf(&msg, "Fast-forward%s",
					have_message ? " (no commit created; -m option ignored)" : "");

				finish(head_commit, remoteheads, &remoteheads->item->object.oid,
					msg.buf);
				remove_merge_branch_state(the_repository);
				strbuf_release(&msg);
			}
			ret = 0;
		break;
		case LL_MERGE_OK:
			/* Clean solve, or guide used */
			if (!option_commit) {
				fprintf(stderr, _("Automatic merge went well; "
					"stopped before committing as requested\n"));
				ret = 0;
			}
			break;

		case LL_MERGE_UNSUPPORTED:
			/* Some of the merge can only be merged manually (eg. symlink vs
			 * file, or binary files)
			 * The difference to UNRESOLVED is that there is no conflicted file
			 * with UNSUPPORTED
			 */
		case LL_MERGE_CONFLICTS_UNRESOLVED:
			/* Cannot be merged, eg, unsolved D/F conflict */
//			break;
			if (best_strategy != wt_strategy) {
				/* Best strategy was found, has conflicts not in tree, need to
				 * redo */
				printf(_("Rewinding the tree to pristine...\n"));
				restore_state(&head_commit->object.oid, &stash);
				printf(_("Using the %s strategy to prepare resolving by hand.\n"),
					best_strategy->name);
				free_commit_list(bases); bases = NULL;
				try_merge_strategy(best_strategy, &oc, &xc, remoteheads,
						head_commit, &bases);
			}
			printf(_("Automatic merge failed; "
					"fix conflicts and then commit the result.\n"));
			ret = 1;
			break;

		case LL_MERGE_CANT_FASTFORWARD:
			fprintf(stderr,	"fatal: %s\n", _("Not possible to fast-forward, aborting."));
			ret = 1;
			break;

		case LL_MERGE_UNRELATED:
			fprintf(stderr,
				_("refusing to merge unrelated histories\n"));
			ret = 1;
			break;

		case LL_MERGE_REQUIRES_INDEX_V5:
				fprintf(stderr, "%s\n",
					_("Index v5+ required (GIT_INDEX_VERSION, index.version)"));
				ret = 1;
			break;
		case LL_MERGE_EINVAL:
			/* No strategy can handle the merge, eg. an octopus might work,
			 * but the list of allowed strategies does not include one.
			 * All of the allowed strategies are round holes not fitting the
			 * square peg request.
			 */
			ret = 1;
			if (use_strategies_nr > 1)
				fprintf(stderr,
					_("No merge strategy handled the merge.\n"));
			else if (use_strategies_nr)
				fprintf(stderr, _("Merge with strategy %s failed.\n"),
					use_strategies[0]->name);
			break;
		case LL_MERGE_EEXIST:
			ret = 1;
			break;
	}

	/* document/rerere conflicts */
	switch (best_ms) {
		case LL_MERGE_UNSUPPORTED:
		case LL_MERGE_CONFLICTS_UNRESOLVED:
			repo_rerere(the_repository, allow_rerere_auto);
			ret = 1;
			break;
		default: break;
	}

	/* Auto-commit as needed */
	switch (best_ms) {
		case LL_MERGE_OK:
			if (!option_commit) break;
			ret = finish_automerge(&oc, &xc,
			head_commit, head_subsumed,
					remoteheads, bases,
					&result_tree, wt_strategy);
			remoteheads = NULL;
		case LL_MERGE_OK_EXTERNAL:
		default:
			break;
	}

	/* Restore stash if necessary */
	switch (best_ms) {
		case LL_MERGE_OK:
			if (!option_commit) break;
		case LL_MERGE_OK_FF:
		case LL_MERGE_CANT_FASTFORWARD:
		case LL_MERGE_UNRELATED:
		case LL_MERGE_REQUIRES_INDEX_V5:
		case LL_MERGE_EINVAL:
		case LL_MERGE_EEXIST:
			restore_state(&head_commit->object.oid, &stash);
			apply_autostash(git_path_merge_autostash(the_repository));
			break;
		case LL_MERGE_UNSUPPORTED:
		case LL_MERGE_CONFLICTS_UNRESOLVED:
		case LL_MERGE_OK_EXTERNAL:
		case LL_MERGE_UPTODATE:
			break;
		case LL_MERGE_ERROR:
			break;
	}

	/* Finish with squash or leave unfinished state */
	if (squash) {
		switch (best_ms) {
			case LL_MERGE_OK:
				if (option_commit) break;
			default:
				break;
		}
	}
	else
		/* Auto-commit as needed */
		switch (best_ms) {
			case LL_MERGE_OK:
				if (!option_commit) break;
				ret = finish_automerge(&oc, &xc,
						head_commit, head_subsumed,
						remoteheads, bases,
						&result_tree, wt_strategy);
				remoteheads = NULL;
			default:
				break;
			case LL_MERGE_EEXIST:
			case LL_MERGE_EINVAL:
			case LL_MERGE_UNRELATED:
				apply_autostash(git_path_merge_autostash(the_repository));
				break;
		}

	/* document what guides were used, if any */
	switch (best_ms) {
		case LL_MERGE_CONFLICTS_UNRESOLVED:
			/*
			* We can't use cleanup_mode because if we're not using the editor,
			* get_cleanup_mode will return COMMIT_MSG_CLEANUP_SPACE instead, even
			* though the message is meant to be processed later by git-commit.
			* Thus, we will get the cleanup mode which is returned when we _are_
			* using an editor.
			*/
			{
				enum commit_msg_cleanup_mode cm = get_cleanup_mode(cleanup_arg, 1);
			if (cm == COMMIT_MSG_CLEANUP_SCISSORS || cm == COMMIT_MSG_CLEANUP_ALL)
				strbuf_addch(&merge_msg, '\n');
//			append_conflicts_hint(&the_index, &merge_msg, cm);

				append_conflicts_hint(&the_index, &merge_msg, cm);
			}
			break;
		default: break;
	}

	/* Finish with squash state */
	if (squash)
		switch (best_ms) {
			case LL_MERGE_OK_FF:
			case LL_MERGE_OK_EXTERNAL:
			case LL_MERGE_OK:
			case LL_MERGE_CONFLICTS_UNRESOLVED:
				git_test_write_commit_graph_or_die();
				write_file_buf(git_path_squash_msg(the_repository),
						merge_msg.buf, merge_msg.len);
				break;
			default:
				break;
		}
	else
		/* Leave unfinished state */
		switch (best_ms) {
			case LL_MERGE_OK_FF:
			case LL_MERGE_OK_EXTERNAL:
			case LL_MERGE_EEXIST:
			case LL_MERGE_UPTODATE:
				break;
			case LL_MERGE_OK:
				if (option_commit) break;
			default:
			{
				struct commit_list *replaced_heads;
				strbuf_addch(&merge_msg, '\n');
				replaced_heads = write_merge_heads(&oc, &xc, remoteheads, bases);
				write_file_buf(git_path_merge_msg(the_repository),
						merge_msg.buf, merge_msg.len);
				free_commit_list(replaced_heads);
			}
			case LL_MERGE_UNRELATED:
			case LL_MERGE_EINVAL:
			case LL_MERGE_ERROR:
			case LL_MERGE_REQUIRES_INDEX_V5:
			case LL_MERGE_CANT_FASTFORWARD:
				break;
		}

done:
	free_commit_list(remoteheads);
	free_commit_list(bases);
	strbuf_release(&buf);
	free(branch_to_free);
	return ret;
}
