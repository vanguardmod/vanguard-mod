/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * bg_vg_trickjump.h — SDK-free rules of the game mode Trickjump
 * (vg_mode trickjump). Owner decision 2026-12-07: "Fun-modes as
 * plugins — Gun Game, LMS, Zombie, Trickjump, ..."; step 5 of the
 * game-mode plan.
 *
 * The mode in one paragraph (long form: docs/GAME_MODES.md "Trickjump")
 * ---------------------------------------------------------------------
 * Nobody can hurt anybody; falls and your own explosives hurt only when
 * the operator wants it. A course is a start zone, a finish zone and up
 * to VG_TJ_MAX_CPS numbered checkpoints, all axis-aligned boxes that an
 * admin places in game (/vg_tj_zone) or a mapper ships in a text file
 * (trickjump/<map>.vgtj). Leaving the start zone starts your timer,
 * touching the finish stops it; checkpoints record split times that
 * are compared with your personal best and the server record. Best
 * times are kept per course in fs_homepath. /save and /load give a
 * noclip-free practice: up to N saved positions per player (the timer
 * of a run stops at a /load, so a practised jump never counts).
 *
 * Why an SDK-free core
 * --------------------
 * Everything that decides a time or a record is plain data and plain
 * arithmetic here: the settings table, the zone hit test (a swept box
 * against a box, with the exact fraction of the move where the zone
 * was entered or left), the run state machine, the timer maths that
 * turn that fraction into milliseconds between two user commands, the
 * save slots, the record table and its file format, the zone file
 * format, the course hash and the "vgt" configstring. C90 and only
 * <string.h>, so tests/trickjump/test_vg_trickjump.c pins every rule
 * with a plain compiler, and cgame (HUD, markers, stamina prediction)
 * and bg_pmove.c compile the same file. The qagame glue
 * (g_vg_mode_trickjump.c) only moves entities, reads and writes files
 * and talks to players.
 *
 * Timer precision
 * ---------------
 * The server runs at sv_fps (20 frames per second by default), but a
 * player's moves arrive as user commands with their own times (the
 * client's frame rate, ps.commandTime). The run is checked once per
 * move with the segment the move covered: the zone is entered at a
 * fraction f of that segment, so the moment is
 *   t0 + f * (t1 - t0)
 * between the times of the two commands, rounded to a millisecond.
 * Both the start (the fraction where the start zone was LEFT) and the
 * finish (where the finish zone was ENTERED) use it, so a time does not
 * depend on the server's frame rate or on when the move arrived.
 *
 * Clean-room: our own design and code. No code, data or file format of
 * another trickjump mod (ETJump or others) was looked at or used; the
 * file formats below are our own plain text lines.
 */

#ifndef VANGUARD_GAME_BG_VG_TRICKJUMP_H
#define VANGUARD_GAME_BG_VG_TRICKJUMP_H

/** The mode's vg_mode word. */
#define VG_TJ_MODE_NAME     "trickjump"

/** CS_VG_FUN key of the packed course state (vg_TJ_PackCS). */
#define VG_TJ_CS_KEY        "vgt"

/** Numbered checkpoints per course (1..VG_TJ_MAX_CPS). */
#define VG_TJ_MAX_CPS       16
/** Zones per course: start + finish + every checkpoint. */
#define VG_TJ_MAX_ZONES     (VG_TJ_MAX_CPS + 2)
/** Save slots a player can have at most (vg_mode_trickjump_saveslots). */
#define VG_TJ_MAX_SLOTS     10
/** Records kept per course (the best ones; a slower time than the last
 *  of a full table is not stored). 512 lines is a few dozen kilobytes. */
#define VG_TJ_MAX_RECORDS   512
/** Player id: the admin system's guid_sha256, 64 hex digits. */
#define VG_TJ_ID_LEN        64
/** Stored player name (colour codes included), like MAX_NETNAME - 1. */
#define VG_TJ_NAME_LEN      35
/** Largest coordinate of a zone corner (the engine's world is +-65536). */
#define VG_TJ_COORD_MAX     65535
/** A time that is not known ("no personal best yet"), in messages. */
#define VG_TJ_NOTIME        -1
/** A split difference that cannot be computed (nothing to compare with). */
#define VG_TJ_NODIFF        999999999
/** Longest time a run may take (ms): 10 hours; longer runs are void. */
#define VG_TJ_MAX_RUN_MS    36000000

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_trickjump.c.
 * Every number of the mode is a cvar (owner rule), clamped here. */
