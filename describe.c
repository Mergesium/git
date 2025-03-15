/*
 * Guided Merge Strategy
 * Copyright (C) 2022 Radu Hociung
 *
 */
#include "describe.h"
#include "commit.h"
#include "repository.h"
#include "revision.h"
#include "refs.h"

// #define TRACE 1

struct describe_data {

	/* merged branches which are longer-lived than MAX_TAG_DEPH
	 * will not have topical commit ID's. The largest topical commit ID
	 * which will be expressed is <tag>-999999-g<sha1-abbrev>
	 * TODO: Test that trees deeper than this don't crash git.
	 * (double free on deep_clear())
	 * When branch depth is higher, the abbrev sha1 will be used
	 * instead.
	 */
	/* FIXME: with MAX_TAG_DEPTH = 400 (or less than 583), SEGV when
	 * git --no-pager show -s 7ef1d72edd  in jwt project
	*/
	#define MAX_TAG_DEPTH 50000
	unsigned depth : 20;
	enum decoration_type tag_domain : 3;
	const struct commit **named_parent;
};

implement_static_commit_slab(describe, struct describe_data);

inline static int still_needs_name(struct describe *slab, struct commit *commit)
{
	struct describe_data *data =
		describe_peek(slab, commit);
	return data && data->named_parent && !(*data->named_parent);
}

inline static const struct name_decoration *first_tag_deco(const struct commit *commit, enum decoration_type tag_domain)
{
	const struct name_decoration *d;
	for (d = repo_lookup_name_decoration(the_repository, &commit->object);
		d && d->type != tag_domain;
		d = d->next);
	return d;
}

inline static const char *first_tag(const struct commit *commit, enum decoration_type tag_domain)
{
	const struct name_decoration *d = first_tag_deco(commit, tag_domain);
	return d ? d->name : NULL;
}

extern int decoration_loaded;

static void init_head(struct describe_data *data, struct commit *branch, enum decoration_type tag_domain)
{
	data->depth = REVISION_DESCRIBE_DEPTH_INIT;
	assert(sizeof(*data->named_parent) == sizeof(struct commit *));
	assert(!data->named_parent);
	data->named_parent = xmalloc(sizeof(*data->named_parent));
	data->tag_domain = tag_domain;
	if (tag_domain != DECORATION_NONE && first_tag(branch, tag_domain))
		*data->named_parent = branch;
	else
		*data->named_parent = NULL;
}

/* On a branch that is in the NONE domain, switching to TAG domain means looking at
 * every commit, finding the tags, and splitting the branch into segments at every
 * tag.
 * Return pointer to last undescribed commit (end of described trunk), if no tag was found
 * Return NULL if at least one tag was found.
 */
static struct commit * describe_redomain(
	struct repository *repo,
	struct describe *slab,
	struct commit *commit,
	enum decoration_type tag_domain)
{
	int found = 0;
	struct commit *last_seen = commit;
	struct describe_data *cd = describe_at(slab, commit);

#if TRACE
fprintf(stderr, "\t %%%%%% %s %.7s\n", __FUNCTION__, oid_to_hex(&commit->object.oid));
#endif
	if (!cd->named_parent)
		/* If starting from just below a tag, init a new head */
		init_head(cd, commit, tag_domain);
	const struct commit **named_parent = cd->named_parent;

	struct commit* c = commit->parents->item;
	unsigned depth = cd->depth + 1;
	cd = describe_peek(slab, c);
	for(; cd && cd->named_parent ; c = c->parents->item, cd = describe_peek(slab, c)) {
		// assert(!*cd->named_parent);
		cd->named_parent = named_parent;
		cd->tag_domain = tag_domain;
		if (depth == REVISION_DESCRIBE_DEPTH_INIT) {
			init_head(cd, c, tag_domain);
			named_parent = cd->named_parent;
		} else {
#if TRACE
		/* Depth is overwritten when a anonymous branch with tags becomes tagged eg. (ugrep git log e0aa524..e8127bb) */
		if (cd->depth != depth)
			fprintf(stderr, "\t %%%%%% %s ovr depth @ %s from %u to %u\n", __FUNCTION__, chex(c), cd->depth, depth);
#endif
			cd->depth = depth;
		}

		const char *tag = first_tag(c, tag_domain);
		if(tag) {
			*cd->named_parent = c;
#if TRACE
fprintf(stderr, "\t <<< %s %s .%u >> \"%s\"\n", __FUNCTION__, chex(c), cd->depth, tag);
#endif
			//depth = ;
			depth = REVISION_DESCRIBE_DEPTH_INIT;
			named_parent = NULL;
			found = 1;
		} else
			depth++;
		if (!c->parents)
			return NULL; /* tell caller search is complete */
		last_seen = c;
	}
	return found ? NULL : last_seen;
}

