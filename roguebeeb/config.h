/* config.h - Rogue 5.4.4 settings for the beebcurses builds
 * (PC test build and BBC Micro / PiTubeDirect Native ARM build).
 * Replaces the one ./configure made.
 */

#define ALLSCORES 1
#define NUMNAME "Ten"
#define NUMSCORES 10
#define MASTER /**/                 /* wizard mode available (needs the password) */

/* File names: DFS/MMFS allows 7 characters and no dots */
#ifdef BEEB
#define SCOREFILE "SCORES"
extern char beeb_savename[];      /* ROGSAVE or ROGHARD, set in beebstart.c */
#define SAVENAME  beeb_savename
#else
#define SCOREFILE "rogue.scr"
#define SAVENAME  "rogue.save"
#endif

#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_FCNTL_H 1
#define HAVE_LIMITS_H 1
#define HAVE_MEMSET 1
#define HAVE_STRCHR 1
#define HAVE_STRERROR 1
#define HAVE_VPRINTF 1
#define STDC_HEADERS 1
#define RETSIGTYPE void

#define PACKAGE_BUGREPORT "yendor@rogueforge.net"
#define PACKAGE_NAME "Rogue"
#define PACKAGE_STRING "Rogue 5.4.4"
#define PACKAGE_TARNAME "rogue"
#define PACKAGE_URL ""
#define PACKAGE_VERSION "5.4.4"
