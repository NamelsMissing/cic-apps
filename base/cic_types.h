/* cic_types.h: gemeinsame Grundtypen. Einfaches C (gcc 3.3.5 tauglich), kein Gleitkomma. */
#ifndef CIC_TYPES_H
#define CIC_TYPES_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef short s16;
typedef int s32;

#define CIC_W 1280
#define CIC_H 480

#define ARRAY_N(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
#define IMIN(a, b) ((a) < (b) ? (a) : (b))
#define IMAX(a, b) ((a) > (b) ? (a) : (b))
#define IABS(a) ((a) < 0 ? -(a) : (a))

#endif
