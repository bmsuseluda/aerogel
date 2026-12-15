/* config.h -- hand-written for the Aerogel MP3 overlay (not from configure).
 * The fixed-point model (FPM_ARM on the target, FPM_64BIT on the host) comes
 * from the Makefile / host build line. */
#ifndef AEROGEL_LIBMAD_CONFIG_H
#define AEROGEL_LIBMAD_CONFIG_H

#define HAVE_LIMITS_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define STDC_HEADERS 1
#define NDEBUG 1

#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8

#define PACKAGE "libmad"
#define VERSION "0.15.1b"

#endif
