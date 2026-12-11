/*
 *	bufread.h: buffered reading and writing of files
 *
 *	libcmini's fgetc() and fgets() make one GEMDOS Fread() call per
 *	character, and fprintf() one Fwrite() call per character; these
 *	functions read and write through a 4 KB buffer.
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC/LICENSE.TXT for details.
 */
#ifndef BUFREAD_H
#define BUFREAD_H

#include <stdarg.h>

#define BUFREAD_SIZE	4096

typedef struct {
	short handle;
	short eof;				/* set when a read found the end of the file */
	long base;				/* file offset of buf[0] */
	long len;				/* bytes in buf */
	long pos;				/* next byte in buf */
	char buf[BUFREAD_SIZE];
} BFILE;

BFILE *bopen(const char *name);			/* read only; NULL if it fails */
void bclose(BFILE *f);
int bgetc(BFILE *f);					/* next byte (0-255), or -1 at the end */
int bpeek(BFILE *f);					/* the same, without moving on */
char *bgets(char *s,int n,BFILE *f);	/* as fgets() */
int bgetw(BFILE *f);					/* big-endian word, as fgetw() */
long bgetl(BFILE *f);					/* big-endian long, as fgetl() */
long btell(BFILE *f);
int bseek(BFILE *f,long offset);		/* from the start; 0 or -1 */

/*
 *	writing; text files get CR LF line ends (as libcmini's text mode)
 */
typedef struct {
	short handle;
	short text;				/* add a CR before each LF */
	short error;			/* a write failed */
	char last;				/* last character written */
	long len;				/* bytes in buf */
	char buf[BUFREAD_SIZE];
} BWFILE;

BWFILE *bwcreate(const char *name,int text);	/* new (or emptied) file */
BWFILE *bwappend(const char *name,int text);	/* at the end; created if missing */
int bwclose(BWFILE *f);					/* flushes; 0 or -1 if a write failed */
int bwflush(BWFILE *f);					/* 0 or -1 */
int bwputc(int c,BWFILE *f);			/* c, or -1 */
int bwputs(const char *s,BWFILE *f);	/* 0 or -1 */
int bwputw(int w,BWFILE *f);			/* big-endian word, as fputw() */
long bwputl(long l,BWFILE *f);			/* big-endian long, as fputl() */
int bwprintf(BWFILE *f,const char *fmt,...);
int bwvprintf(BWFILE *f,const char *fmt,va_list args);

#endif
