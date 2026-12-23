# Changelog

All notable changes to Obsidian Edge (fork of Diamond Edge 2.57) are listed
here: changes, fixes and improvements, including those to the build, the
tests and the documentation. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versions follow
the `VERSION` file.

User-visible changes are also summarised, in plain ASCII for the Atari, in
[`DOC/CHANGES.TXT`](DOC/CHANGES.TXT).

## [Unreleased]

## [0.2.2] - 2026-12-23

### Fixed

Last items of the code review:

- **Medic: a FAT chain collision could only be repaired with free space
  after the last used cluster** (`fix_collision()`): with a file at the
  very end of the partition the repair failed whatever the free space.
  Any free cluster is used now, the end of the partition first; the walk
  is bounded. Checked in Hatari (crossed chains on a floppy: repaired,
  second pass and `fsck.fat` clean).
- **Medic: a folder entry with first cluster 0** (or any invalid cluster)
  made the scan read FAT entry 0, overwrite it and load sectors from before
  the data area. It is reported as an invalid directory and removed by the
  fix. Checked in Hatari.
- Medic: the "needs writing" flag of a folder stayed set for the folders
  that followed (rewritten for nothing); the duplicate-name check took a
  label with the archive bit for a file.
- **Optimize: the buffer used to move the data was allocated after the
  folders and (in most cases) the new FAT had been written**: without
  memory at that point the FAT no longer matched the data. Its minimum
  size is reserved before the first write.
- Partition editor: the extended root sectors are written before physical
  sector 0 (a failed write left sector 0 pointing to sectors not written);
  removing an empty row left a second copy of the last partitions at the
  end of the table; Split with too many partitions for the disk gave sizes
  of 0; Max no longer keeps a last partition under 1 MB.
- Wipe: a write error stopped the wipe, leaving all the following data in
  place; it now goes on cluster by cluster and reports the failure at the
  end. Zero/Wipe "keep label": a label with the archive bit was lost.
  Zero: the test "mirror file on the drive being zeroed" was case
  sensitive.
- Undelete: the garbage test looked at bytes 0 to 9 of the name instead of
  1 to 10.
- An empty `EDGE.INF` or `DMIRROR.INF` could never be saved again.
- Ctrl-C typed during a Ctrl-S pause was lost; a menu title could stay
  highlighted when the main window was not on top; the SCSI device
  selection looked at one object too many.
- Obsidian Mirror: the DataLite sector count is applied after the cluster
  count, as in Edge.

### Notes

- Test 5.6 ("Ignore Illegal Names" seemed to have no effect) is not a
  bug: the option accepts control characters and characters above 127
  (accented letters) in names; `* / : ? \ |` are refused in both cases.
  Checked in Hatari: a name with `*` gives "Illegal filename 1" without
  the option and "Bad directory entries 1" with it (replaced by X in both
  cases); a name with an accented letter gives "Illegal filename 1"
  without the option and no problem with it.

## [0.2.1] - 2026-12-23

### Fixed

Found by a review of the whole code (static analysis and reading):

- Validation: a file name longer than 8+3 characters (FreeMiNT file
  systems such as ext2) overflowed two small buffers on the stack while
  the file list was displayed (`load_dta_to_string()`, valid.c).
- Copy Drive Image: an error while copying the root directory was ignored
  and the copy of the data went on (`do_copyimage()`, disk.c).
- Restore Disk Mirror: the result of `Fsfirst` was not checked, the file
  size came from an unset DTA when the file was not found (info.c).
- Partition editor: `complete_part_table()` wrote before the start of the
  partition table when there was no partition (part1.c).
- **Medic, Optimize, Obsidian Mirror: a volume label with another
  attribute bit** (`$28`, label + archive, as PCs write it) stopped the
  scan of the root: every folder was taken for a file. Medic reported the
  content of all folders as lost clusters (and freed them with Fix),
  Optimize did not relocate it. The label is now tested with
  `is_volume()` as in `sort_root()`. Checked in Hatari: 577 false lost
  clusters before, none after.
