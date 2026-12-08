/// @file

#include "c3.h"

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#  error "c3_memcmp() assumes a little-endian host"
#endif

/* c3_memcmp(): memcmp(), a word at a time.
**
**   eight bytes at a time are loaded as native words and compared for
**   equality. where two differ, both are byte-swapped, so that the first
**   byte in memory is the most significant and comparing them as numbers
**   orders them as their bytes. this file is built with -fno-builtin,
**   so the loops are not turned back into a call to memcmp().
*/
__attribute__((no_builtin))
c3_i
c3_memcmp(const void* lef_v, const void* rit_v, size_t len_i)
{
  const c3_y* lef_y = lef_v;
  const c3_y* rit_y = rit_v;

  while ( len_i >= 8 ) {
    c3_d lef_d, rit_d;

    __builtin_memcpy(&lef_d, lef_y, 8);
    __builtin_memcpy(&rit_d, rit_y, 8);

    if ( lef_d != rit_d ) {
      lef_d = __builtin_bswap64(lef_d);
      rit_d = __builtin_bswap64(rit_d);
      return ( lef_d < rit_d ) ? -1 : 1;
    }

    lef_y += 8;
    rit_y += 8;
    len_i -= 8;
  }

  for ( ; len_i; len_i--, lef_y++, rit_y++ ) {
    if ( *lef_y != *rit_y ) {
      return (c3_i)*lef_y - (c3_i)*rit_y;
    }
  }

  return 0;
}

#ifdef C3_MEMCMP_OVERRIDE
/* memcmp(): c3_memcmp(), in place of the C library's.
**
**   built for musl targets, where memcmp() (musl's, and compiler_rt's,
**   which is weak) compares a byte at a time. a strong definition here
**   wins the static link.
*/
c3_i
memcmp(const void* lef_v, const void* rit_v, size_t len_i)
  __attribute__((alias("c3_memcmp")));
#endif
