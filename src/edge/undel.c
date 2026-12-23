/*
 *	undel.c: performs the file undelete function
 *
 *
 *	Copyright (C) 2002-2017 Roger Burrows
 *
 *	This file is distributed under the GPL, version 2 or at your
 *	option any later version.  See DOC\LICENSE.TXT for details.
 *
 *	Modified for Obsidian Edge (November 2026): GCC port: prototypes match the function definitions
 *
 *	Modified for Obsidian Edge (November 2026): demo version removed
 *
 *	Modified for Obsidian Edge (November 2026): GCC port: 16-bit comparisons
 *
 *	Modified for Obsidian Edge (November 2026): error code initialised when the mirror file cannot be read
 *
 *	Modified for Obsidian Edge (November 2026): FAT32 alert
 *
 *	Modified for Obsidian Edge (November 2026): compiler warnings fixed
 *
 *	Modified for Obsidian Edge (November 2026): VFAT long file names
 *
 *	Modified for Obsidian Edge (November 2026): all end-of-chain values
 *
 *	Modified for Obsidian Edge (December 2026): four-digit years; list lines in buffers of their own
 *
 *	Modified for Obsidian Edge (December 2026): deleted files of disks written
 *	Modified for Obsidian Edge (December 2026): undelete stays inside the FAT, mirror chains and files checked
 *	by VFAT systems are found
 *		of cluster numbers with the end-of-chain and bad-cluster marks
 */

/*
 *	version 2.10 (december/2002)		roger burrows
 *		a highly cleaned up and reorganised version of
 *		the DE v2.04 source; no new function
 *
 *	version 2.54 (august/2003)			roger burrows
 *		. add DEMO support
 *
 *	version 2.57 (january/2017)			roger burrows
 *		prepare for public release
 */
#include <stdio.h>
#include <stdlib.h>
#include <aes.h>
#include <ctype.h>
#include <dos.h>
#include <portab.h>
#include <string.h>
#include <vdi.h>

#include "edge.h"
#include "edgedefs.h"
#include "miscdef.h"
#include "proto.h"

#define MODULE_NUMBER	14		/* used by error() macro */

#define SIM		1
#define MIR		0

typedef struct {
	DIRENTRY *entry;
	short tot;
	short recover;
	short undel;
} DELENTRY;


extern char ascii[256];
extern STATUS status;
extern short dev, win1, workx, worky, workw, ychar;
extern short fullx, fully, fullw, fullh;
extern short rez, myhandle, edpos, edit_obj;
extern short dirlevel;
extern DIRLIST dirlist[MAX_DIR_DEPTH];
extern DIRENTRY direntry;
extern OPT opt;
extern MYBPB dpb;
extern FILEINFO finfo;
extern OBJECT *bottom, *menu, *text, *undel, *undname;


/*
 *	private variables
 */
MLOCAL MFDB screen = { NULL } ;		/* i.e. screen display memory */
MLOCAL int display_lines;			/* number of lines to display in window */
MLOCAL short tlines[MAX_DIR_DEPTH];
MLOCAL short topline;
MLOCAL short fdirlevel, foundl, nfound, nskip, cstart, pstart;
MLOCAL short lastsel, numentry;
MLOCAL short ubarrange, utype;
MLOCAL long findoff;
MLOCAL char ssearch[MAX_FILENAME];
MLOCAL char ulinebuf[ULINE15-ULINE0+1][MAX_DISPLAYSIZE];	/* text of the list lines */
MLOCAL char *curdirbuf;		/* ptr to buffer containing directory currently being examined */
MLOCAL char *endpoint;
MLOCAL DELENTRY *ddir;
MLOCAL TEDINFO *umask;
MLOCAL char *fat12;					/* FATs */
MLOCAL unsigned short *fat16;
MLOCAL unsigned short *mirrorfat;


/*
 *	function prototypes
 */
PRIVATE void calc_prob(DIRENTRY *entry,short *total,short *recover);
PRIVATE void cleanup_old_directory(void);
PRIVATE int dirok(void);
PRIVATE int garbage(DIRENTRY *dir);
PRIVATE int get_uinfo(DIRENTRY *dir);
PRIVATE void load_finfo_to_string(char *temp,DELENTRY *de);
PRIVATE unsigned short *load_mirror(void);
PRIVATE void udesel_all(void);
PRIVATE void udo_child(DIRENTRY *f);
PRIVATE short ufind(char *path,short sclus);
PRIVATE int uload_dir(unsigned short sclus);
PRIVATE int dir_chain_len(short sclus);
PRIVATE void uload_root_after_error(void);
PRIVATE int undelete_one_file(DIRENTRY *entry);
PRIVATE int mirror_chain_ok(short start,int nclus);
PRIVATE void update_barmask(char *str);
PRIVATE void uw_fat(void);
PRIVATE int wildc(char *s,char *p);


/*
 *	fixup undelete form/objects - must be called prior to any other function
 */