/* FIXME: Why does v5.18-rc4-21-g38d741cb70b30 show undescribed subtopics:
    *   v5.18-rc4-21-g38d741cb70b30 (Linus Torvalds) Merge tag 'drm-fixes-2022-04-29' of git://anongit.freedesktop.org/drm/drm (This Commit)
    |\
    | *   v5.18-rc4-3-g9d9f720733b7e (Dave Airlie) Merge tag 'amd-drm-fixes-5.18-2022-04-27' of https://gitlab.freedesktop.org/agd5f/linux into drm-fixes (Branch, Add Topic #2)
    | |\
    | | * fb8cc3318e47e (Prike Liang / Alex Deucher) drm/amdgpu: keep mmhub clock gating being enabled during s2idle suspend (Topic #2)
		  ^^^^^^^^^^^^^
    | *   v5.18-rc4-2-g22c73ba44bb05 (Dave Airlie) Merge tag 'drm-intel-fixes-2022-04-28' of git://anongit.freedesktop.org/drm/drm-intel into drm-fixes (Adapted Backport #1 Merge)
    | |\
    | | * f7e1089f43761 (Ville Syrj<C3><A4>l<C3><A4> / Joonas Lahtinen) drm/i915/fbc: Consult hw.crtc instead of uapi.crtc
	      ^^^^^^^^^^^^^
    | | * 4ae4dd2e26fdf (Imre Deak / Joonas Lahtinen) drm/i915: Fix SEL_FETCH_PLANE_*(PIPE_B+) register addresses
    | | * c05d8332f5d23 (Jouni H<C3><B6>gander / Joonas Lahtinen) drm/i915: Check EDID for HDR static metadata when choosing blc
    | | * ed911c9f9dcb2 (Hans de Goede / Joonas Lahtinen) drm/i915: Fix DISP_POS_Y and DISP_HEIGHT defines
    | * |   v5.18-rc4-1-g43f2c104f0e8a (Dave Airlie) Merge tag 'drm-misc-fixes-2022-04-27' of git://anongit.freedesktop.org/drm/drm-misc into drm-fixes (Add Topic #1, refs/conflicts/l/v1/43f2c104f0e8a723da72cf2b63f85008ec827fe2)
    | |\ \
    | | |/
    | |/|
    | | * dc3ae06c5f217 (Samuel Holland / Maxime Ripard) drm/sun4i: Remove obsolete references to PHYS_OFFSET (Topic #1)
    * | v5.18-rc4-20-g249aca0d3d631 (Linus Torvalds) Merge tag 'net-5.18-rc5' of git://git.kernel.org/pub/scm/linux/kernel/git/netdev/net (Merge Head)
    |/
    * v5.18-rc4 (Linus Torvalds) Linux 5.18-rc4 (Common Ancestor, Adapted Backport #1 Origin, tag: v5.18-rc4)
 */
static void describe_last_attempt(
	struct repository *repo,
	struct describe *slab,
	struct commit *commit,
	enum decoration_type tag_domain)
{
	/*
	 * When a graph needs a describe name, but walking the tree needs to end
	 * due to UNINTERESTING parents, make a last attempt to find a tagged
	 * commit along the first-parent ancestry for a limited number of parents
	 * If a tag exists, but is deeper than this fixed limit, it won't be
	 * found, and the resulting graph will contain sha commit names instead
	 * of nicely described names. This is not optimal, but not wrong,
	 * and it's preferable to have undescribed commits rather than
	 * search the history infinitely, possibly to th beggining.
	 * This limited search saves time/memory/performance in case of
	 * very deep, untagged tree, at the cost of showing undescribed
	 * commits.
	 * The limit is arbitrarily set at a depth of 1000 commits below the
	 * last UNINTERESTING parent.
	 */
	struct commit *p, *c;
	const struct commit **named_parent;
	struct describe_data *cd =
		describe_at(slab, commit);
	unsigned depth = cd->depth + 1;

