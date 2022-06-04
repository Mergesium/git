#ifndef BUFFERED_OUT_H
#define BUFFERED_OUT_H

#include "strbuf.h"

struct buffered_out {
	/* console output related options */
	struct strbuf obuf;     /* output buffer; if buffer_output == 2, caller
				 * must handle and call strbuf_release */
	#define DEFAULT_MERGE_VERBOSITY 2
	int verbosity : 4;

	#define DEFAULT_MERGE_OUTPUT_BUFFERING 1
	unsigned buffer_output : 2; /* 1: output at end, 2: keep buffered */

};
__attribute__((format (printf, 2, 3)))
int bo_err(struct buffered_out *oc, const char *err, ...);

void bo_flush_output(struct buffered_out *opt);

int bo_show(struct buffered_out *opt, int v);

__attribute__((format (printf, 3, 4)))
void bo_output(struct buffered_out *oc, int v, const char *fmt, ...);


#endif

