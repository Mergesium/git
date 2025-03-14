[![Build status](https://github.com/Mergesium/git/workflows/CI/badge.svg)](https://github.com/Mergesium/git/actions?query=branch%3Amaster+event%3Apush)

# The Mergesium Git

This project is a fork of git, where customizations used at Mergesium
are maintained. You may or may not find them useful. They are improvements
I cannot live without.

The usual git documentation mostly applies, and is found in the usual places.
The description below highlights *only* the Mergesium improvements.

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
