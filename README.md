[![Build status](https://github.com/Mergesium/git/workflows/CI/badge.svg)](https://github.com/Mergesium/git/actions?query=branch%3Amaster+event%3Apush)

# The Mergesium Git

This project is a fork of git, where customizations used at Mergesium
are maintained. You may or may not find them useful. They are improvements
I cannot live without.

The usual git documentation mostly applies, and is found in the usual places.
The description below highlights *only* the Mergesium improvements.

## Unmerged stash

Stashing incomplete merges (with unresolved conflicts) is possible,
and, if given a refererence, the stash can be pushed to a remote repo
just as any regular commit.

Popping an incomplete merge puts the index and worktree in the same state
as when they were stashed.

Other than the obvious benefit that big, hairy merges can be stashed and
continued later, the other benefit is that a conflicting state can be shared
with team members, and their assistance requested. Often the expert who
understands the conflict best is not the person attempting the merge.
The ability to request the expert's help can be priceless in such cases.

This feature requires `index-v5`

Maintained in the [`stash-v5`](./tree/stash-v5) branch.

## Index version 5

A new index format is designed which is able to store conflicting merges
as tree objects. This is useful for stashing incomplete merges.

This format stores up to 64 slots (compared with 3 slots for head, ours,
theirs in other index formats). Slot 63 is the conflicted state, whereas
previous index versions did not store a conflicted state in the index,
but on the filesystem. Slots 3-62 are used for "theirs" in octopus merges
with up to 59 inputs.

The index objects are encoded into the tree object using the field usually
used to encode object type (regular file, executable, symlink, tree or
submodule). The object type now also encodes an index slot number for
index object, allowing a v5 index to be restored exactly from a tree
object, whether it contains conflicts or not.

Maintained in the [`index-v5`](./tree/index-v5) branch.

## Refactored merge plumbing

While not technically a feature, the merge command has been refactored to allow
additional merge strategies to be implemented.

Previously, the ort and recursive merge strategies shared much of the logic,
eg, the merge-base finding algorithm. Much merge strategy logic was implemented
in builtin/merge.c rather than merge-recursive.c or merge-ort.c - this assumed
that all strategies would be closely coupled derivatives of these two
identical-twin strategies.

The refactored merge.c sources allow new merge strategies that don't share logic
with either ort or recursive, like some experimental strategies we're working with
at Mergesium.

Additionally, the "Linked History" and "Merge graph" features introduced above
can be implemented generically without being tied to any particular strategy.

Maintained in the [`refactor-merge`](./tree/refactor-merge) branch.

## Nitpicks

Various annoyances with upstream git, like "git log --graph" defaulting to
--no-first-parent, when --first-parent would be more logical, or the convention
in xdiff that a null_oid means "empty file", having strbuf_addstr call strlen even
when the added string is a literal constant (ie, known length at compile time)

These are tweaks that are not necessarily bug fixes, nor "features", but
quality-of-life improvements we value at Mergesium.

The other features depend on the nitpicks being implemented.

Maintained in the [`nitpicks`](./tree/nitpicks) branch.
