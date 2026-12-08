/*
 *	bufread.h: buffered reading of files
 *
 *	libcmini's fgetc() and fgets() make one GEMDOS Fread() call per
 *	character; these functions read through a 4 KB buffer.
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC/LICENSE.TXT for details.
 */
#ifndef BUFREAD_H
#define BUFREAD_H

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

#endif
