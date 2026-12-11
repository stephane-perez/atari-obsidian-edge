/*
 *	cfport.c: C versions of compmem.S and edgeasm.S, for the ColdFire build
 *
 *	The ColdFire (FireBee: MCF5475) lacks many 68000 instructions that the
 *	assembler versions use (dbra, cmpm, byte and word arithmetic on data
 *	registers...).  These functions do the same work in C.
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC/LICENSE.TXT for details.
 */

#include <osbind.h>

long compare_memory(const void *s,const void *t,long n);
void fast_copy(void *to,void *from,long size);
void cold_boot(void);

/*
 *	compare n bytes, as unsigned bytes: < 0, 0 or > 0 like memcmp()
 *	(compmem.S returns -1, 0 or 1)
 */
long compare_memory(const void *s,const void *t,long n)
{
const unsigned char *a = s, *b = t;

	for ( ; n > 0; n--, a++, b++)
		if (*a != *b)
			return (*a > *b) ? 1L : -1L;

	return 0L;
}

/*
 *	copy 'size' bytes (the areas do not overlap); the ColdFire accepts
 *	unaligned longword accesses
 */
void fast_copy(void *to,void *from,long size)
{
unsigned char *d = to;
const unsigned char *s = from;

	for ( ; size >= 4; size -= 4, d += 4, s += 4)
		*(unsigned long *)d = *(const unsigned long *)s;
	for ( ; size > 0; size--)
		*d++ = *s++;
}

/*
 *	cold boot: as edgeasm.S, clear memvalid and resvalid, then jump to the
 *	start of the operating system (_sysbase)
 */
void cold_boot(void)
{
void (*reset)(void);

	Super(0L);
	*(volatile long *)0x420L = 0L;		/* memvalid */
	*(volatile long *)0x426L = 0L;		/* resvalid */
	reset = *(void (**)(void))0x4f2L;		/* _sysbase */
	reset();
}