	assert(cd);
	assert(cd->tag_domain);

#if TRACE
fprintf(stderr, "\t ___ %s %s\n", __FUNCTION__,
	find_unique_abbrev(&commit->object.oid, 7));
#endif

	/* FIXME: This may fail if starting to look for tags in parents that were just transitioned
	 * from non-tag domain to tag-domain
	 */
	// assert(!first_tag_deco(commit));

	if (commit == *cd->named_parent) {
		named_parent = xmalloc(sizeof(*named_parent));
		*named_parent = NULL;
	} else {
		named_parent = cd->named_parent;
	}
	assert(commit->object.parsed);
	assert(tag_domain != DECORATION_NONE);
	struct describe_data *pd;
	if (commit->parents)
	for (c = commit, p = c->parents->item, pd = describe_at(slab, p);
			depth <= MAX_TAG_DEPTH;
			++depth, c = p, p = c->parents->item, cd = pd,
				pd = describe_at(slab, p))
	{
		if (!pd->named_parent) {
			assert(named_parent);
			pd->named_parent = named_parent;
			pd->depth = depth;
			assert(cd->tag_domain);
			pd->tag_domain = cd->tag_domain;
			if (tag_domain != DECORATION_NONE && first_tag_deco(p, tag_domain)) {
#if TRACE
fprintf(stderr, "\t === %s %.7s >> \"%s\" @ d=%u\n", __FUNCTION__, oid_to_hex(&p->object.oid), first_tag_deco(p, pd->tag_domain)->name, depth);
#endif
				assert(!*pd->named_parent && "should not overwrite a previously found named_parent"); 
				*pd->named_parent = p;
				break;
			}
		} else {
			assert(!*named_parent);
			*named_parent = c;
#if TRACE
fprintf(stderr, "\t ^^^ %s %s .%u\n", __FUNCTION__, chex(c), cd->depth);
#endif
			assert(cd->tag_domain);
			assert(c);
			if (pd->tag_domain != DECORATION_NONE)
				break;
			else {
				/* Re-domained branch */
				//struct commit * reb = p;
				pd->tag_domain = cd->tag_domain;
				if (!*pd->named_parent && first_tag_deco(p, pd->tag_domain)) {
#if 0
	/* Nothing special needs to be done */
					assert(!*pd->named_parent);
					if (*pd->named_parent) {
						assert(*pd->named_parent != p && "The previously known tag must be lower, not here");
						/* A tag was already found lower than here. Must split the segment
						 * It should not be possible for this commit to be tagged, because tag_domain was NONE
						 */
						assert(0 && "implement-me");
					}
#endif
					*pd->named_parent = p;
#if TRACE
fprintf(stderr, "\t +++ %s %s .%u >> \"%s\"\n", __FUNCTION__, chex(p), pd->depth, first_tag_deco(p, pd->tag_domain)->name);
#endif
					/* split */
					p = p->parents->item;
					struct describe_data *ppd =	describe_peek(slab, p);
					if (!ppd || !ppd->named_parent)
						/* Don't advance below the tag if it hasn't already been visited */
						break;
					assert(ppd->tag_domain == DECORATION_NONE);
					ppd->named_parent = NULL;

					/* While redomaining the trunk, multiple tags (or none) may be found.
					 * The purpose of the call is to turn all commits NONE to TAG domain
					 * and do the tag checks that were avoided before due to NONE.
					 */
					describe_redomain(repo, slab, p, pd->tag_domain);
					/* Found the tag that completes the "last attempt", done. */
					break;
				} else if (p->parents) {
#if TRACE
fprintf(stderr, "\t +++ %s %s .%u\n", __FUNCTION__, chex(p), pd->depth);
#endif
//					p = p->parents->item;
					//depth = pd->depth + 1;
					//cd = pd;
					/* re-domain the parent of this re-domained commit */
					struct commit *skip_to_commit;
					if (! (skip_to_commit = describe_redomain(repo, slab, p, pd->tag_domain))) {
						break;
					} else {
						c = skip_to_commit;
						pd = describe_peek(slab, c);
						depth = pd->depth;
						named_parent = pd->named_parent;
					}
					p = c->parents->item;
					/* But then continue the loop looking for the first tag if the redomain found nothing.
					 * TODO: the redomained commits are re-visited, which is wasteful.
					 */
				}
			}
		}
		if ((repo_parse_commit_gently(repo, p, 0) < 0) || !p->parents)
			break;
		assert(p->object.parsed);
	}
}