- **Optimize, Obsidian Mirror: folders with another attribute bit**
  (hidden, read-only, system, archive) were taken for files (`attr ==
  FA_SUBDIR`; Medic had been fixed in 2.54): their content was not entered
  in the new FAT and could be overwritten.
- **Copy Drive Defrag under FreeMiNT** (test 2.10): FreeMiNT returns a
  size for folders, which was copied into the folder's entry and its `.`
  and `..` entries; Medic then reported `..` of each folder of the root
  (cluster 0 with a size) as a corrupted entry. Folders now get a size
  of 0. Not verified under FreeMiNT; the same Medic error was reproduced
  in Hatari by giving a `..` entry a size.
- Copy Drive Defrag: the cluster added to a folder with many sub-folders
  was not marked as the end of the chain (`mydcreate()`).
- Partitions with more than one reserved sector are refused: every
  function reads FAT #1 at sector 1 and the root after the two FATs.
- Medic: freeing lost clusters zeroed the FAT entries 0 and 1 (media
  byte) and never freed the last two clusters (`discard_lost_clusters()`).
- Medic, Optimize, Mirror: the folder loop could run past the end of a
  directory completely filled with folders.
- Map Bad, read-write-read: a cluster that could not be read was
  overwritten with the content of the buffer.
- Restore Disk Mirror / Un-Zero: the file is checked (size, layout) and
  compared with the layout of the target drive before anything is written
  (new alert, free string 78 `DI_LAYOUT_ALERT`); write errors are reported.
- Undelete: clusters beyond the last one are never linked; the chain of
  the Mirror FAT is validated, with one rule for the display and for the
  recovery; an empty file gets no cluster; a folder whose first cluster is
  in use is refused; a Mirror file of another drive is not used; damaged
  folder chains, trees deeper than 20 levels and read errors while
  changing folder no longer crash or hang.
- Obsidian Mirror: boot sectors refused by `load_mybpb()` were accepted
  (wrong return value), a file chain with a loop hung the boot, long-name
  entries were checked as files (false "disk errors"), a FAT #1 / FAT #2
  difference was not reported.
