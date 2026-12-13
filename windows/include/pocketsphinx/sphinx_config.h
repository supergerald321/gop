#ifndef GOP_WINDOWS_SPHINX_CONFIG_H
#define GOP_WINDOWS_SPHINX_CONFIG_H

/* MSVC uses 32-bit long on both Win32 and x64. */
#define DEFAULT_RADIX 12
#define HAVE_STDINT_H 1
#define HAVE_LONG_LONG 1
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8

#endif