void describe_init_head(
	struct repository *repo,
	struct describe *slab,
	struct commit *branch,
	enum decoration_type tag_domain)
{
	struct describe_data *data = describe_at(slab, branch);
#if TRACE
fprintf(stderr, "%s %s idx=%u tag_domain=%i%s\n", __FUNCTION__,
	find_unique_abbrev(&branch->object.oid, 7), branch->index, tag_domain, !data->named_parent ? " alloc head" : "");
#endif

	if (!data->named_parent) {
		init_head(data, branch, tag_domain);
		if (tag_domain && !*data->named_parent)
			describe_last_attempt(repo, slab, branch, tag_domain);
	} else if (tag_domain > data->tag_domain) {
		data->tag_domain = tag_domain;

		if (tag_domain && !*data->named_parent) {
			if (first_tag_deco(branch, tag_domain)) {
				*data->named_parent = branch;
	#if TRACE
	fprintf(stderr, "\t @@@ %s %.7s\n", __FUNCTION__, oid_to_hex(&branch->object.oid));
	#endif
			} else {
				*data->named_parent = NULL;
				describe_last_attempt(repo, slab, branch, tag_domain);
			}
		}// else
//		*(data->named_parent) = NULL;

//	*(data->named_parent) = (tag_domain && first_tag_deco(branch)) ?
//		branch : NULL;
	}
}


void describe_update_data(
	struct repository *repo,
	struct describe *slab,
	struct commit *child,
	struct commit_list *parent,
	enum decoration_type tag_domain)
{
	struct commit *p = parent->item;
	struct describe_data *pdata;

	assert(child->object.parsed);