- Partition editor (not testable in Hatari, no SCSIDRV driver):
  - after a partition was deleted on a disk with an XGM chain, stale
    flags made `load_newbuf()` write an extended root sector at sector
    -1 and a dangling XGM link; the loops are bounded by the number of
    partitions and the flags of deleted rows are cleared;
  - on such a disk the XGM entry of sector 0 kept the old position of
    the first extended root sector while the chain was written at the new
    one (`build_xgminfo()`);
  - a BGM partition over 1 GB (or a GEM one over 65532 sectors) was taken
    for garbage and the table cut there, as for FAT32 partitions: such a
    disk is refused (alert `PT_BIGPART_ALERT`, text changed: "BGM over
    1 GB"), also for a file loaded in the editor or by Restore SCSI Mirror;
  - an XGM chain with a loop or more than 63 sectors overflowed the
    buffer; more than 64 partitions overflowed the table; `find_xgm()`
    read beyond the sector; a wrong object index cleared a byte of a
    TEDINFO pointer with 4 partitions or more.
- SCSI driver layer: negative sector numbers refused, device table
  bounded.
- **Medic deleted good files written by a PC**: the 10 reserved bytes of
  a directory entry counted as garbage when not zero (VFAT systems store
  the creation time there); with a name that Edge calls illegal (accented
  letters) the entry had two garbage points and the fix deleted it. The
  reserved bytes are no longer looked at.
- Medic: folders deeper than 20 levels are skipped, but their content was
  then reported, and repaired, as lost clusters. The lost-cluster repair
  is now disabled for such a disk (a line in the log says so), and
  Optimize refuses it (it would have overflowed `dirlist[]`).
- Optimize: the FAT entries 0 and 1 (media byte) were written as zeros.
- Copy Drive Defrag: a FAT12 destination was zeroed before being
  refused; the root directory of the destination could overflow; hidden
  and system folders are searched too; trees deeper than 20 levels
  refused.
- INF files: a line of 100 characters or more overflowed a buffer when
  the file was saved, a long `Path` line when it was read (both copies of
  section.c). Medic's duplicate-name dialog: path cut to the 56
  characters of its string.

- **Validation: "Create CRC file" never computed a CRC**: an operator
  precedence error (`(valcode>>4)&0x0f == CRC`) made it a checksum, like
  "Create Sum file". New files use a new method code (3, `CRC16`), a real
  CRC; the files made before (method 2) keep being checked with the
  checksum. A file that cannot be opened or read is no longer recorded
  with the value 0 (and then validated as long as it stayed unreadable); an
  incomplete validation file (disk full) is reported. Not run in Hatari.
- **Optimize: read and write errors were ignored**: every
  `must_read`/`must_write` result was dropped and the run ended with
  "Optimization complete". They are counted, and a new alert (free string
  79 `OP_IOERR_ALERT`) says that files may be damaged.
- **Optimize: a folder that could not be read was marked as deleted** and
  the run went on: its whole content became free space. The optimization
  now stops, before anything has been written.
- **Optimize: folders were written back during the scan**, with the new
  cluster numbers of their entries, before the new FAT; a failure later in
  the scan (memory, read error) left them pointing to the wrong places.
  They are kept in memory and written when the whole scan has succeeded.
  Checked in Hatari: Full Optimize and Compress Free Space give identical
  files and a clean `fsck.fat`.
- **Medic: the log `MEDIC_X.ERR` on the drive being tested** was written
  through GEMDOS while Medic held its own copy of the FAT: the clusters of
  the log, or the repairs, could be lost. In that case the log is kept in
  memory and written at the end, after a media change. Checked in Hatari
  (repair of a damaged entry with the log on the same drive, clean
  `fsck.fat`).
- Medic: Ctrl-C is ignored during a fix pass (directories and clusters are
  written as the scan goes, the FAT at the end).
- Medic, Optimize: a disk that could not be tested (no memory for the
  FATs, bad boot sector) was returned as "OK", and Optimize went on.
- Map Bad: of two consecutive bad clusters in a file, the second one stayed
  in the chain; the size adjusted for the removed clusters was then
  overwritten; no limit for a FAT chain that loops; a folder deeper than
  20 levels overflowed `dirlist[]`; long-name (VFAT) entries were deleted
  or filled with X by `val_bad()`.
- Map Bad, write-read (destructive): the write buffer was not initialised
  (the FATs and the root were first filled with the content of the heap,
  and stayed so after Ctrl-C); the last sector of the root was not tested;
  the new FAT had no media byte entries; the per-sector retest of the
  control sectors wrote whole clusters at each sector.
- **Obsidian Mirror: the mirror file is written to a temporary file**
  (`MIRROR_X.$$$`) and the previous files are rotated when it is
  complete. Before, on a full disk, the `.BAK` was deleted and the new
  `.DAT` truncated; the second time, no good mirror was left. If there is
  no room for a third file, the `.BAK` is given up. Not run at boot yet.
- Save Disk Mirror: the sectors are read before the file is created (a
  read error left an empty file in place of the previous mirror); an
  incomplete file is deleted; the next drives are not saved after an error.
- **Partition editor: Install, Rebuild, Save and Print check the table**
  as it stands (`table_ok()`): rows added or removed since the last Recalc,
  partitions that overlap, are not in ascending order or go past the end
  of the disk are refused (new alert, free string 80 `PT_OVERLAP_ALERT`).
  Only the free space computed by the last Recalc was tested.
- **Partition editor: ICD/Supra disks.** The editor puts entries 5 to 12
  after the fourth one (from `0x1F6`: over the bad sector list, the
  checksum and the next sector), where ICD and Supra drivers expect them
  at `0x156`. ICD mode with more than four partitions is refused (free
  string 81 `PT_ICDMODE_ALERT`), and a disk that has ICD entries at
  `0x156`, which the editor did not show, is refused (free string 82
  `PT_ICDDISK_ALERT`).
- Partition editor: Rebuild made a small file system in a partition of
  more than 65535 logical sectors (16-bit wrap; now refused); with
  logical sectors larger than 512 bytes the end of the root directory was
  not cleared; "boot sector only" computed the FAT size for 2 sectors per
  cluster when the partition has 1; the printed list numbers partitions
  from 1 like the dialog.
- Copy Drive Image: the two drives must have the same layout (sectors per
  cluster, FAT and root sizes, FAT type), not only the same sector size
  and number of clusters.
- Copy Drive Defrag: files larger than 32767 sectors were written with a
  sector count that overflowed 16 bits; the clusters of a file dropped
  after a read error are used again.
- File selector: a name longer than 12 characters (FreeMiNT, MagiC)
  overflowed a 13-byte buffer; the path field of Preferences and of the
  Mirror configuration could be written one byte too far; View File's
  window title is bounded; no division by zero in the disk charts.
- Obsidian Mirror: a directory date with a month above 12 read outside a
  table.

## [0.2.0] - 2026-12-11

### Added
- Releases: pushing a tag `v<version>` (equal to `VERSION`) makes the CI
  publish a GitHub release with four zips (`make release`): 68000
  (`EDGE.PRG`, `DMIRROR.PRG`), 68030 (`EDGE_030.PRG`, `DMIR_030.PRG`), 68060
  (`EDGE_060.PRG`, `DMIR_060.PRG`) and ColdFire (`EDGE_CF.PRG`,
  `DMIR_CF.PRG`); `_020` for the 68020-60 build. Edge knows its own name
  (it finds its folder with it) and finds Obsidian Mirror in AUTO under any
  of these names. `make zip-all` (one zip for all, added after 0.1.3) is
  replaced by `make release`.

### Changed
- The version comes from the file `VERSION` only: the Makefile passes it to
  the compiler (`PROGRAM_VERSION`), and stops if it has more than 5
  characters (About box). `src/edge/version.h` no longer holds it (the
  first v0.2.0 build still showed 0.1.3).
- Repository layout: sources in `src/edge/`, `src/dmirror/`, `src/lib/` and
  `src/port/`, `EDGE.RSC` and `EDGE.HRD` in `resource/`, the Lattice
  assembler sources (`edgeasm.s`, `compmem.s`, not built) in `original/`.
  The programs are the same (only the line numbers in the error codes
  moved, by the GPL notice lines). `DMIRROR.PRJ` (Lattice project) removed.

## [0.1.3] - 2026-12-10

### Fixed
- Copy Drive Defrag under FreeMiNT wrote bad directory entries on the
  destination (seen on a Falcon CT60, FreeMiNT 1.16.1; fine under TOS).
  Two causes are addressed, neither verified under FreeMiNT yet: the file
  pass of the copy now skips folders and volume labels (FreeMiNT may return
  them to `Fsfirst()` without `FA_SUBDIR`; they became file entries with a
  folder attribute and no cluster), and the destination drive is locked with
  `Dlock()` while Edge writes its sectors (the file system's cache could
  write old sectors back over them). Copy Drive Image locks it too.

## [0.1.2] - 2026-12-08

### Fixed
- Copy Drive Image / Copy Drive Defrag: cancelling the choice of the
  destination left the source drive disabled in the drive selector until
  Edge was restarted.
- Copy Drive Defrag: the 8.3 names returned by `Fsfirst()`/`Fsnext()` were
  copied without limits; a longer or lower-case name (as FreeMiNT may
  return) overflowed into the attribute and other fields of the directory
  entry. Names are now cut to 8 + 3 characters and put in upper case.
  (Hypothesis for the "bad directory entries" found by Medic after a copy
  under FreeMiNT; not verified under FreeMiNT.)
- Partition editor: a partition larger than the editor's limit (FAT32,
  ext2 or an XGM entry covering them, on big disks partitioned by HDDRIVER)
  was taken for garbage, and the partitions after it disappeared from the
  table, which installing would have written back. Such disks are now
  refused (new alert `PT_BIGPART_ALERT`, free string 77).

