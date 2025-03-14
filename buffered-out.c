
#include "git-compat-util.h"
#include "strbuf.h"
#include "buffered-out.h"

__attribute__((format (printf, 2, 3)))
int bo_err(struct buffered_out *bo, const char *err, ...)
{
	va_list params;
	struct strbuf sb = STRBUF_INIT;

	strbuf_addstr(&sb, "error: ");
	va_start(params, err);
	strbuf_vaddf(&sb, err, params);
	va_end(params);

	error("%s", sb.buf);
	strbuf_release(&sb);

	return -1;
}

void bo_flush_output(struct buffered_out *bo)
{
	if (bo->buffer_output < 2 && bo->obuf.len) {
		fputs(bo->obuf.buf, stdout);
		strbuf_reset(&bo->obuf);
	}
}

int bo_show(struct buffered_out *bo, int v)
{
	return (bo->verbosity >= v) ||
		bo->verbosity >= 5;
}

__attribute__((format (printf, 3, 4)))
void bo_output(struct buffered_out *bo, int v, const char *fmt, ...)
{
	va_list ap;

	if (!bo_show(bo, v))
		return;

	va_start(ap, fmt);
	strbuf_vaddf(&bo->obuf, fmt, ap);
	va_end(ap);

	strbuf_addch(&bo->obuf, '\n');
	if (!bo->buffer_output)
		bo_flush_output(bo);
}