	pdata =	describe_at(slab, p);
	if (!pdata->named_parent) {
		if (parent == child->parents) {
			/* first-parent */
			struct describe_data *cdata =
				describe_at(slab, child);
#if TRACE & 0
		fprintf(stderr, _("report from %s at %s:%i     parent %.*s %u\n"), __FUNCTION__, __FILE__, __LINE__,
			7, phex, cdata->tag_domain);
#endif
			if (!!cdata->named_parent/* | !pdata->named_parent*/) {
				assert(cdata->named_parent);
				if (cdata->tag_domain && first_tag_deco(child, cdata->tag_domain)) {
					// assert(!*cdata->named_parent);
					if (!*cdata->named_parent) {
						*cdata->named_parent = child;
#if TRACE
fprintf(stderr, "\t ttt %s %.7s\n", __FUNCTION__, oid_to_hex(&child->object.oid));
#endif
					}
					init_head(pdata, p, cdata->tag_domain);
				} else if (cdata->depth < MAX_TAG_DEPTH || 1) {
					unsigned d = cdata->depth + 1;
					pdata->named_parent = cdata->named_parent;
// #if TRACE
// fprintf(stderr, "\t aaa %s %.7s\n", __FUNCTION__, oid_to_hex(&p->object.oid));
// #endif
					pdata->depth = d;
					pdata->tag_domain = cdata->tag_domain;
				} else {
//BUG("L231");
					pdata->named_parent = NULL;
					/* Don't init depth, so valgrind can find invalid use */
					pdata->tag_domain = cdata->tag_domain;
				}
			} else {
				cdata->tag_domain = tag_domain;
				/* Tag search exceeded MAX_TAG_DEPTH. Deeper commits don't have a named_parent. */
//BUG("L238");
				pdata->named_parent = NULL;
				/* Don't init depth, so valgrind can find invalid use */
				pdata->tag_domain = cdata->tag_domain;
			}
		} else {
			/* Merged head */
			pdata->named_parent = xmalloc(sizeof(*pdata->named_parent));
			*pdata->named_parent = NULL;
			pdata->depth = REVISION_DESCRIBE_DEPTH_INIT;
			pdata->tag_domain = DECORATION_NONE;
		}
#if 1
		// assert(!pdata->tag_domain || !*pdata->named_parent);
//		assert(pdata->named_parent);
		if (pdata->named_parent && (!!pdata->tag_domain & !*pdata->named_parent)) {
			if (first_tag_deco(p, pdata->tag_domain))
				*(pdata->named_parent) = p;
			else
				if (parent == child->parents) {

					int notfound = repo_parse_commit_gently(repo,p,0);
					if (notfound)
						repo_parse_commit_or_die(repo, parent->item);

					//if (repo_parse_commit(repo, parent->item) < 0)
					//	die("unable to parse commit %s", find_unique_abbrev(&parent->item->object.oid, 7));
					describe_last_attempt(repo, slab, p, pdata->tag_domain);
				}
//		} else {
//			describe_last_attempt(repo, slab, child, tag_domain);
		}
#endif
	} else if (parent == child->parents) {

		assert(pdata);
		assert(pdata->named_parent);
		struct describe_data *cdata =
			describe_at(slab, child);
		if (!cdata->named_parent) {
			cdata->tag_domain = tag_domain;
			describe_last_attempt(repo, slab, child, tag_domain);
		}
		assert(cdata->named_parent);
		if (!pdata->tag_domain) {
			if (cdata->tag_domain) {
				//if (*pdata->named_parent)
				{
					/* was: assert(!*pdata->named_parent); */
			#if TRACE
					fprintf(stderr, _("***** labelled branch met unlabelled parent in %s segment *** "
						"@ %s\n"), *pdata->named_parent ? "CLOSED" : "OPEN",  chex(child));
			#endif
				}
				if (cdata->named_parent != pdata->named_parent) {
			#if TRACE
					fprintf(stderr, "\t qqq %s %s .%u\n", __FUNCTION__,	chex(p), cdata->depth + 1);
			#endif
					pdata->tag_domain = cdata->tag_domain;
					if (first_tag_deco(p, pdata->tag_domain)) {
						*(pdata->named_parent) = p;
						if (p->parents) {
							p = p->parents->item;
							pdata =	describe_peek(slab, p);
							if (pdata && pdata->named_parent) {
								pdata->named_parent = NULL;
								// pdata->tag_domain = cdata->tag_domain;
								describe_redomain(repo, slab, p, cdata->tag_domain);
							}
						}
					} else
						describe_last_attempt(repo, slab, p, pdata->tag_domain);

#if 0
					// *cdata->named_parent = child;
					/* Fixme: non tag_domain branch is updated first,
					* then updating a tag_domain does not fetch tags
					*/
					/* The ancestors are switched from non-tag to tag domain
					*/
					unsigned depth = cdata->depth + 1;
					char end_of_segment;
					assert(cdata->tag_domain == DECORATION_REF_TAG);
					const struct commit **head_of_segment_ptr = pdata->named_parent;
					const struct name_decoration *label = NULL;
					for (struct commit *anc = p;; anc = anc->parents->item) {
						struct describe_data *adata = describe_peek(slab, anc);
						if (!adata || !adata->named_parent)
							break;
						assert(!adata->tag_domain);
						end_of_segment = (*adata->named_parent == anc);
						if (depth == REVISION_DESCRIBE_DEPTH_INIT) {
							/* The commit above is a labelled commit, this one starts a new tagged segment */
							adata->named_parent = xmalloc(sizeof(*adata->named_parent));
							head_of_segment_ptr = adata->named_parent;
#if TRACE
fprintf(stderr, "\t  %s at %s:%i: alloc %p below %s\n", __FUNCTION__, __FILE__, __LINE__, adata->named_parent, label->name);
#endif
							*(adata->named_parent) = NULL;
						}
						else {
							adata->named_parent = head_of_segment_ptr;
						}
						adata->tag_domain = DECORATION_REF_TAG;
						adata->depth = depth++;
						if (end_of_segment)
							depth = REVISION_DESCRIBE_DEPTH_INIT;

						if ((label = first_tag_deco(anc, adata->tag_domain))) {
							*(adata->named_parent) = anc;
							depth = REVISION_DESCRIBE_DEPTH_INIT;
						}
						if (!anc->parents)
							break;
					}
//					pdata->tag_domain = cdata->tag_domain;
//					if (first_tag_deco(p, pdata->tag_domain))
//						*(pdata->named_parent) = p;
//					else
//						describe_last_attempt(repo, slab, p, pdata->tag_domain);
				//} else if (*cdata->named_parent) {
				//	*(cdata->named_parent) = child;
#endif
				}
			} else {
				assert(cdata->named_parent);
				if (!*cdata->named_parent) {
				/* Nothing to do, this child already points to a head */
				//} else {
					// cdata->named_parent = 
					//assert(cdata->named_parent);
					//assert(!*cdata->named_parent);
					*cdata->named_parent = child; /* child pointing to itself  means "end of segment", continue from my parent, adding my depth to the total count */
#if TRACE
					fprintf(stderr, _("End of segment @ %.7s\n"), chex(child));
#endif
				}
			}
		} else if (!cdata->tag_domain) {
			/* untagged domain expanded down to meet the tagged domain parent */
			assert(!*cdata->named_parent);
			assert(cdata->named_parent != pdata->named_parent);
			if (!*cdata->named_parent)
				if (cdata->named_parent != pdata->named_parent) {
					*cdata->named_parent = child;
#if TRACE
fprintf(stderr, "\t TTT %s %s .%u\n", __FUNCTION__, chex(child), cdata->depth);
#endif
				}
		}

	} else {
#if TRACE
fprintf(stderr, "report from %s at %s:%i %s pdata=%p parent=%p\n", __FUNCTION__, __FILE__, __LINE__,
	find_unique_abbrev(&child->object.oid, 7), pdata, parent);
#endif

	}

}

