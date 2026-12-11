/*
 *	bufread.c: buffered reading and writing of files (see include/bufread.h)
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC/LICENSE.TXT for details.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

/*
 *	writing
 */
static BWFILE *bwnew(long h,int text)
{
	BWFILE *f;

	if (h < 0)
		return NULL;
	if ((f = malloc(sizeof(BWFILE))) == NULL) {
		Fclose((short)h);
		return NULL;
	}
	f->handle = (short)h;
	f->text = text;
	f->error = 0;
	f->last = 0;
	f->len = 0L;
	return f;
}

BWFILE *bwcreate(const char *name,int text)
{
	return bwnew(Fcreate(name,0),text);
}

BWFILE *bwappend(const char *name,int text)
{
	long h;

	if ((h = Fopen(name,1)) < 0)
		return bwcreate(name,text);
	Fseek(0L,(short)h,2);
	return bwnew(h,text);
}

int bwflush(BWFILE *f)
{
	if (f->len > 0) {
		if (Fwrite(f->handle,f->len,f->buf) != f->len)
			f->error = 1;
		f->len = 0L;
	}
	return f->error ? -1 : 0;
}

int bwclose(BWFILE *f)
{
	int rc;

	if (!f)
		return -1;
	rc = bwflush(f);
	Fclose(f->handle);
	free(f);
	return rc;
}

static void bwbyte(int c,BWFILE *f)
{
	if (f->len >= BUFREAD_SIZE)
		bwflush(f);
	f->buf[f->len++] = (char)c;
	f->last = (char)c;
}

int bwputc(int c,BWFILE *f)
{
	if (f->text && c == '\n' && f->last != '\r')
		bwbyte('\r',f);
	bwbyte(c,f);
	return f->error ? -1 : (c & 0xff);
}

int bwputs(const char *s,BWFILE *f)
{
	while (*s)
		bwputc((unsigned char)*s++,f);
	return f->error ? -1 : 0;
}

int bwputw(int w,BWFILE *f)
{
	bwbyte((w >> 8) & 0xff,f);
	bwbyte(w & 0xff,f);
	return f->error ? -1 : w;
}

long bwputl(long l,BWFILE *f)
{
	bwputw((int)(l >> 16),f);
	bwputw((int)l,f);
	return f->error ? -1L : l;
}

int bwvprintf(BWFILE *f,const char *fmt,va_list args)
{
	char line[512];
	int n;

	n = vsnprintf(line,sizeof(line),fmt,args);
	if (bwputs(line,f) < 0)
		return -1;
	return n;
}

int bwprintf(BWFILE *f,const char *fmt,...)
{
	va_list args;
	int n;

	va_start(args,fmt);
	n = bwvprintf(f,fmt,args);
	va_end(args);
	return n;
}
