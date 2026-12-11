/*
 *	version.h: version-related stuff for Edge
 *
 *
 *	Copyright (C) 2002-2017 Roger Burrows
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC\LICENSE.TXT for details.
 *
 *	Modified for Obsidian Edge (November 2026): version of the fork (0.1.0), BETA/expiry removed
 *
 *	Modified for Obsidian Edge (November 2026): version 0.1.0
 *
 *	Modified for Obsidian Edge (December 2026): version read from the VERSION file
 *
 *	Modified for Obsidian Edge (November 2026): CPU_TAG
 */

/* the version of the fork: the Makefile passes the contents of VERSION */
#ifndef PROGRAM_VERSION
#error "PROGRAM_VERSION not defined: build with the Makefile (-DPROGRAM_VERSION)"
#endif

/* the processor of the build (Makefile, CPU=...): "" for the 68000 one */
#ifndef CPU_TAG
#define CPU_TAG			""
#endif