typedef enum
{
	VG_TJ_FALLDAMAGE = 0,   /* 1: falls hurt (only the faller)                      */
	VG_TJ_SELFDAMAGE,       /* 1: your own explosives hurt you                      */
	VG_TJ_SAVESLOTS,        /* save slots per player, 0 = /save and /load off       */
	VG_TJ_SAVECOOLDOWN,     /* ms between two /save of one player                   */
	VG_TJ_LOADCOOLDOWN,     /* ms between two /load (and /tjreset) of one player    */
	VG_TJ_SAVEGROUND,       /* 1: /save only while standing on the ground           */
	VG_TJ_CPORDER,          /* 1: checkpoints count only in their number order      */
	VG_TJ_CPREQUIRED,       /* 1: the finish counts only with every checkpoint      */
	VG_TJ_MARKERS,          /* 1: cgame draws the zone outlines                     */
	VG_TJ_STAMINA,          /* 1: unlimited sprint (the stamina bar stays full)     */
	VG_TJ_BOTS,             /* 0: Omni-bot bots are kicked while the mode runs      */
	VG_TJ_ZONESIZE,         /* /vg_tj_zone default half width (units)               */
	VG_TJ_ZONEHEIGHT,       /* /vg_tj_zone zone height (units)                      */
	VG_TJ_TOPLIST,          /* lines of /tjtop                                      */
	VG_TJ_ANNOUNCE,         /* 0 quiet, 1 records to all, 2 every finish to all     */
	VG_TJ_MAPTIME,   /* vg_mode_trickjump_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_TJ_GHOST,            /* 1: players do not block each other                   */
	VG_TJ_NUM_SETTINGS
} vg_tj_setting_t;

/** The loadout cvar (a word, registered next to the table). */
#define VG_TJ_CVAR_LOADOUT  "vg_mode_trickjump_loadout"
/** Default: the knife only (no damage anyway; nothing to pick up). */
#define VG_TJ_DEF_LOADOUT   "knife"

typedef struct
{
	const char *cvar;
	const char *def;
	int min;
	int max;
} vg_tj_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_tj_setting_def_t *vg_TJ_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_TJ_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Zones and the course                                               */
/* ------------------------------------------------------------------ */

#define VG_TJ_ZONE_START   0
#define VG_TJ_ZONE_FINISH  1
#define VG_TJ_ZONE_CP      2

/** One zone: an axis-aligned box in whole map units, mins <= maxs. */
typedef struct
{
	int type;      /* VG_TJ_ZONE_*                     */
	int num;       /* checkpoint number 1..MAX_CPS, else 0 */
	int mins[3];
	int maxs[3];
} vg_tj_zone_t;

/** A course: the zones of one map (at most one start / finish / cp n). */
typedef struct
{
	vg_tj_zone_t z[VG_TJ_MAX_ZONES];
	int          n;
} vg_tj_course_t;

/** @brief The log / file word of a zone type ("start", "finish", "cp"). */
const char *vg_TJ_ZoneWord(int type);

/** @brief An empty course. */
void vg_TJ_CourseClear(vg_tj_course_t *c);

/**
 * @brief Add a zone or replace the one with the same type (and number).
 *        The corners are sorted (mins <= maxs) and must lie within
 *        +-VG_TJ_COORD_MAX; a checkpoint needs 1 <= num <= VG_TJ_MAX_CPS.
 *        A box thinner than one unit on any axis is refused (it could
 *        never be touched reliably).
 * @return 1 on success, 0 when refused
 */
int vg_TJ_CourseSet(vg_tj_course_t *c, int type, int num, const int a[3], const int b[3]);

/** @brief Remove a zone. @return 1 when one was removed. */
int vg_TJ_CourseDel(vg_tj_course_t *c, int type, int num);

/** @brief Index of a zone, -1 when the course has none. */
int vg_TJ_CourseFind(const vg_tj_course_t *c, int type, int num);

/** @brief 1 when the course has a start and a finish (times can run). */
int vg_TJ_CourseReady(const vg_tj_course_t *c);

/** @brief Bit n-1 for every checkpoint n of the course. */
int vg_TJ_CourseCpMask(const vg_tj_course_t *c);

/** @brief Number of checkpoints of the course. */
int vg_TJ_CourseCpCount(const vg_tj_course_t *c);

