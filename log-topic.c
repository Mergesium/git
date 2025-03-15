// #include "alloc.h"
#include "cache.h"
#include "commit-reach.h"
#include "config.h"
#include "diff.h"
#include "object-store.h"
#include "repository.h"
#include "tmp-objdir.h"
#include "commit.h"
#include "commit-reach.h"
#include "tag.h"
#include "graph.h"
#include "log-tree.h"
#include "merge-ort.h"
#include "merge.h"
#include "reflog-walk.h"
#include "refs.h"
#include "repository.h"
#include "string-list.h"
#include "color.h"
#include "gpg-interface.h"
#include "sequencer.h"
#include "line-log.h"
#include "help.h"
#include "range-diff.h"
#include "strmap.h"
#include "object.h"


int updates_topic(struct object_array_entry *e, void *_commit)
{
    assert(e->item->type == OBJ_COMMIT);
    struct commit *c = _commit;
    struct commit *topic_commit = (struct commit *)e->item;
    int r = oideq(&topic_commit->object.oid, &c->object.oid);
    fprintf(stderr, "%s %s %s => %i\n", __FUNCTION__, oid_to_hex(&topic_commit->object.oid), oid_to_hex(&c->object.oid), r);
    return r;
}