PUBLIC void init_ud_form()
{
short dummy, window_height, udrop_offset, udrop_bottom;
int adjust, j;
TEDINFO *temp;

	temp = (TEDINFO *) undel[USMASK].ob_spec;
	strcpy(temp->te_ptext,"");
	ubarrange = undel[UBARBACK].ob_height - undel[UBARTOP].ob_height;
	for (j = ULINE0; j <= ULINE15; j++) {
		ulinebuf[j-ULINE0][0] = '\0';
		undel[j].ob_spec = ulinebuf[j-ULINE0];	/* see load_ulines() */
	}
	ddir = NULL;

	/*
	 *	calculate number of lines that we can display,
	 *	and adjust objects appropriately
	 */
	display_lines = ULINE15 - ULINE0 + 1;						/* default */
	wind_calc(WC_WORK,PARTS,fullx,fully,fullw,fullh,&dummy,&dummy,&dummy,&window_height);	/* height of window work area */
	window_height -= bottom[ROOT].ob_height + ychar;			/* allow for bottom + margin */
	objc_offset(undel,UDROP,&dummy,&udrop_offset);
	udrop_bottom = udrop_offset + undel[UDROP].ob_height;		/* bottom of default display area */
	if (udrop_bottom > window_height) {							/* if it overlaps, */
		adjust = (udrop_bottom-window_height+ychar-1) / ychar;	/* calc adjustment in lines */
		display_lines -= adjust;
		adjust *= ychar;										/* adjustment in pixels */
		undel[UDOWN].ob_y -= adjust;
		undel[UBARBACK].ob_height -= adjust;
		undel[UDROP].ob_height -= adjust;
		undel[UNDELBCK].ob_height -= adjust;
	}

	if ((undel[UDOWN].ob_flags & FL3DMASK) && (ychar == 8)) {	/* picayune Falcon adjustment */
		undel[USTR5].ob_y -= 2;
		undel[USTR6].ob_y -= 2;
	}

#if 0
	if (fullh > 400) {			/* e.g. TT medium, TT high */			//MAGNUM
		display_lines = 16;												//MAGNUM
	} else if (fullh > 240) {	/* e.g. ST high */						//MAGNUM
		display_lines = 12;												//MAGNUM
		undel[UDOWN].ob_y -= 64;										//MAGNUM	probably 4*charh
		undel[UBARBACK].ob_height -= 64;								//MAGNUM
		undel[UDROP].ob_height -= 64;									//MAGNUM
		undel[UNDELBCK].ob_height -= 64;								//MAGNUM
	} else if (fullh > 200) {	/* e.g. Falcon */						//MAGNUM
		display_lines = 16;												//MAGNUM
		if (undel[UDOWN].ob_flags & FL3DMASK) {
			form_alert(1,"[1][Adjusting USTR5/6 ][ OK ]");
			undel[USTR5].ob_y -= 2;
			undel[USTR6].ob_y -= 2;
		}
	} else {					/* e.g ST medium */
		display_lines = 11;												//MAGNUM
		undel[UDOWN].ob_y -= 40;										//MAGNUM	probably 5*charh
		undel[UBARBACK].ob_height -= 40;								//MAGNUM
		undel[UDROP].ob_height -= 40;									//MAGNUM
		undel[UNDELBCK].ob_height -= 40;								//MAGNUM
	}
#endif

	for (j = ULINE0+display_lines; j <= ULINE15; j++)
		undel[j].ob_flags |= HIDETREE;
}

/*
 *	initialise undelete processing
 */
PUBLIC int init_undel()
{
	change_mode(UNDELETE);

	umask = (TEDINFO *)undel[USMASK].ob_spec;
	strcpy(umask->te_ptext,"*      *");
	ssearch[0] = DELETION_MARK;
	strcpy(&ssearch[1],umask->te_ptext);
	update_barmask("*.* ");
	undel[FINDNEXT].ob_state |= DISABLED;	/* reset find/findnext when switching drives */
	memset(tlines,0x00,MAX_DIR_DEPTH*sizeof(short));

	if (init_uroot(dev,0) < 0) {
		cleanup_undelete();			/* ensure no memory leak */
		if (edit_obj) {
			objc_edit(undel,edit_obj,0,&edpos,EDEND);
			edit_obj = 0;
		}
		return -1;
	}
	objc_draw(undel,0,MAX_DEPTH,workx,worky,workw,undel->ob_height);

	return 0;
}

/*
 *	the following routine is called:
 *		. whenever we switch away from UNDELETE
 *		. at termination
 *	and whenever we call init_uroot()
 */
PUBLIC void cleanup_undelete()
{
	cleanup_old_directory();
	if (fat16) {
		free(fat16);
		fat16 = NULL;
	}
	if (fat12) {
		free(fat12);
		fat12 = NULL;
	}
	if (mirrorfat) {
		free(mirrorfat);
		mirrorfat = NULL;
	}
}

/*
 *	the following routine is called whenever we load a new directory (uload_dir())
 *	(and also when we switch away from UNDELETE)
 */
PRIVATE void cleanup_old_directory()
{
	if (ddir) {
		free(ddir);
		ddir = NULL;
	}
	if (curdirbuf) {
		free(curdirbuf);
		curdirbuf = NULL;
	}
}

/*
 *	determine recoverability of file
 */
PRIVATE void calc_prob(DIRENTRY *entry,short *total,short *recover)
{
int i, nclus, notused = 0;
short st;
unsigned short *f;

	get_uinfo(entry);
	nclus = (finfo.size+dpb.bpc-1) >> dpb.cluster_shift;

	if (finfo.size == 0L) {
		*total = 1;
		*recover = 1;
		return;
	}
	if (finfo.size < 0L) {
		*total = 1;
		*recover = 0;
		return;
	}

	switch(utype) {
	case MIR:
		notused = 0;
		if (mirror_chain_ok(finfo.start,nclus)) {	/* same rule as undelete_one_file() */
			for (st = finfo.start; st != (short)dpb.bitmask; st = mirrorfat[st])
				if (fat16[st] == 0)
					notused++;
			break;
		}
		/* otherwise drop thru': file not recoverable from mirror */
		FALLTHROUGH;
	case SIM:
		notused = 0;
		if (valid_cluster(finfo.start)) {			/* never look beyond the last cluster */
			for (i = 0, f = fat16+finfo.start; (i < nclus) && (finfo.start+i < dpb.maxc); i++) {
				if (*f++ == 0)
					notused++;
			}
		}
	}

	*total = nclus;
	*recover = notused;
}

/*
 *	populate form with directory entries
 */