/**
 * @brief A 32-bit hash of the course (FNV-1a over the zones in a fixed
 *        order: start, finish, cp 1..MAX), the same for the same zones
 *        whatever order they were placed in. Records belong to a course
 *        hash: moving a zone starts a fresh record table, and putting
 *        the zones back brings the old one back (docs/GAME_MODES.md).
 *        0 for an empty course.
 */
unsigned int vg_TJ_CourseHash(const vg_tj_course_t *c);

/** @brief The hash as 8 lower-case hex digits (out needs 9 bytes). */
void vg_TJ_HashHex(unsigned int h, char out[9]);

/**
 * @brief Parse a zone file (trickjump/<map>.vgtj). One zone per line:
 *          start  x1 y1 z1 x2 y2 z2
 *          finish x1 y1 z1 x2 y2 z2
 *          cp <n> x1 y1 z1 x2 y2 z2
 *        Integers, any two opposite corners. Empty lines and lines
 *        starting with "//" or "#" are ignored; so is every malformed
 *        line (counted in *bad, the log names the count). A later line
 *        replaces an earlier one of the same zone.
 * @return number of zones in the course afterwards
 */
int vg_TJ_CourseParse(const char *text, vg_tj_course_t *c, int *bad);

/**
 * @brief One file line for zone i (with "\n"), "" for a bad index.
 * @return strlen(out), 0 when it did not fit
 */
int vg_TJ_ZoneLine(const vg_tj_course_t *c, int i, char *out, int size);

/* ------------------------------------------------------------------ */
/* Hit tests and timer maths                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Does a player box (origin + mins / maxs) touch the zone?
 *        Touching counts (a shared face is a touch), so standing on
 *        the floor of a start zone is inside it.
 */
int vg_TJ_BoxTouch(const vg_tj_zone_t *z, const float org[3], const float mins[3], const float maxs[3]);

/**
 * @brief Swept test: the player box moves from p0 to p1 in a straight
 *        line. When it touches the zone anywhere on the way, *tIn is
 *        the fraction (0..1) where it first touches (0 when it touched
 *        at p0 already) and *tOut the fraction where it stops touching
 *        (1 when it still touches at p1). The slab method on the zone
 *        grown by the player box (Minkowski sum).
 * @return 1 when the zone is touched during the move
 */
int vg_TJ_SegmentHit(const vg_tj_zone_t *z, const float p0[3], const float p1[3], const float mins[3],
                     const float maxs[3], float *tIn, float *tOut);

/**
 * @brief The moment at fraction f between two command times, rounded to
 *        the nearest millisecond; f is clamped to 0..1 and t1 < t0 (a
 *        bad pair) gives t0.
 */
int vg_TJ_LerpTime(int t0, int t1, float f);

/**
 * @brief "m:ss.mmm" (or "h:mm:ss.mmm" from one hour on), "-:--.---"
 *        for a negative time.
 * @return strlen(out), 0 when out is too small (needs 16 bytes at most)
 */
int vg_TJ_FormatTime(int ms, char *out, int size);

/**
 * @brief A split difference "+0.123" / "-1:02.345" (sign always),
 *        "" for VG_TJ_NODIFF. Seconds without minutes under a minute.
 * @return strlen(out)
 */
int vg_TJ_FormatDiff(int ms, char *out, int size);

/* ------------------------------------------------------------------ */
/* Runs                                                               */
/* ------------------------------------------------------------------ */

#define VG_TJ_RUN_IDLE     0   /* not in the start zone, no timer          */
#define VG_TJ_RUN_ARMED    1   /* in the start zone: the timer starts on leaving */
#define VG_TJ_RUN_RUNNING  2   /* timer runs                               */

/* Events of vg_TJ_RunStep (bit flags). */
#define VG_TJ_EV_ARMED     1    /* entered the start zone                      */
#define VG_TJ_EV_CANCEL    2    /* a running run was given up (back at start)  */
#define VG_TJ_EV_START     4    /* left the start zone: the timer runs         */
#define VG_TJ_EV_CP        8    /* checkpoint(s) reached (see out->cps)        */
#define VG_TJ_EV_FINISH    16   /* finish reached with every needed checkpoint */
#define VG_TJ_EV_MISSED    32   /* finish touched but checkpoints are missing  */
#define VG_TJ_EV_IDLE      64   /* the start zone was left without a run (teleport) */

typedef struct
{
	int state;                    /* VG_TJ_RUN_*                                 */
	int start;                    /* command time the run started (ms)           */
	int cpMask;                   /* checkpoints reached, bit n-1                 */
	int cpTime[VG_TJ_MAX_CPS];    /* split of checkpoint n at [n-1], ms of the run */
	int inFinish;                 /* touching the finish at the last step        */
} vg_tj_run_t;