/*
 * Find the ancestor commit which contains the label to be used in the
 * describe string, and its depth relative to the child.
 */
const char *describe_named_parent(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *child,
	enum decoration_type tag_domain,
	unsigned *depth)
{
	unsigned curdepth = 0;
	const struct commit *c = child;

	if (!slab->slab_size)
		return NULL;
#if TRACE
	// const char *chex = find_unique_abbrev(&c->object.oid, 7);
fprintf(stderr, "%s ENTER, WANT name for %s - tag=%s remote=%s lookingfor=%s\n", __FUNCTION__,
	chex(c),
	first_tag(c, DECORATION_REF_TAG), first_tag(c, DECORATION_REF_REMOTE), first_tag(c, tag_domain));
#endif
	const char *name;

	do {
		struct describe_data *cd =
			describe_peek(slab, c);
#ifdef DESCRIBE_AUTO_DECORATIONS
		if ((tag_domain == DESCRIBE_DECORATION_AUTO) & !!cd)
			tag_domain = cd->tag_domain;
#endif
#if TRACE
fprintf(stderr, "\t   vvv %s @ %s %u - dom=%i t=%s\n", __FUNCTION__,
	find_unique_abbrev(&c->object.oid, 7),
	curdepth, cd ? cd->tag_domain : -1, first_tag(c, DECORATION_REF_TAG));
#endif
		if (!cd || !cd->named_parent)
			/* label search exceeded MAX_DEPTH, no describe data avail */
			return NULL;
		else if (*cd->named_parent == c) {
			if (c->parents) {
				if (cd->tag_domain) {
					name = first_tag(c, tag_domain);
					if (!name)
						curdepth += 1;
					else
						break;
				} else {
					curdepth += 1;
					name = NULL;
				}
#if TRACE
fprintf(stderr, "\t - eos %s @ %s .%u -> %s .%u dom=%i\n", __FUNCTION__,
	chex(c),
	cd->depth,
	chex(get_saved_parents(revs, c)->item),
	curdepth, cd->tag_domain);
#endif
				c = get_saved_parents(revs, c)->item;
			} else {
#if TRACE
fprintf(stderr, "\t - END %s:%i @ %s depth %i -> %i\n", __FUNCTION__, __LINE__,
	find_unique_abbrev(&c->object.oid, 7),
	cd->depth, curdepth);
#endif
				name = first_tag(c, tag_domain);
			}
		} else if (*cd->named_parent) {
			name = first_tag(*cd->named_parent, tag_domain);

			struct describe_data *name_data =
				describe_peek(slab, *cd->named_parent);
#if TRACE
fprintf(stderr, "\t - seg %s @ %s .%u -> %s .%u -> %u (name = %s)\n", __FUNCTION__,
	chex(c),
	cd->depth,
	chex(*cd->named_parent),
	name_data->depth, curdepth + name_data->depth - cd->depth, name ? name : "NULL");
#endif
			/* FIXME: fails in libgit2 git show 3a4e08a78
			 * FIXME: fails in git show 2019256717 (83 vs 84)
			 */
			assert(name_data->depth >= cd->depth);
			//assert(!name_data->depth);
			curdepth += name_data->depth - cd->depth;
			c = *cd->named_parent;

/*			// assert(curdepth < 1000000);
			if (*name_data->named_parent) {
				static int seen = 0;
				assert(c != *name_data->named_parent);
				c = *name_data->named_parent;
				name = first_tag(c, tag_domain);
				if (!name) {
					c = c->parents->item;
					curdepth++;
				}
				// assert(name);
				seen++;
				assert(seen < 3);
				//break;
			} else
				return NULL;
*/
		} else
			return NULL;
	} while (c && !name);
	assert(curdepth < 1000000);
	*depth = curdepth;
	return name;
}