PUBLIC void load_ulines(short start)
{
short j, idx;
int notshown;
char str[MAX_DISPLAYSIZE];

	if (start >= 0)			/* -1 means don't change topline */
		topline = start;

	for (j = 0; j < display_lines; j++) {
		/*
		 *	the lines get buffers of their own: the strings of the resource
		 *	file are only as long as the text they had (53 or 54 bytes), and
		 *	a longer line overwrote the next string
		 */
		if (undel[ULINE0+j].ob_spec != ulinebuf[j]) {
			ulinebuf[j][0] = '\0';
			undel[ULINE0+j].ob_spec = ulinebuf[j];
		}
		idx = topline + j;
		if (idx < numentry) {
			get_uinfo(ddir[idx].entry);
			load_finfo_to_string(str,&ddir[idx]);
			str[MAX_DISPLAYSIZE-1] = '\0';
			strcpy(undel[ULINE0+j].ob_spec,str);
			if (ddir[idx].undel)
				undel[ULINE0+j].ob_state |= SELECTED;
			else undel[ULINE0+j].ob_state &= ~SELECTED;
		} else strcpy(undel[ULINE0+j].ob_spec,"");
	}

	notshown = numentry - display_lines;
	if (notshown > 0) {
		j = (numentry / display_lines) + 1;
		undel[UBARTOP].ob_height = undel[UBARBACK].ob_height / j;
		ubarrange = undel[UBARBACK].ob_height - undel[UBARTOP].ob_height;
		undel[UBARTOP].ob_y = topline * ubarrange / notshown;
	} else {
		ubarrange = 0;
		undel[UBARTOP].ob_height = undel[UBARBACK].ob_height;
		undel[UBARTOP].ob_y = 0;
	}
}

/*
 *	convert information from 'finfo' structure to display format
 */
PRIVATE void load_finfo_to_string(char *temp,DELENTRY *de)
{
char nm[NODE_LENGTH+1];
char ext[EXT_LENGTH+1];
char *p, *d;
char dt_str[20], recstr[20];

	strcpy(ext,"   ");
	d = nm;
	p = finfo.name;
	while (*p != '\0') {
		if (*p == '.') {
			*d = '\0';
			d = ext;
			p++;
		} else *d++ = *p++;
	}
	*d = '\0';

	decode_date_time(dt_str,finfo.date,finfo.time,opt.datemode);
	for (p = dt_str+strlen(dt_str); (p > dt_str) && (p[-1] == ' '); )
		*--p = '\0';					/* no trailing blanks: the line is long enough */

	/*
	 *	four-digit years: the size takes 9 columns instead of 10 (a file of
	 *	1 GB or more takes one more), so that the line still fits in the
	 *	54 columns of the list with a 24-hour time
	 */
	if (finfo.attr & FA_SUBDIR) {
		sprintf(temp,"%c %-8s.%3s           %s",
				FOLDER_INDICATOR,nm,ext,dt_str);
	} else {
		if (de->recover == 0)
			sprintf(recstr,"%-6.6s",(char *)text[MISC_NO].ob_spec);
		else if (de->tot == de->recover)
			sprintf(recstr,"%-6.6s",(char *)text[MISC_YES].ob_spec);
		else sprintf(recstr,"%5d/%-5d",de->recover,de->tot);
		sprintf(temp,"  %-8s.%3s %9ld %s %s",
				nm,ext,finfo.size,dt_str,recstr);
	}
}

/*
 *	populate 'finfo' from directory entry
 */
PRIVATE int get_uinfo(DIRENTRY *dir)
{
	if (!dir)
		return 0;

	if (!get_name(dir,finfo.name))
		return 0;

	finfo.attr = dir->attr;
	finfo.time = get_word((char *)&dir->time);
	finfo.date = get_word((char *)&dir->date);
	finfo.start = get_word((char *)&dir->start);
	finfo.size = get_long((char *)&dir->size);

	return 1;
}

/*
 *	set search mask in window heading bar
 */
PRIVATE void update_barmask(char *str)
{
short xoff, yoff, len;
TEDINFO *barmask;

	barmask = (TEDINFO *)undel[UBARMASK].ob_spec;
	objc_offset(undel,UTOP,&xoff,&yoff);
	len = strlen(str);
	undel[UBARMASK].ob_x = (undel[UTOP].ob_width - len * 8 - 16) / 2;	//MAGNUM
	sprintf(barmask->te_ptext," %c%s",DELETION_MARK,str);
}

/*
 *	scroll undelete display upwards by 1 line
 */
PUBLIC void udo_up1()
{
short xoff, yoff;
GRECT rect1, rect2;

	if (topline == 0)
		return;

	topline--;
	load_ulines(-1);

	objc_offset(undel,ULINE0,&xoff,&yoff);
	rect1.g_x = xoff;
	rect1.g_y = yoff;
	rect1.g_w = undel[ULINE0].ob_width;
	rect1.g_h = undel[ULINE0].ob_height * (display_lines - 1);

	objc_offset(undel,ULINE1,&xoff,&yoff);
	rect2.g_x = xoff;
	rect2.g_y = yoff;
	rect2.g_w = undel[ULINE1].ob_width;
	rect2.g_h = undel[ULINE1].ob_height * (display_lines - 1);

	blit(&rect1,&rect2);
	redraw_object(undel,ULINE0);
	redraw_xobject(undel,UBARBACK);
}

/*
 *	scroll undelete display downwards by 1 line
 */
PUBLIC void udo_down1()
{
short xoff, yoff;
GRECT rect1, rect2;

	if (topline >= (numentry - display_lines))
		return;

	topline++;
	load_ulines(-1);
	objc_offset(undel,ULINE1,&xoff,&yoff);
	rect1.g_x = xoff;
	rect1.g_y = yoff;
	rect1.g_w = undel[ULINE1].ob_width;
	rect1.g_h = undel[ULINE1].ob_height * (display_lines - 1);

	objc_offset(undel,ULINE0,&xoff,&yoff);
	rect2.g_x = xoff;
	rect2.g_y = yoff;
	rect2.g_w = undel[ULINE0].ob_width;
	rect2.g_h = undel[ULINE0].ob_height * (display_lines - 1);

	blit(&rect1,&rect2);
	redraw_object(undel,ULINE0+display_lines-1);
	redraw_xobject(undel,UBARBACK);
}

/*
 *	scroll undelete display upwards by 1 page
 */
PUBLIC void udo_up_page()
{
int i;

	if (topline == 0)
		return;

	topline = max(0,topline-display_lines+1);
	load_ulines(-1);

	redraw_xobject(undel,UBARBACK);
	for (i = 0; i < display_lines; i++)
		redraw_object(undel,ULINE0+i);
}

