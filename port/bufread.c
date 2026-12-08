/*
 *	bufread.c: buffered reading of files (see include/bufread.h)
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC/LICENSE.TXT for details.
 */
#include <stdlib.h>
#include <mint/osbind.h>
#include "include/bufread.h"

BFILE *bopen(const char *name)
{
	BFILE *f;
	long h;

	if ((f = malloc(sizeof(BFILE))) == NULL)
		return NULL;
	if ((h = Fopen(name,0)) < 0) {
		free(f);
		return NULL;
	}
	f->handle = (short)h;
	f->eof = 0;
	f->base = f->len = f->pos = 0L;
	return f;
}

void bclose(BFILE *f)
{
	if (f) {
		Fclose(f->handle);
		free(f);
	}
}

/*
 *	the GEMDOS file position is always base+len
 */
int bpeek(BFILE *f)
{
	long n;

	if (f->pos >= f->len) {
		n = Fread(f->handle,(long)BUFREAD_SIZE,f->buf);
		if (n <= 0) {
			f->eof = 1;
			return -1;
		}
		f->base += f->len;
		f->len = n;
		f->pos = 0L;
	}
	return (unsigned char)f->buf[f->pos];
}

int bgetc(BFILE *f)
{
	int c;

	if ((c = bpeek(f)) >= 0)
		f->pos++;
	return c;
}

char *bgets(char *s,int n,BFILE *f)
{
	char *p = s;
	int c = 0;

	while (--n > 0 && (c = bgetc(f)) >= 0) {
		*p++ = c;
		if (c == '\n')
			break;
	}
	if (p == s)
		return NULL;
	*p = '\0';
	return s;
}

int bgetw(BFILE *f)
{
	int hi, lo;

	if ((hi = bgetc(f)) < 0 || (lo = bgetc(f)) < 0)
		return -1;
	return (hi << 8) | lo;
}

long bgetl(BFILE *f)
{
	int hi, lo;

	if ((hi = bgetw(f)) < 0 || (lo = bgetw(f)) < 0)
		return -1L;
	return ((long)hi << 16) | lo;
}

long btell(BFILE *f)
{
	return f->base + f->pos;
}

int bseek(BFILE *f,long offset)
{
	f->eof = 0;
	if (offset >= f->base && offset <= f->base + f->len) {
		f->pos = offset - f->base;		/* already in the buffer */
		return 0;
	}
	if (Fseek(offset,f->handle,0) != offset)
		return -1;
	f->base = offset;
	f->len = f->pos = 0L;
	return 0;
}