typedef struct
{
	int events;                   /* VG_TJ_EV_*                                  */
	int ncps;                     /* checkpoints reached in this step           */
	int cpNum[VG_TJ_MAX_CPS];     /* their numbers, in number order             */
	int cpSplit[VG_TJ_MAX_CPS];   /* their splits (ms since the start)          */
	int finishMs;                 /* FINISH: the time of the run                */
	int missing;                  /* MISSED: bit n-1 for each missing checkpoint */
} vg_tj_step_t;

/** @brief A fresh run (IDLE). */
void vg_TJ_RunReset(vg_tj_run_t *r);

/**
 * @brief Advance a player's run by one move (p0 at command time t0 to
 *        p1 at t1, player box mins / maxs).
 *          IDLE / ARMED: touching the start zone at p1 = ARMED; leaving
 *            it during the move = the run starts at the fraction where
 *            it was left (START).
 *          RUNNING: back inside the start zone = CANCEL + ARMED;
 *            checkpoints record their splits (cpOrder: only when every
 *            lower checkpoint of the course is reached); the finish
 *            ends the run (FINISH, state IDLE) when every checkpoint is
 *            reached or cpRequired is 0, else MISSED once per touch.
 *        A course without start or finish never runs a timer.
 * @return out->events
 */
int vg_TJ_RunStep(vg_tj_run_t *r, const vg_tj_course_t *c, const float p0[3], const float p1[3],
                  const float mins[3], const float maxs[3], int t0, int t1, int cpOrder, int cpRequired,
                  vg_tj_step_t *out);

/* ------------------------------------------------------------------ */
/* Save slots                                                         */
/* ------------------------------------------------------------------ */

typedef struct
{
	int   used;
	float origin[3];
	float angles[3];   /* view angles (pitch, yaw, roll) */
	int   ducked;      /* saved crouching (restored as crouching) */
} vg_tj_slot_t;

typedef struct
{
	vg_tj_slot_t s[VG_TJ_MAX_SLOTS];
	int          lastSave;   /* level time of the last /save, 0 = never */
	int          lastLoad;   /* level time of the last /load, 0 = never */
} vg_tj_saves_t;

/* Results of vg_TJ_Save / vg_TJ_Load. */
#define VG_TJ_SL_OK        0
#define VG_TJ_SL_OFF       1   /* saveslots 0: the feature is off     */
#define VG_TJ_SL_BADSLOT   2   /* slot number outside 1..slots        */
#define VG_TJ_SL_COOLDOWN  3   /* too soon after the last one (*wait) */
#define VG_TJ_SL_AIR       4   /* /save in the air with saveground 1  */
#define VG_TJ_SL_EMPTY     5   /* /load of a slot never saved         */

/** @brief Forget every slot and cooldown (spawn of a new player, map start). */
void vg_TJ_SavesClear(vg_tj_saves_t *s);

/**
 * @brief /save [slot]: slot is 1-based (0 = slot 1). Checks, in this
 *        order: the feature (slots > 0), the slot number, the cooldown
 *        (now - lastSave < cooldown ms: *wait = ms left), the ground.
 * @return VG_TJ_SL_*
 */
int vg_TJ_Save(vg_tj_saves_t *s, int slot, int slots, int now, int cooldown, int onGround, int needGround,
               const float origin[3], const float angles[3], int ducked, int *wait);

/**
 * @brief /load [slot]: same checks (feature, slot, cooldown on
 *        lastLoad, slot used), then *out is the saved spot.
 * @return VG_TJ_SL_*
 */
int vg_TJ_Load(vg_tj_saves_t *s, int slot, int slots, int now, int cooldown, vg_tj_slot_t *out, int *wait);

/* ------------------------------------------------------------------ */
/* Records                                                            */
/* ------------------------------------------------------------------ */

typedef struct
{
	char id[VG_TJ_ID_LEN + 1];       /* guid_sha256 (hex)                     */
	char name[VG_TJ_NAME_LEN + 1];   /* the name at the time of the record    */
	int  ms;                         /* the time                              */
	int  date;                       /* Unix seconds                          */
	int  ncp;                        /* checkpoints of the course then        */
	int  cp[VG_TJ_MAX_CPS];          /* split of checkpoint n at [n-1], -1 = none */
} vg_tj_rec_t;