const char * describe_commit(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *commit,
	int abbrev)
{
	static int bufno;
	static char buffer[4][128];
	char *buf = buffer[bufno];
	bufno = (bufno + 1) % ARRAY_SIZE(buffer);

	unsigned depth = 0;
	const char *tag;
//	fprintf(stderr, "___ describing %s\n", chex(commit));
	if (!!(tag = describe_named_parent(revs, slab, commit, DECORATION_REF_TAG, &depth))) {
		tag = prettify_refname(tag);
		if (!depth)
			snprintf(buf, sizeof(buffer[0]), "%s", tag);
		else {
			const char *hash = repo_find_unique_abbrev(the_repository, &commit->object.oid, abbrev);
			snprintf(buf, sizeof(buffer[0]), "%s-%u-g%s", tag,
				depth, hash);
		}
	} else {
#ifdef TRACE_COMMITS
		snprintf(buf, sizeof(buffer[0]), "%.7s-idx=%u", oid_to_hex(&commit->object.oid), commit->index);
#else
		return repo_find_unique_abbrev(the_repository, &commit->object.oid, abbrev);
#endif
	}
	return buf;
}

const char * describe_commit_no_fallback(
	struct rev_info *revs,
	struct describe *slab,
	const struct commit *commit,
	int abbrev)
{
	static int bufno;
	static char buffer[4][128];
	char *buf = buffer[bufno];
	bufno = (bufno + 1) % ARRAY_SIZE(buffer);

	unsigned depth = 0;
	const char *tag;
	if (slab && !!(tag = describe_named_parent(revs, slab, commit, DECORATION_REF_TAG, &depth))) {
		tag = prettify_refname(tag);
		if (!depth)
			snprintf(buf, sizeof(buffer[0]), "%s", tag);
		else {
			const char *hash = repo_find_unique_abbrev(the_repository, &commit->object.oid, abbrev);
			snprintf(buf, sizeof(buffer[0]), "%s-%u-g%s", tag,
				depth, hash);
		}
	} else
		return NULL;
	return buf;
}

void describe_get_internal(
	struct strbuf *sb,
	struct rev_info *rev,
	struct describe *slab,
	const struct commit *commit,
	int abbrev)
{
	unsigned depth = 0;
	const char *tag = describe_named_parent(rev, slab, commit, DECORATION_REF_TAG, &depth);
	if (tag) {
		tag = prettify_refname(tag);
		if (!depth)
			strbuf_addf(sb, "%s", tag);
		else {
			strbuf_addf(sb, "%s-%u-g", tag,
				depth);
			strbuf_add_unique_abbrev(sb, &commit->object.oid,
				abbrev);
		}
	} else {
		strbuf_add_unique_abbrev(sb, &commit->object.oid,
			abbrev);
	}
}

void init_describe_slab(struct describe *slab)
{
		init_describe(slab);
}

static void free_describe_data(struct describe_data *d)
{
	if (d->depth == REVISION_DESCRIBE_DEPTH_INIT)
		free(d->named_parent);
}

void free_describe_slab(struct describe *slab)
{
	if (slab)
		deep_clear_describe(slab, free_describe_data);
}


