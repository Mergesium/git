/*
 *  LibXDiff by Davide Libenzi ( File Differential Library )
 *  Copyright (C) 2003  Davide Libenzi
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, see
 *  <http://www.gnu.org/licenses/>.
 *
 *  Davide Libenzi <davidel@xmailserver.org>
 *
 */

#if !defined(XDIFF_H)
#define XDIFF_H

#ifdef __cplusplus
extern "C" {
#endif /* #ifdef __cplusplus */

/* xpparm_t.flags */
#define XDF_NEED_MINIMAL (1 << 0)

#define XDF_IGNORE_WHITESPACE (1 << 1)
#define XDF_IGNORE_WHITESPACE_CHANGE (1 << 2)
#define XDF_IGNORE_WHITESPACE_AT_EOL (1 << 3)
#define XDF_IGNORE_CR_AT_EOL (1 << 4)
#define XDF_WHITESPACE_FLAGS (XDF_IGNORE_WHITESPACE | \
			      XDF_IGNORE_WHITESPACE_CHANGE | \
			      XDF_IGNORE_WHITESPACE_AT_EOL | \
			      XDF_IGNORE_CR_AT_EOL)

#define XDF_IGNORE_BLANK_LINES (1 << 7)

#define XDF_PATIENCE_DIFF (1 << 14)
#define XDF_HISTOGRAM_DIFF (1 << 15)
#define XDF_DIFF_ALGORITHM_MASK (XDF_PATIENCE_DIFF | XDF_HISTOGRAM_DIFF)
#define XDF_DIFF_ALG(x) ((x) & XDF_DIFF_ALGORITHM_MASK)

#define XDF_INDENT_HEURISTIC (1 << 23)
#define XDF_ANY_BINARY_DIFF_UNSUPORTED (1<<24)

/* xdemitconf_t.flags */
#define XDL_EMIT_FUNCNAMES (1 << 0)
#define XDL_EMIT_NO_HUNK_HDR (1 << 1)
#define XDL_EMIT_FUNCCONTEXT (1 << 2)

/* merge simplification levels */
#define XDL_MERGE_MINIMAL 0
#define XDL_MERGE_EAGER 1
#define XDL_MERGE_ZEALOUS 2
#define XDL_MERGE_ZEALOUS_ALNUM 3

/* merge favor modes */
#define XDL_MERGE_FAVOR_NONE 0
#define XDL_MERGE_FAVOR_OURS 1
#define XDL_MERGE_FAVOR_THEIRS 2
#define XDL_MERGE_FAVOR_UNION 3

/* merge output styles */
#define XDL_MERGE_DIFF3 1
#define XDL_MERGE_ZEALOUS_DIFF3 2

typedef struct s_mmfile {
	char *ptr;
	long size;
} mmfile_t;

typedef struct s_mmbuffer {
	char *ptr;
	long size;
} mmbuffer_t;

typedef struct {
	/* Name, oid, mode */
	const char *path;

	/* worktree disposition, used as "set" flags to add_entry
	 * can be 0 if it should not be written to worktree
	 * or CE_UPDATE if the result can be written
	 * (eg, in case of D/F conflicts, the conflicting file should remain as
	 * stage 7 of the index, but not written as file to worktree)
	 */
	unsigned int set;

	/* In case of conflict, reason is a pointer to a static string
	 * explaining the nature of the conflict (ie "modify/delete" or "content")
	 */
	const char *reason;

	/* In case of conflict resolved automatically, a very brief
	 * explanation of the resolution, to be included in the one-line
	 * user-visible report on a particular file:
	 *
	 * eg:
	 * CONFLICT (content): Merge conflict in 'file' resolved by '3-way merge favoring ours'.
	 * resolution_explanation:                                   ^^^^^^^^^^^^^^^^^^^^^^^^^
	 *
	 * This string will not be freed; it can be a static string, and should not
	 * change until ll_merge is called again. ll_merge may change it.
	 */
	const char *resolution_explanation;

	/* Content buffer */
	mmbuffer_t content;
} ll_result_t;

typedef struct s_xpparam {
	unsigned long flags;

	/* -I<regex> */
	regex_t **ignore_regex;
	size_t ignore_regex_nr;

	/* See Documentation/diff-options.txt. */
	char **anchors;
	size_t anchors_nr;
} xpparam_t;

typedef struct s_xdemitcb {
	void *priv;
	int (*out_hunk)(void *,
			long old_begin, long old_nr,
			long new_begin, long new_nr,
			const char *func, long funclen);
	int (*out_line)(void *, mmbuffer_t *, int);
} xdemitcb_t;

typedef long (*find_func_t)(const char *line, long line_len, char *buffer, long buffer_size, void *priv);

typedef int (*xdl_emit_hunk_consume_func_t)(long start_a, long count_a,
					    long start_b, long count_b,
					    void *cb_data);

typedef struct s_xdemitconf {
	long ctxlen;
	long interhunkctxlen;
	unsigned long flags;
	find_func_t find_func;
	void *find_func_priv;
	xdl_emit_hunk_consume_func_t hunk_func;
} xdemitconf_t;

typedef struct s_bdiffparam {
	long bsize;
} bdiffparam_t;


#define xdl_malloc(x) xmalloc(x)
#define xdl_free(ptr) free(ptr)
#define xdl_realloc(ptr,x) xrealloc(ptr,x)

void *xdl_mmfile_first(mmfile_t *mmf, long *size);
long xdl_mmfile_size(mmfile_t *mmf);

int xdl_diff(mmfile_t *mf1, mmfile_t *mf2, xpparam_t const *xpp,
	     xdemitconf_t const *xecfg, xdemitcb_t *ecb);

#define XMP_LABEL_ANCESTOR 0
#define XMP_LABEL_HEAD 1
#define XMP_LABEL_BRANCH 2
#define XMP_MAX_LABELS 3

typedef struct s_xmparam {
	xpparam_t xpp;
	int marker_size;
	int level;
	int favor;
	int style;
	const char *labels[XMP_MAX_LABELS];
} xmparam_t;

#define DEFAULT_CONFLICT_MARKER_SIZE 7

int xdl_merge(mmfile_t *orig, mmfile_t *mf1, mmfile_t *mf2,
		xmparam_t const *xmp, ll_result_t *result);

#include "xtypes.h"

struct s_xdchange;

typedef struct s_xmctx_merge
{
	xmparam_t const xmp;
	mmfile_t *orig, *mf1, *mf2;
	xdfenv_t xe1, xe2;
	struct s_xdchange *xscr1, *xscr2;
	void *changes;
	int num_conflicts;
	int num_changes[2];
	const char *ancestor;	/* label for orig */
	const char *file1;	/* label for mf1 */
	const char *file2;	/* label for mf2 */
} xmctx_merge_t;

enum xdl_merge_result {
	XDL_MERGE_ERROR = 0,
	/* leave 1 unused, corresponds to fast-forward */
	/* leave 2 unused, corresponds to OK by external command */
	XDL_MERGE_OK = 3, /* no conflicts remain */
	XDL_MERGE_CONFLICTS_UNRESOLVED, /* guide does not apply cleanly */
};
enum xdl_merge_result xdl_merge_init(xmctx_merge_t *context);
int xdl_merge_output(xmctx_merge_t *context, mmbuffer_t *result);
void xdl_merge_cleanup(xmctx_merge_t *context);

#ifdef __cplusplus
}
#endif /* #ifdef __cplusplus */

#endif /* #if !defined(XDIFF_H) */