/*
 *	scroll undelete display downwards by 1 page
 */
PUBLIC void udo_down_page()
{
int i;

	if (topline >= (numentry - display_lines))
		return;

	topline = min(numentry-display_lines,topline+display_lines-1);
	load_ulines(-1);

	redraw_xobject(undel,UBARBACK);
	for (i = 0; i < display_lines; i++)
		redraw_object(undel,ULINE0+i);
}

/*
 *	scroll undelete display to specified position
 */
PUBLIC void udo_random_page(short pos)
{
int i;

	if (numentry <= display_lines)
		return;

	topline = (long) pos * (numentry - display_lines) / 1000L;
	load_ulines(-1L);

	redraw_xobject(undel,UBARBACK);
	for (i = 0; i < display_lines; i++)
		redraw_object(undel,ULINE0+i);
}

/*
 *	load directory (root or otherwise) into memory, then build a table
 *	of DELENTRYs representing deleted and not-deleted entries
 */
/*
 *	number of clusters of a folder's chain, -1 if the chain is damaged
 *	(free or invalid cluster, or a loop)
 */
PRIVATE int dir_chain_len(short sclus)
{
int ncl;
short st;

	if (!valid_cluster(sclus))
		return -1;
	for (ncl = 1, st = sclus; ncl <= dpb.cdata; ncl++) {
		st = fat16[st];
		if (st == (short)dpb.bitmask)
			return ncl;
		if (!valid_cluster(st))
			return -1;
	}

	return -1;
}

/*
 *	a folder could not be loaded: go back to the root
 */
PRIVATE void uload_root_after_error(void)
{
	uload_dir(0);
	dirlevel = 0;
	cstart = pstart = 0;
	*((char *) undel[UDIR].ob_spec+3) = '\0';
}

PRIVATE int uload_dir(unsigned short sclus)
{
char *curpoint, *startpoint;
short st, ncl, j;
long offset;

	cleanup_old_directory();

	numentry = 0;				/* precaution in case load fails ... */

	if (sclus == 0) {			/* i.e. root */
		if ((curdirbuf=malloc(dpb.rdb)) == NULL) {
			error(dpb.rdb,MEMALLOC,"");
			return -1;
		}
		if (log_read(dev,dpb.rds,1+2*dpb.spf,curdirbuf,DIR)) {
			free(curdirbuf);
			curdirbuf = NULL;
			return -1;
		}
		dirlevel = lastsel = topline = 0;
		startpoint = curdirbuf;
		endpoint = sort_root(curdirbuf,0);		/* don't remove deletions! */
	} else {					/* all other directories */
		if ((ncl=dir_chain_len(sclus)) < 0)
			return -1;
		if ((curdirbuf=calloc(ncl,dpb.bpc)) == NULL) {
			error(ncl*dpb.bpc,MEMALLOC,"");
			return -1;
		}
		offset = 0L;
		st = sclus;
		do {
			if (log_read(dev,dpb.spc,logsector(st),curdirbuf+offset,DIR)) {
				free(curdirbuf);
				curdirbuf = NULL;
				return -1;
			}
			st = fat16[st];
			offset += dpb.bpc;
		} while(st!=(short)dpb.bitmask);
		startpoint = curdirbuf + 2*sizeof(DIRENTRY);
		endpoint = sort_dir(curdirbuf,ncl,0);		/* don't remove deletions! */
	}

	for (curpoint = startpoint; curpoint < endpoint; curpoint += sizeof(DIRENTRY)) {
		if (is_lfn(curpoint))		/* long file name entry */
			continue;
		if (*curpoint == DELETION_MARK) {
			if (!garbage((DIRENTRY *)curpoint))
				numentry++;
		} else if (fattr(curpoint) & FA_SUBDIR)
			numentry++;
	}
	if (numentry == 0)
		return 0;

	if ((ddir=calloc(numentry,sizeof(DELENTRY))) == NULL) {
		error(sizeof(DELENTRY),MEMALLOC,"");
		free(curdirbuf);
		curdirbuf = NULL;
		return -1;
	}

	j = 0;
	for (curpoint = startpoint; curpoint < endpoint; curpoint += sizeof(DIRENTRY)) {
		if (is_lfn(curpoint))		/* long file name entry */
			continue;
		if (*curpoint == DELETION_MARK) {
			if (!garbage((DIRENTRY *)curpoint)) {
				ddir[j].entry = (DIRENTRY *)curpoint;
				calc_prob((DIRENTRY *)curpoint,&ddir[j].tot,&ddir[j].recover);
				j++;
			}
			continue;
		}
		if (fattr(curpoint) & FA_SUBDIR) {
			ddir[j].entry = (DIRENTRY *)curpoint;
			ddir[j++].tot = -1;
		}
	}

	return 0;
}

/*
 *	display parent of current directory
 */
PUBLIC void udo_parent()
{
short len;
char str[MAX_PATHNAME];
DIRENTRY *d;
char *lastslash;

	if (dirlevel == 0)
		return;				/* can't go higher than root */

	tlines[dirlevel] = 0;
	dirlevel--;
	if (dirlevel == 0) {
		uload_dir(0);				//rfb: need to test rc!!
		cstart = 0;
		*((char *) undel[UDIR].ob_spec+3) = '\0';
	} else {
		if (uload_dir(pstart) < 0) {
			uload_root_after_error();
		} else {
			cstart = pstart;
			d = (DIRENTRY *) (curdirbuf + sizeof(DIRENTRY));
			pstart = get_word((char *)&d->start);
			strcpy(str, undel[UDIR].ob_spec);
			len = strlen(str);
			if (str[len - 1] == '\\') {
				str[len - 1] = '\0';
			}
			lastslash = rindex(str, '\\');
			*(lastslash + 1) = '\0';
			strcpy(undel[UDIR].ob_spec, str);
		}
	}
	load_ulines(tlines[dirlevel]);
	udesel_all();
	redraw_object(undel,UDIR);
	redraw_xobject(undel,UBARBACK);
	redraw_object(undel,UDROP);
}