## [0.1.1] - 2026-12-08

### Fixed

- Create CRC/Sum File never gave control back after "Creation of validation
  file completed successfully" (only a reset got out), and Copy Drive could
  hang the same way: `delay()` read the system timer `_hz_200` without
  `volatile`, and GCC compiled its wait loop as a jump to itself (a GCC
  port bug; Lattice C read the timer each time).

- Medic and Obsidian Mirror hung for ever on a folder whose FAT chain loops
  (Obsidian Mirror then blocked the boot from the AUTO folder; also in
  Diamond Edge 2.57). The loop is now found (Floyd's cycle detection),
  reported as an invalid directory and cut by Fix. Folders nested deeper
  than 20 levels no longer overflow the directory table.
- Medic Fix: deleting an invalid folder entry freed its first cluster even
  when that cluster belonged to another folder (an entry pointing to one of
  its ancestors destroyed that ancestor). The clusters are no longer freed
  there; unused ones are found as lost clusters.

- Undelete: the search mask did not accept `*`, and `?` and `.` were only
  recognised by their key positions on a QWERTY keyboard. The field now
  takes `*`, `?` and `.` by their characters, on any keyboard (also from
  the numeric keypad).

- Text files are read much faster: libcmini's `fgetc()`/`fgets()` make one
  GEMDOS `Fread()` call per character. A small buffered reader
  (`port/bufread.c`, 4 KB buffer) is now used by the text viewer (help files
  F1-F5, View File: 3 `Fread()` calls instead of about 2350 for three pages
  of FILE.HLP), Print File, the validation file (Validate), `EDGE.INF`, the
  old preferences file and Obsidian Mirror's `DMIRROR.INF`.
- Text files are written much faster too: libcmini's `fprintf()` makes one
  `Fwrite()` call per character. `port/bufread.c` also has a buffered writer
  (text files keep their CR LF line ends), used for the validation file
  (1 `Fwrite()` instead of 1664 for 59 files), `VALID_X.ERR`, `EDGE.INF`
  and `DMIRROR.INF` (5 instead of 219), and the Medic log `MEDIC_X.ERR`,
  which is written one line at a time so that it survives a crash or a
  reset. The files are byte for byte the same as before.
- Validate: the end of the validation file was detected one entry late
  (`feof()`), which added an empty entry and wrote a byte before its name.

- Undelete found no deleted file on disks written by VFAT systems (Windows,
  Linux, mtools, MiNT...): they store the creation time in the "reserved"
  bytes of the directory entry, and Undelete took every such entry for
  garbage (also in Diamond Edge 2.57).

- Frag Map: a folder whose cluster chain loops, or a folder entry pointing
  to one of its own ancestors, made the map allocate memory until none was
  left, then show "Not enough memory" alerts again and again (only a reset
  got out). Both are now reported as disk errors (run Medic), and folders
  nested deeper than 20 levels no longer overflow the directory table.
- Frag Map: the "Not enough memory" alert has Continue (skip that folder) and
  Abort buttons; Esc (or Control-C) interrupts the map. Both say the map was
  interrupted.
- The processor is no longer shown in the About box nor in the Obsidian
  Mirror banner (only in the zip name and README.TXT).

- Dates are shown with four-digit years (DD/MM/YYYY), in Create CRC file,
  Validate, Undelete and everywhere `decode_date_time()` is used.
- Undelete: the list lines have buffers of their own (long lines could
  overflow the resource strings).
- Keyboard shortcuts of the buttons (Alt-I Disk Info, Alt-M Frag Map, Alt-A
  All Info, Alt-P Print) were QWERTY scan codes: on an AZERTY keyboard Alt-M
  and Alt-A did nothing. They now use the letter of the keyboard's layout
  (Keytbl), like the menu shortcuts. Tested in Hatari with the French
  TOS 1.04.
- Partitioning, Restore SCSI Mirror: disks with a DOS (MBR) or GPT partition
  table (EmuTOS, HDDriver, PC-formatted CompactFlash and SD cards) are now
  refused with a message. Their sector 0 was read as an Atari (AHDI) root
  sector, whose entries overlap the DOS table: installing partition
  information would have destroyed it. Hybrid sectors (Atari and DOS tables)
  are refused too. The check is also made just before sector 0 is written.
- End of FAT chains written as `$FFF8`–`$FFFE` (`$FF8`–`$FFE` in a 12-bit
  FAT), allowed by Microsoft's specification, were taken for bad FAT entries:
  Medic reported every such file and folder and "Fix now" truncated them.
  They are now read as end of chain (`fatutil.c`, Edge and Obsidian Mirror).
  Tested in Hatari: on a disk whose 85 chains end with `$FFF8`, Diamond Edge
  2.57 reports 82 bad FAT entries and 3 invalid directories, Obsidian Edge
  none.

- Partition editor: FAT32 partitions (id `F32`, e.g. made by HDDRIVER) are
  protected. Installing a partition table that would move, resize or remove
  one is refused (alert F32_KEEP_ALERT), and only GEM and BGM partitions are
  rebuilt (alert F32_REBUILD_ALERT for the others: they used to get a GEM
  boot sector and FATs). Tested in Hatari (TOS 1.62 + HDDRIVER, SD card with
  a BGM and an F32 partition): "Clear" then "Install partition info only" is
  refused and the disk is unchanged; "Install and rebuild all" rebuilds the
  BGM partition and leaves every sector of the F32 one untouched.

### Changed
- Menus: the program tells the menu items apart by their object number
  alone, whatever menu they are in, so the menus can be reorganised in
  `EDGE.RSC` (e.g. "Partition Hard Disk" moved from Medic to Utility)
  without changing the code; `edge.h` must be regenerated with the resource.
- `EDGE.RSC` (edited with `tools/rsc_patch.py`): "Diamond Edge" replaced by
  "Obsidian Edge" in the alerts GEN_CHGRES_ALERT, GEN_NOHNDL_ALERT,
  GEN_INSTAL_ALERT, REG_WARNING and VL_BADVAL_ALERT, the Preferences dialog
  title, and the Medic titles ("Obsidian Disk Medic", "... Report"); new
  alerts FOREIGN_DISK_ALERT (72, its text was in the code), F32_KEEP_ALERT
  (73) and F32_REBUILD_ALERT (74), named in `edge.h` and `EDGE.HRD`.
- `tools/rsc_patch.py`: replaces texts and adds free strings in a GEM
  resource file without an Atari resource editor (colour icon extension
  kept).
- Obsidian Mirror (`DMIRROR.PRG`) has the same version as Obsidian Edge
  (it showed 2.57); its "run Edge immediately" message names Obsidian Edge.
- Help files: "Diamond Edge" replaced by "Obsidian Edge", except the
  "Diamond Edge Extensible Help System" headers, the references to the
  Diamond Edge manual and the credits. The "About Obsidian Edge" help topic,
  `README.md` and `README.TXT` give the address of the Diamond Edge 2.57
  manual (PDF, not included).

## [0.1.0] - 2026-11-25

### Changed
- Diamond Mirror renamed Obsidian Mirror in its messages, in `EDGE.RSC`
  (the "Mirror not found" alert and the configuration dialog title), the
  help files and the documentation; the program is still `DMIRROR.PRG`,
  version 2.57.
- `README.TXT` of the distribution: what has been tested.
- About box (`EDGE.RSC`, edited with Interface): "About Obsidian Edge",
  "Based on Diamond Edge 2.57", the fork's copyright; the "Registered to"
  and "Serial number" fields are gone.

### Added
- Builds for other processors: `make CPU=68020-60|68030|68060|coldfire`
  (FireBee), one zip each, named after the processor, which the About box
  and the Obsidian Mirror banner show after the version (`0.1.0-030`). The
  CI builds them all. libcmini is built for every processor the cross
  compiler has. ColdFire: the assembler routines it cannot run (memory copy
  and compare, cold boot) have C versions (`port/cfport.c`), and
  `mediach.S` and `xhdi.S` use instructions that both families have.
  Tested in Hatari (TT, 68030 and 68060, EmuTOS): Optimize gives the same
  image as the 68000 build and Diamond Edge 2.57. The ColdFire build is
  not tested (no FireBee emulator).
- CI: static checks with clang (`tools/clang_check.py`): any clang warning,
  and any comparison between a `short` and an `unsigned short` (16 bits in
  Lattice C, `int` in GCC: the cause of the FAT end-of-chain bug), fails
  the build.
- FAT32 partitions (not supported) are recognised, from their partition
  type given by the XHDI driver (`F32`, or DOS types `$0B`/`$0C`/`$1B`/`$1C`)
  or from their boot sector. Choosing one shows "FAT32 partitions are not
  supported by Obsidian Edge." instead of a boot sector read error, and the
  active drive does not change; "All Info" shows "FAT32: not supported" for
  it; the multi-drive functions and "Save info" skip it; drive C: is not
  the default drive at start-up if it is FAT32. The two texts are free
  strings of `EDGE.RSC` (`FAT32_ALERT`, `FAT32_TEXT`; names in `EDGE.HRD`
  and `edge.h`).

### Fixed
- VFAT long file names (written by Windows, Linux, macOS or MiNT) were
  destroyed: Medic reported them as bad directory entries and "Fix now"
  deleted them; sorting the root directory (Medic and Optimize) took them
  for extra volume labels (they have the volume bit) and deleted them; and
  moving the folders to the start of a directory separated them from their
  8.3 entry. A long name followed by the 8.3 entry that matches its
  checksum is now valid, and moved with that entry (`lfn.c`, shared by
  Edge and Diamond Mirror); only orphans (e.g. left by TOS when it deletes
  a file) are reported and removed. The folder loops of Medic, Optimize and
  Diamond Mirror skip long names instead of stopping at them, and Undelete
  no longer lists deleted long name entries. Tested in Hatari: Medic and
  Optimize keep every long name and file content (`fsck.fat` clean), and
  give the same images as Diamond Edge 2.57 on disks without long names.
- File viewer (help files, F1 to F5) and "Print file": a CR glyph was shown
  at the end of every line of CR LF text files. Lattice C's `"ra"` mode
  removed the CR; the GCC C libraries do not, so the line reading functions
  now drop it.
- `EDGE.INF`: the drives selected for the multi-drive functions were read
  back wrongly when their mask (`%08lx`) had a hexadecimal digit from A to
  F: the `vsscanf()` of `section.c` (Edge and Diamond Mirror) used the digit
  string `"01234567890ABCDEF"`, with a second `0`, so `A` was read as 11 and
  `F` stopped the number (the copy also overflowed its 17-byte buffer by
  one byte).
- Optimize: `newfat[nextcluster] = ++nextcluster` (unspecified order of
  evaluation) written explicitly, as intended.
- All the clang (`-Wformat`, `-Wconditional-uninitialized`,
  `-Wimplicit-fallthrough`, `-Wdangling-else`, ...) and GCC warnings: `long`
  values printed with `%ld`, `ob_spec` passed as `char *` to `%s`, variables
  initialised, intentional fall-throughs marked with `FALLTHROUGH`
  (`port/include/lattice.h`), braces for an ambiguous `else`, 8-bit Atari
  characters in string literals written as octal escapes (same bytes),
  unused code removed.
- Disk functions (Medic, Optimize, Undelete, fragmentation map, Diamond
  Mirror): the end of a cluster chain and bad clusters were not recognised
  in the GCC build. Lattice C compared a `short` with an `unsigned short`
  on 16 bits; GCC promotes both to `int`, so `$FFFF` read into a `short`
  never equalled `dpb.bitmask`. Loops then ran through the FAT and wrote
  past their buffers: a Bus Error in the check before Optimize as soon as
  the disk had a folder. 31 comparisons fixed (found with a clang AST scan).
  Tested in Hatari (EmuTOS, ACSI disk, FAT16): Optimize and Medic (with
  6 injected defects) now give disk images identical to Diamond Edge 2.57.
  See issue #2.
- Medic, unreadable directory cluster (fix mode): the cluster count was
  not decremented (`*ncl--` decremented the pointer), and the cluster
  dropped from the chain was the wrong one: the next, readable, cluster was
  marked bad and its link lost, so the scan then ran through cluster
  `$FFF7`; when the bad cluster was the last one, `fat16[-1]` was
  overwritten. Both copies (`load_directory()`, `load_directory_bad()`).
  Tested in Hatari with an unreadable first, middle and last folder
  cluster: the folder chain is repaired, the cluster is marked bad and the
  disk is clean for `fsck.fat`; Diamond Edge 2.57 hangs on the middle case
  and leaves the last one unmarked.
- Medic: `*problems++` (pointer) instead of `(*problems)++` when the two
  FATs differ.
- Disk functions and Diamond Mirror: a partition with more than 32765 data
  clusters overflowed the cluster counts (`short`) and the old check could
  never fail; such partitions are now refused. A boot sector with 0
  sectors per cluster no longer divides by zero.
- Undelete: the error message after a failed seek in the FAT16 mirror file
  showed an uninitialised value.
- SCSIDRV `phys_read()`/`phys_write()`: uninitialised return value for 0
  sectors.
- File viewer: only the first line offset of a new text block was
  initialised (missing `lptr++`).
- Resource loader: `R_IMAGEDATA` read a byte instead of a pointer (not
  used by the program).

## [0.0.1] - 2026-11

### Added
- GCC build (`m68k-atari-mint` cross compiler) with a Lattice C
  compatibility layer in `port/`, replacing the Lattice C project files.
- libcmini as the default C library, built from a pinned commit
  (`scripts/get-libcmini.sh`); `make LIBC=mintlib` builds with MiNTLib.
- Continuous integration: build, size report against the 2.57 binaries,
  and a Hatari smoke test under EmuTOS (`tools/smoke_test.py`).
- Dockerfile for the cross-compilation.
- Help topic "About Obsidian Edge" (credits, license, source code).
- GPL section 2(a) modification notices in the changed source files.

### Changed
- Renamed Obsidian Edge; the About box shows the fork's version.
- Source files and folders renamed to lowercase.
- The Technical Support help topic no longer refers to Anodyne Software's
  support and registration.
- NOTICE merged into the README, the help files and `DOC/CHANGES.TXT`.

### Removed
- Copy protection, registration, `INSTALL.PRG` and the demo version;
  Diamond Mirror's beta expiry date.
- Lattice C project files and prebuilt libraries; leftover protection
  definitions in `edgedefs.h`.

### Fixed
- Crash on colour screens (TOS 1.62, STE: bombs as soon as a menu dropped
  down): the colour icon drawing, called by the AES, now runs on its own
  stack.
- 8-bit Atari characters lost in a conversion to UTF-8.
