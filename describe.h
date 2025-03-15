#ifndef DESCRIBE_H
#define DESCRIBE_H
/*
 * Guided Merge Strategy
 * Copyright (C) 2022 Radu Hociung
 *
 */
#include "commit.h"

struct repository;
struct rev_info;

#define REVISION_DESCRIBE_DEPTH_INIT 0
#define DESCRIBE_ABBREV MINIMUM_ABBREV

declare_commit_slab(describe, struct describe_data);

/**
 * @brief Mark a commit as head of branch of a topical commit-id tree
 * 
 * @param repo - repository where commits are stored
 * @param slab - commit slab used to track the topical relationships
 * @param branch - commit at the head of the branch
 * @param tag_domain - 1 to read tags from this branch, 0 to ignore them
 */
void describe_init_head(
	struct repository *repo,
	struct describe *slab,
	struct commit *branch,
	enum decoration_type tag_domain);

void describe_update_data(
	struct repository *repo,
	struct describe *slab,
	struct commit *child,
	struct commit_list *parent,
	enum decoration_type tag_domain);

void describe_get_internal(
	struct strbuf *sb,
	struct rev_info *rev,
	struct describe *slab,
	const struct commit *commit,
	int abbrev);

#define describe_get(b,rev,slab,c) describe_get_internal((b),(rev),(slab),(c),DESCRIBE_ABBREV)

const char * describe_commit(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *commit,
	int abbrev
);

const char * describe_commit_no_fallback(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *commit,
	int abbrev
);

const char * describe_named_parent(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *child,
	enum decoration_type tag_domain,
	unsigned *depth);

#define cid(c) describe_commit(NULL, NULL, c, DESCRIBE_ABBREV)

void init_describe_slab(struct describe *slab);
void free_describe_slab(struct describe *slab);

#endif