/*
 *	display child of current directory
 */
PRIVATE void udo_child(DIRENTRY *f)
{
char str[MAX_PATHNAME];
char sname[MAX_FILENAME];
short sstart;

	if (dirlevel+1 >= MAX_DIR_DEPTH)		/* tlines[] is full */
		return;
	get_uinfo(f);
	sstart = finfo.start;
	strcpy(sname,finfo.name);
	udesel_all();
	if (uload_dir(finfo.start) < 0) {
		if (dirlevel == 0)
			uload_dir(0);
		else uload_dir(cstart);
		load_ulines(-1);
		redraw_object(undel,UDIR);
		redraw_xobject(undel,UBARBACK);
		redraw_object(undel,UDROP);
		return;
	}
	tlines[dirlevel] = topline;
	load_ulines(0);
	dirlevel++;
	pstart = cstart;
	cstart = sstart;
	strcpy(str,undel[UDIR].ob_spec);
	strcat(str,sname);
	strcat(str,"\\");
	str[72] = '\0';						/* strncpy() alone left no terminator */
	strcpy(undel[UDIR].ob_spec,str);
	redraw_object(undel,UDIR);
	redraw_xobject(undel,UBARBACK);
	redraw_object(undel,UDROP);
}

/*************************************************************************/
PUBLIC void udo_line(short obj,short clicks,short shift)
{
short curentry, j, k;
DIRENTRY *f;

	curentry = topline + obj - ULINE0;
	if (curentry >= numentry)
		return;

	f = ddir[curentry].entry;
	if (f->attr & FA_SUBDIR) {
		if (f->name[0] != DELETION_MARK) {
			udo_child(f);
			return;
		}
	}

	if (ddir[curentry].recover) {
		if (shift) {
			undel[obj].ob_state |= SELECTED;
			redraw_object(undel,obj);
			ddir[curentry].undel = 1;
		} else {
			k = min(topline+display_lines,numentry);
			for (j = topline; j < k; j++) {
				if (ddir[j].undel) {
					undel[j - topline + ULINE0].ob_state &= ~SELECTED;
					redraw_object(undel, j - topline + ULINE0);
				}
			}
			for (j = 0; j < numentry; j++)
				ddir[j].undel = 0;
			undel[obj].ob_state |= SELECTED;
			redraw_object(undel,obj);
			ddir[curentry].undel = 1;
		}
	}
}

/*
 *	deselect all lines in the undelete window
 */
PRIVATE void udesel_all()
{
int j;

	for (j = 0; j < display_lines; j++)
		undel[ULINE0+j].ob_state &= ~SELECTED;

	lastsel = 0;
}

/*
 *	find deleted file
 *
 *	fnext==0	find first
 *	else		find next
 */
PUBLIC void udo_find(int fnext)
{
short clus, j;
char temp[MAX_FILENAME];
char temp2[MAX_FILENAME];
char path[4];
DIRENTRY *d;

	nfound = 0;
	temp[0] = DELETION_MARK;
	strcpy(&temp[1],umask->te_ptext);
	get_name((DIRENTRY *)temp,temp2);
	memset(&dirlist[0],0x00,MAX_DIR_DEPTH*sizeof(DIRLIST));
	if (fnext) {
		if (strcmp(ssearch,temp2) != 0)
			nskip = 0;
	} else nskip = 0;

	get_name((DIRENTRY *)temp,ssearch);
	sprintf(path,"%c:\\",'A'+dev);
	graf_mouse(BUSY_BEE,NULL);
	clus = ufind(path,0);
	graf_mouse(ARROW,NULL);
	if (clus >= 0) {
		if (nskip == 0) {
			undel[FINDNEXT].ob_state &= ~DISABLED;
			redraw_xobject(undel,FINDNEXT);
		}
		cstart = clus;			/* this works for the special 0 (root) case too! */
		if (uload_dir(clus) < 0) {
			uload_root_after_error();
			clus = 0;
		}
		if (clus > 0) {
			d = (DIRENTRY *) (curdirbuf + sizeof(DIRENTRY));
			pstart = get_word((char *)&d->start);
		}
		udesel_all();
		nskip++;
		d = (DIRENTRY *) (curdirbuf + findoff);
		for (j = 0; j < numentry; j++) {
			if (ddir[j].entry == d) {
				ddir[j].undel = 1;
				if (j < display_lines)
					load_ulines(0);
				else load_ulines(j-display_lines/2);	/* scroll by a half screen */
			}
		}
		dirlevel = foundl;
		redraw_object(undel,UDIR);
		redraw_xobject(undel,UBARBACK);
		redraw_object(undel,UDROP);
	} else {
		xform_alert(1,UD_NOMATCH_ALERT);
		undel[FINDNEXT].ob_state |= DISABLED;
		redraw_xobject(undel,FINDNEXT);
	}
}