/** The best time of every player of one course, sorted by time. */
typedef struct
{
	vg_tj_rec_t  r[VG_TJ_MAX_RECORDS];
	int          n;
	unsigned int hash;   /* course hash the table belongs to */
} vg_tj_table_t;

/* vg_TJ_RecSubmit result flags. */
#define VG_TJ_REC_PB       1   /* a new personal best (also the first time) */
#define VG_TJ_REC_SERVER   2   /* a new server record (best of the table)   */
#define VG_TJ_REC_STORED   4   /* the table changed (write the file)        */

/** @brief An empty table for a course hash. */
void vg_TJ_TableClear(vg_tj_table_t *t, unsigned int hash);

/** @brief Index of a player's record, -1 when he has none. */
int vg_TJ_RecFind(const vg_tj_table_t *t, const char *id);

/**
 * @brief Make a player name safe for the file and for quoted server
 *        commands: control characters, '"', '\\', ';' and '%' become
 *        '_' (colour codes stay), cut to VG_TJ_NAME_LEN, "" -> "?".
 */
void vg_TJ_CleanName(const char *in, char *out, int size);

/**
 * @brief A finished run. Keeps one record per id, sorted by time
 *        (equal times: the older record stays ahead). A full table
 *        drops its slowest record for a faster one.
 * @param id      a player id (hex digits, 1..VG_TJ_ID_LEN); an empty or
 *                malformed id is never stored (bots, clients without
 *                cl_guid): the flags then only say whether the time
 *                would have been a server record
 * @param prevPb  receives the player's old best (VG_TJ_NOTIME = none)
 * @param prevSr  receives the old server record (VG_TJ_NOTIME = none)
 * @param rank    receives the 1-based rank afterwards (0 = not stored)
 * @return VG_TJ_REC_* flags
 */
int vg_TJ_RecSubmit(vg_tj_table_t *t, const char *id, const char *name, int ms, int date, int ncp, const int *cp,
                    int *prevPb, int *prevSr, int *rank);

/**
 * @brief The file header (two lines with "\n"):
 *          // VanguardMod Trickjump records (vgtjr 1)
 *          course <hash>
 * @return strlen(out), 0 when it did not fit
 */
int vg_TJ_RecHeader(const vg_tj_table_t *t, char *out, int size);

/**
 * @brief One record line with "\n":
 *          rec <ms> <date> <ncp> <cp1> .. <cpN> <id> <name>
 *        The name is the rest of the line (it may contain blanks).
 * @return strlen(out), 0 when it did not fit or i is bad
 */
int vg_TJ_RecLine(const vg_tj_table_t *t, int i, char *out, int size);

/**
 * @brief Read a records file into t. A "course" line with another hash
 *        than t->hash makes the whole file foreign (*foreign = 1,
 *        nothing loaded): the file belongs to other zones. Malformed
 *        lines are skipped (*bad), duplicates of one id keep the best.
 * @return number of records loaded
 */
int vg_TJ_RecParse(const char *text, vg_tj_table_t *t, int *bad, int *foreign);

/* ------------------------------------------------------------------ */
/* Configstring ("vgt")                                               */
/* ------------------------------------------------------------------ */

/**
 * The Trickjump part of CS_VG_FUN. Five integers separated by blanks:
 *   "<zver> <ready> <ncps> <markers> <stamina> <ghost>"
 *   zver     zone version: changes whenever the zones change, so cgame
 *            asks for the zone list again ("vg_tj_sync")
 *   ready    1: the course has a start and a finish
 *   ncps     checkpoints of the course (0..VG_TJ_MAX_CPS)
 *   markers  1: draw the zone outlines
 *   stamina  1: unlimited sprint (bg_pmove.c predicts it from here)
 *   ghost    1: no collision between players (the same)
 * Only digits and blanks: nothing that could break the info string.
 */
typedef struct
{
	int zver;
	int ready;
	int ncps;
	int markers;
	int stamina;
	int ghost;
} vg_tj_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_TJ_PackCS(char *out, int size, const vg_tj_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_TJ_UnpackCS(const char *in, vg_tj_cs_t *s);

/**
 * @brief bg_pmove.c: 1 when a "vgt" value says unlimited sprint. Both
 *        sides decode the same value (cgame from CS_VG_FUN, qagame from
 *        what it is about to publish), so the prediction matches.
 */
int vg_TJ_PmNoFatigue(const char *packed);

/** @brief The same for "players do not block each other". */
int vg_TJ_PmGhost(const char *packed);

#endif /* VANGUARD_GAME_BG_VG_TRICKJUMP_H */