/***********************************************************************/
PRIVATE short ufind(char *path,short sclus)
{
short st, ncl;
long offset;
char *curpoint, *endp;
char newpath[MAX_PATHNAME];
short ret = -1;

	if (sclus == 0) {				/* do root */
		fdirlevel = 0;
		if ((dirlist[0].dirbuf=malloc(dpb.rdb)) == NULL) {
			error(dpb.rdb,MEMALLOC,"");
			return -1;
		}
		if (log_read(dev,dpb.rds,1+2*dpb.spf,dirlist[0].dirbuf,DIR)) {
			free(dirlist[0].dirbuf);
			return -1;
		}
		endp = sort_root(dirlist[0].dirbuf,0);		/* don't remove deletions! */
	} else {						/* other directories */
		if (fdirlevel+1 >= MAX_DIR_DEPTH)		/* dirlist[] is full */
			return -1;
		if ((ncl=dir_chain_len(sclus)) < 0)
			return -1;
		fdirlevel++;
		if ((dirlist[fdirlevel].dirbuf=calloc(ncl,dpb.bpc)) == NULL) {
			fdirlevel--;
			error(ncl*dpb.bpc,MEMALLOC,"");
			return -1;
		}
		offset = 0L;
		st = sclus;
		do {
			if (log_read(dev,dpb.spc,logsector(st),dirlist[fdirlevel].dirbuf+offset,DIR)) {
				free(dirlist[fdirlevel].dirbuf);
				memset(&dirlist[fdirlevel],0,sizeof(DIRLIST));
				fdirlevel--;
				return -1;
			}
			st = fat16[st];
			offset += (long) dpb.bpc;
		} while (st != (short)dpb.bitmask);

		endp = sort_dir(dirlist[fdirlevel].dirbuf,ncl,0);	/* don't remove deletions! */
	}

	for (curpoint = dirlist[fdirlevel].dirbuf; curpoint < endp; curpoint += sizeof(DIRENTRY)) {
		if (fattr(curpoint) & FA_VOLUME)
			continue;
		if (*curpoint == DELETION_MARK) {
			get_uinfo((DIRENTRY *)curpoint);
			if (wildc(finfo.name,ssearch)) {
				nfound++;
				if (nfound > nskip) {
					strncpy(undel[UDIR].ob_spec,path,72);
					*((char *)undel[UDIR].ob_spec+72) = '\0';
					findoff = curpoint - dirlist[fdirlevel].dirbuf;	/* remember for caller */
					ret = sclus;
					foundl = fdirlevel;
					break;		/* exit for() loop */
				}
			}
		} else if (fattr(curpoint) & FA_SUBDIR) {
			get_uinfo((DIRENTRY *)curpoint);
			if (strcmp(finfo.name,".") && strcmp(finfo.name,"..")) {
				sprintf(newpath,"%s%s\\",path,finfo.name);
				if ((ret = ufind(newpath,finfo.start)) > 0)
					break;		/* exit for() loop */
			}
		}
	}

	free(dirlist[fdirlevel].dirbuf);
	memset(&dirlist[fdirlevel],0,sizeof(DIRLIST));
	fdirlevel--;

	return ret;
}


/*
 * Wildcard matching routine.  Karl Heuer, 04-Nov-1989.  Public domain.
 *
 * Test whether string s is matched by wildcard pattern p.
 * `?' matches any character, `*' matches any string, `[...]' matches any
 * character in the set, `[!...]' or `[^...]' matches any character not in the
 * set.  Sets may include ranges like `a-z'.  Other characters are matched
 * literally.  Backslash is not magic.
 */
PRIVATE int wildc(char *s,char *p)
{
register char c;

	while ((c = *p++) != '\0') {
		if (c == '?') {
			if (*s++ == '\0')
				return FALSE;
		} else if (c == '[') {
			register short wantit = TRUE;
			register short seenit = FALSE;

			if (*p == '^' || *p == '!') {
				wantit = FALSE;
				++p;
			}
			while ((c = *p++) != ']') {
				if (c == '\0')
					return FALSE;
				if (*p == '-' && p[1] != '\0') {
					if (*s >= c && *s <= p[1])
						seenit = TRUE;
					p += 2;
				} else {
					if (c == *s)
						seenit = TRUE;
				}
			}
			if (wantit != seenit)
				return FALSE;
			++s;
		} else if (c == '*') {
			do {
				if (wildc(s, p))
					return TRUE;
			} while (*s++ != '\0');
			return FALSE;
		} else {
			if (c != *s++)
				return FALSE;
		}
	}
	return (*s == '\0');
}

/*
 *	undelete multiple files
 *
 */
PUBLIC void undelete_files()
{
unsigned short cluster;
short j, txt;
short xoff, yoff, exitobj;
TEDINFO *uname;
long offset;
char *c, *curpoint;
short writedir = 0;
char fname1[MAX_FILENAME];
char fname2[MAX_FILENAME];

	txt = UNDENAME;
	myform_center(undname);
	uname = (TEDINFO *) undname[txt].ob_spec;
	c = uname->te_ptext;
	for (j = 0; j < numentry; j++) {
		if (ddir[j].undel) {
			strcpy(c,"");
			get_uinfo(ddir[j].entry);
			sprintf(uname->te_ptmplt+2,"%-12s",&finfo.name[1]);
			draw_dial(undname,0);
			exitobj = myform_do(undname,&txt,0) & 0x7fff;
			undname[exitobj].ob_state &= ~SELECTED;
			objc_offset(undname,0,&xoff,&yoff);
			objc_draw(undel,0,MAX_DEPTH,xoff-3,yoff-3*rez,undname[0].ob_width+6,undname[0].ob_height+6*rez);
			if (exitobj == UNDNCAN)
				continue;
			if ((strlen(c) != 1) || !isalnum(*c)) {
				j--;							/* retry same name */
				continue;
			}

			get_name(ddir[j].entry,fname1);
			*fname1 = *c;
			for (curpoint = curdirbuf; curpoint < endpoint; curpoint += sizeof(DIRENTRY)) {
				get_name((DIRENTRY *)curpoint,fname2);
				if (strcmp(fname1,fname2) == 0)	/* this name already exists ... */
					break;
			}
			if (curpoint < endpoint) {
				xform_alert(1,UD_EXISTS_ALERT);
				j--;							/* retry same name */
				continue;
			}

			if (finfo.attr == FA_SUBDIR) {
				if (dirok() < 0) {
					xform_alert(1,UD_UNREC_ALERT);
					continue;					/* don't retry this */
				}
			}

			if (undelete_one_file(ddir[j].entry) < 0) {
				xform_alert(1,UD_UNREC_ALERT);
				continue;					/* entry and FAT unchanged */
			}
			ddir[j].entry->name[0] = *c;
			writedir = 1;
		}
	}

	if (!writedir)					/* no undeletes done, we can exit now */
		return;

	/*
	 *	we did at least one undelete
	 */
	if (dirlevel > 0) {
		cluster = cstart;
		offset = 0;

		do {
			must_write(dev,dpb.spc,logsector(cluster),curdirbuf+offset,DIR);
			cluster = fat16[cluster];
			offset += dpb.bpc;
		} while (cluster != dpb.bitmask);

	} else {
		must_write(dev,dpb.rds,1+2*dpb.spf,curdirbuf,DIR);
	}

	if (dirlevel == 0)
		uload_dir(0);
	else uload_dir(cstart);
	load_ulines(0);
	udesel_all();
	redraw_xobject(undel,UBARBACK);
	redraw_object(undel,UDROP);
	uw_fat();
}

/*
 *	undelete one file, using mirror information if requested & available
 *
 *	bugs:
 *		. when recovering from mirror, code assumes that the mirrored FAT has no errors
 *		. when doing simple recovery, code assumes at least one free cluster
 */
/*
 *	checks the chain of a deleted file in the mirrored FAT: every link
 *	must be a valid cluster and the chain must end; for a file, its
 *	length must also be the file's number of clusters ('nclus' > 0)
 *
 *	returns 1 if the chain can be used
 */
PRIVATE int mirror_chain_ok(short start,int nclus)
{
int n;
short st;

	if (!mirrorfat || !valid_cluster(start) || (mirrorfat[start] == 0))
		return 0;

	for (n = 1, st = start; n <= dpb.cdata; n++) {
		st = mirrorfat[st];
		if (st == (short)dpb.bitmask)
			return (nclus <= 0) || (n == nclus);
		if (!valid_cluster(st))
			return 0;
	}

	return 0;							/* loop in the mirrored FAT */
}

/*
 *	returns 0 if the file was undeleted, -1 if it cannot be (nothing is
 *	changed then)
 */
PRIVATE int undelete_one_file(DIRENTRY *entry)
{
short unumclus, ucclus, unextc, unum;
int isdir = (finfo.attr == FA_SUBDIR);

	unumclus = (finfo.size+dpb.bpc-1) >> dpb.cluster_shift;
	ucclus = finfo.start;

	/*
	 *	an empty file has no cluster: only its name comes back
	 */
	if (!isdir && (unumclus <= 0)) {
		putword(&entry->start,0);
		return 0;
	}

	if (!valid_cluster(ucclus))
		return -1;

	/*
	 *	a folder is only looked at in its first cluster (dirok()): that
	 *	cluster must still be free, and stay the folder's first cluster
	 */
	if (isdir && fat16[ucclus])
		return -1;

	unum = 0;						/* count clusters written */

	if ((utype == MIR) && mirror_chain_ok(ucclus,isdir?0:unumclus)) {
		/*
		 *	follow the chain of the mirrored FAT, taking the clusters
		 *	that are free in the current FAT
		 */
		ucclus = 0;
		for (unextc = finfo.start; unextc != (short)dpb.bitmask; unextc = mirrorfat[unextc]) {
			if (fat16[unextc] == 0) {
				if (ucclus)
					fat16[ucclus] = unextc;
				else putword(&entry->start,unextc);
				ucclus = unextc;
				unum++;
			}
		}
		if (!ucclus)
			return -1;				/* every cluster has been reused */
		fat16[ucclus] = dpb.bitmask;
	} else {
		/*
		 *	simple: the first free cluster from the start cluster, then
		 *	the following free clusters, never beyond the last cluster
		 */
		while ((ucclus < dpb.maxc) && fat16[ucclus])
			ucclus++;
		if (ucclus >= dpb.maxc)
			return -1;				/* no free cluster */
		putword(&entry->start,ucclus);
		unum = 1;
		if (isdir)
			unumclus = 1;
		for (unextc = ucclus+1; (unextc < dpb.maxc) && (unum < unumclus); unextc++) {
			if (fat16[unextc] == 0) {		/* this cluster is free: */
				fat16[ucclus] = unextc;			/* set prev -> this */
				ucclus = unextc;				/* set prev = this */
				unum++;
			}
		}
		fat16[ucclus] = dpb.bitmask;
	}

	if (!isdir && (unum != unumclus))
		putlong(&entry->size,(long)dpb.bpc*unum);

	return 0;
}

/*
 *	initialise for undelete by scanning the root directory of the specified device
 */
PUBLIC int init_uroot(short device,int draw)
{
	cleanup_undelete();		/* need to do this now in case we were already in undelete mode,    */
							/* and have just switched modes from Simple to Mirror or vice versa */
	dev = device;
	if (get_mybpb(&dpb,dev) < 0) {
		bpb_alert(GEN_BPB_ALERT);
		return -1;
	}

	sprintf(undel[UDIR].ob_spec,"%c:\\",'A'+dev);

	if (dpb.isfat16) {								/* fat16 */
		if ((fat16=malloc(dpb.bpf)) == NULL) {
			error(dpb.bpf,MEMALLOC,"");
			return -1;
		}
		if (log_read(dev,dpb.spf,1,fat16,FAT))
			return -1;
		swab((char *)fat16,(char *)fat16,dpb.bpf);
		fat_normalize_eoc(fat16,dpb.maxc,1);		/* $FFF8..$FFFE ends -> $FFFF */
	} else {										/* fat12 */
		if ((fat12=malloc(dpb.bpf)) == NULL) {
			error(dpb.bpf,MEMALLOC,"");
			return -1;
		}
		if (log_read(dev,dpb.spf,1,fat12,FAT))
			return -1;
		if ((fat16=calloc(2,dpb.bpf)) == NULL) {
			error(2*dpb.bpf,MEMALLOC,"");
			return -1;
		}
		fat12_to_fat16(fat12,fat16);
	}

	utype = SIM;								/* default is simple undelete */
	if (undel[UDMIR].ob_state & SELECTED) {		/* user wants mirror undelete */
		mirrorfat = load_mirror();
		if (!mirrorfat) {						/* mirror file is unavailable */
			xform_alert(1,UD_NOMIR_ALERT);
			if (draw) {
				objc_xdsel(undel,UDMIR);
				objc_xsel(undel,UDSIM);
			} else {
				undel[UDSIM].ob_state |= SELECTED;
				undel[UDMIR].ob_state &= ~SELECTED;
			}
		} else utype = MIR;						/* mirror file found */
	}

	pstart = -1;
	cstart = dirlevel = 0;
	memset(&dirlist[0],0x00,MAX_DIR_DEPTH*sizeof(DIRLIST));

	if (uload_dir(0) < 0)
		return -1;

	load_ulines(0);
	udesel_all();
	if (draw) {
		redraw_object(undel,UDIR);
		redraw_xobject(undel,UBARBACK);
		redraw_object(undel,UDROP);
	}

	return 0;
}

/*
 *	load saved FAT into memory
 *	returns pointer to malloc'd memory
 */
PRIVATE unsigned short *load_mirror()
{
short from;
char mirfile[MAX_PATHNAME];
long count, rc;
unsigned short *mfat16;
char *mfat12;
char bsec[32];

	sprintf(mirfile,"%s" MIRROR_FILE,opt.filepath,dev+'A');
	if ((rc=Fopen(mirfile,0)) < 0L)			/* mirror file is unavailable */
		return NULL;

	from = (short)rc;

	/*
	 *	the file starts with the boot sector: a mirror of another drive,
	 *	or made before the drive was partitioned again, is not used
	 */
	if ((Fread(from,(long)sizeof(bsec),bsec) != (long)sizeof(bsec))
	 || ((int)get_word(bsec+11) != (int)dpb.bps) || ((int)(unsigned char)bsec[13] != (int)dpb.spc)
	 || ((int)get_word(bsec+22) != (int)dpb.spf)) {
		Fclose(from);
		return NULL;
	}

	if (dpb.isfat16) {						/* fat16 */
		if ((mfat16=malloc(dpb.bpf)) == NULL) {
			error(dpb.bpf,MEMALLOC,"");
			Fclose(from);
			return NULL;
		}
		if (Fseek((long)dpb.bps,from,FSEEK_SET) == dpb.bps) {		/* new with Mirror 1.1 */
			if ((count=Fread(from,dpb.bpf,mfat16)) == dpb.bpf) {
				swab(mfat16,mfat16,dpb.bpf);
				fat_normalize_eoc(mfat16,dpb.maxc,1);		/* $FFF8..$FFFE ends -> $FFFF */
				Fclose(from);
				return mfat16;
			}
		} else count = -1;
	} else {								/* fat12 */
		if ((mfat16=calloc(3,dpb.bpf)) == NULL) {
			error(3*dpb.bpf,MEMALLOC,"");
			Fclose(from);
			return NULL;
		}
		mfat12 = (char *)mfat16 + 2 * dpb.bpf;

		if (Fseek((long)dpb.bps,from,FSEEK_SET) == dpb.bps) {		/* new with Mirror 1.1 */
			if ((count=Fread(from,dpb.bpf,mfat12)) == dpb.bpf) {
				fat12_to_fat16(mfat12,mfat16);
				Fclose(from);
				return mfat16;
			}
		} else count = -1;
	}

	error(count,READ,mirfile);
	Fclose(from);
	free(mfat16);
	return NULL;
}

/*
 *	write updated FAT(s)
 */
PRIVATE void uw_fat()
{
char *fatptr;

	if (dpb.isfat16) {						/* fat16 */
		swab(fat16,fat16,dpb.bpf);
		fatptr = (char *)fat16;
	} else {								/* fat12 */
		fat16_to_fat12(fat16,fat12);
		fatptr = fat12;
	}

	must_write(dev,dpb.spf,1,fatptr,FAT);
	if (dpb.nfat == 2)
		must_write(dev,dpb.spf,1+dpb.spf,fatptr,FAT);

	/* new */
	if (dpb.isfat16)
		swab(fat16,fat16,dpb.bpf);

	_mediach(dev);
}

/*
 *	basic validity check of contents of directory
 *	returns 0 if ok, -1 if error
 */
PRIVATE int dirok()
{
char *buf;
char dname[MAX_FILENAME];
DIRENTRY *temp;
short j;
int fail = 0;

	if ((buf=calloc(1,dpb.bpc)) == NULL) {
		error(dpb.bpc,MEMALLOC,"");
		return -1;
	}
	if (log_read(dev,dpb.spc,logsector(finfo.start),buf,DIR)) {
		free(buf);
		return -1;
	}
	temp = (DIRENTRY *)buf;
	get_name(temp,dname);
	j = get_word((char *)&temp->start);
	if ((strcmp(dname,".") != 0) || (j != finfo.start))
		fail = -1;

	temp++;
	get_name(temp,dname);
	if (strcmp(dname,"..") != 0)
		fail = -1;

	free(buf);

	return fail;
}

/*
 *	blit from one grect to another
 */
PUBLIC void blit(GRECT *src,GRECT *dst)
{
short xy[8];
int was_hidden;

	set_clip();
	grect_to_array(src,&xy[0]);
	grect_to_array(dst,&xy[4]);
	was_hidden = mouse_off();
	vswr_mode(myhandle,MD_REPLACE);
	vro_cpyfm(myhandle,S_ONLY,xy,&screen,&screen);
	if (!was_hidden)
		mouse_on();
}

/*
 *	checks for garbage in a (deleted) directory entry
 *		returns 0 if OK, count of errors otherwise
 *		NOTE: we could just return as soon as we find an error ...
 */
PRIVATE int garbage(DIRENTRY *dir)
{
char *temp;
int i, ngarbage = 0;
short start;
long fsize;

	if (dir->attr & BADATTR_MASK)
		ngarbage++;

	/*
	 *	the 'reserved' bytes are not checked: VFAT systems (Windows, Linux,
	 *	mtools, MiNT...) store the creation time and access date there, and
	 *	every deleted file of such a disk was rejected as garbage
	 */
	for (i = 1, temp = (char *)dir + 1; i < NAME_LENGTH; i++)	/* bytes 1 to 10 (it was 0 to 9) */
		if (!ascii[*temp++])
			ngarbage++;

	start = get_word((char *)&dir->start);
	fsize = get_long((char *)&dir->size);
	if (start || fsize) {
		if (!valid_cluster(start))
			ngarbage++;
		if ((fsize < 0L) || (fsize > dpb.tbyte))
			ngarbage++;
	}

	return ngarbage;
}
