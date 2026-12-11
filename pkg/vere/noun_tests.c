/// @file

#include "noun.h"
#include "ivory.h"
#include "ur/ur.h"
#include "vere.h"

#define TRUE 1
#define FALSE 0

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 20);
  u3m_pave(c3y);
}

/* _test_u3r_chop: "extract bit slices from atom"
*/
static c3_i
_test_u3r_chop()
{
  c3_i  ret_i = 1;
  c3_w  dst_w = 0;
  u3_atom src = 0b11011;

  //  bloq 0
  //
  {
    //  read 1 bit from pos=0 (far right)
    //
    dst_w = 0;
    u3r_chop(0, 0, 1, 0, &dst_w, src);
    if ( 0x1 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 0, 0\r\n");
      ret_i = 0;
    }

    //  read 1 bit from pos=1
    //
    dst_w = 0;
    u3r_chop(0, 1, 1, 0, &dst_w, src);
    if ( 0x1 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 0, 1\r\n");
      ret_i = 0;
    }

    //  read 1 bit from pos=2
    //
    dst_w = 0;
    u3r_chop(0, 2, 1, 0, &dst_w, src);
    if ( 0x0 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 0, 2\r\n");
      ret_i = 0;
    }

    //  read 4 x 1 bit bloq from pos=0
    //
    dst_w = 0;
    u3r_chop(0, 0, 4, 0, &dst_w, src);
    if ( 0b1011 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 0, 3\r\n");
      ret_i = 0;
    }

    //  read 4 x 1 bit bloq from pos=0 into offset 1
    //
    dst_w = 0;
    u3r_chop(0, 0, 4, 1, &dst_w, src);
    if ( 0b10110 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 0, 4\r\n");
      ret_i = 0;
    }
  }

  //  bloq 1
  //
  {
    //  read 2 bit from pos=0 (far right)
    //
    dst_w = 0;
    u3r_chop(1, 0, 1, 0, &dst_w, src);
    if ( 0b11 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 1, 0\r\n");
      ret_i = 0;
    }

    //  read 2 bit from pos=1
    //
    dst_w = 0;
    u3r_chop(1, 1, 1, 0, &dst_w, src);
    if ( 0b10 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 1, 1\r\n");
      ret_i = 0;
    }

    // read 2 bit from pos=2 (2 bloq over)
    dst_w = 0;
    u3r_chop(1, 2, 1, 0, &dst_w, src);
    if ( 0b01 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 1, 2\r\n");
      ret_i = 0;
    }
  }

  //  bloq 3
  {
    dst_w = 0;
    u3r_chop(3, 0, 1, 0, &dst_w, src);
    if ( 0b11011 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: bloq 3, 0\r\n");
      ret_i = 0;
    }
  }

  //  read 1,8,16 bit bloqs from an indirect atom
  //
  {
    src = u3i_string("abcdefghij");

    //  1 bit pos=0 (far right)
    //
    dst_w = 0;
    u3r_chop(0, 0, 1, 0, &dst_w, src);
    if ( 0b1 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: indirect 0\r\n");
      ret_i = 0;
    }

    //  8 bits pos=0
    //
    dst_w = 0;
    u3r_chop(0, 0, 8, 0, &dst_w, src);
    if ( 0b1100001 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: indirect 1\r\n");
      ret_i = 0;
    }

    //  1 byte pos=0
    //
    dst_w = 0;
    u3r_chop(3, 0, 1, 0, &dst_w, src);
    if ( 0b1100001 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: indirect 2\r\n");
      ret_i = 0;
    }

    //  1 short pos=0
    //
    dst_w = 0;
    u3r_chop(4, 0, 1, 0, &dst_w, src);
    if ( 0b0110001001100001 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: indirect 3\r\n");
      ret_i = 0;
    }

    u3z(src);
  }

  {
    c3_y inp_y[8] = { 0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7 };
    src = u3i_bytes(8, inp_y);

    c3_w dst_w = 0;
    u3r_chop(0, 0, (u3a_word_bits - 1), 0, &dst_w, src);
#ifdef VERE64
    if ( dst_w != 0x0706050403020100ULL ) {
#else
    if ( dst_w != 0x3020100 ) {
#endif
      fprintf(stderr, "test: u3r_chop: indirect 4\r\n");
      ret_i = 0;
    }

    u3z(src);
  }

  {
    c3_y inp_y[8] = { 0x0, 0x0, 0x0, 0xaa, 0xff, 0x0, 0x0, 0x0 };
    src = u3i_bytes(8, (c3_y*)inp_y);

    dst_w = 0;
    u3r_chop(0, 24, 16, 0, &dst_w, src);
    if ( 0b1111111110101010 != dst_w ) {
      fprintf(stderr, "test: u3r_chop: indirect 5\r\n");
      ret_i = 0;
    }

    u3z(src);
  }

  // 32-bit and 64-bit boundary tests
  //
#ifdef VERE64
  // 64-bit: test direct/indirect boundary at 0x7fffffffffffffff and 0x8000000000000000
  {
    // 8 bytes, all bits set except top bit (should be direct)
    c3_y max_direct_y[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
    src = u3i_bytes(8, max_direct_y);
    dst_w = 0;
    u3r_chop(3, 0, 8, 0, &dst_w, src);
    if (0 != memcmp(&dst_w, max_direct_y, 8)) {
      fprintf(stderr, "test: u3r_chop: 64-bit max direct boundary\n");
      ret_i = 0;
    }
    u3z(src);

    // 8 bytes, top bit set (should be indirect)
    c3_y min_indirect_y[8] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80 };
    src = u3i_bytes(8, min_indirect_y);
    dst_w = 0;
    u3r_chop(3, 0, 8, 0, &dst_w, src);
    if (0 != memcmp(&dst_w, min_indirect_y, 8)) {
      fprintf(stderr, "test: u3r_chop: 64-bit min indirect boundary\n");
      ret_i = 0;
    }
    u3z(src);
  }
#else
  // 32-bit: test direct/indirect boundary at 0x7fffffff and 0x80000000
  {
    // 4 bytes, all bits set except top bit (should be direct)
    c3_y max_direct_y[4] = { 0xff, 0xff, 0xff, 0x7f };
    src = u3i_bytes(4, max_direct_y);
    dst_w = 0;
    u3r_chop(3, 0, 4, 0, &dst_w, src);
    if (0 != memcmp(&dst_w, max_direct_y, 4)) {
      fprintf(stderr, "test: u3r_chop: 32-bit max direct boundary\n");
      ret_i = 0;
    }
    u3z(src);

    // 4 bytes, top bit set (should be indirect)
    c3_y min_indirect_y[4] = { 0x00, 0x00, 0x00, 0x80 };
    src = u3i_bytes(4, min_indirect_y);
    dst_w = 0;
    u3r_chop(3, 0, 4, 0, &dst_w, src);
    if (0 != memcmp(&dst_w, min_indirect_y, 4)) {
      fprintf(stderr, "test: u3r_chop: 32-bit min indirect boundary\n");
      ret_i = 0;
    }
    u3z(src);
  }
#endif

  return ret_i;
}

/* _test_chop_slow(): "golden master" for chop tests (formerly u3r_chop())
*/
void
_test_chop_slow(c3_g    met_g,
                c3_w    fum_w,
                c3_w    wid_w,
                c3_w    tou_w,
                c3_w*   dst_w,
                c3_w    len_w,
                c3_w*   buf_w)
{
  c3_w  i_w;

  if ( met_g < u3a_word_bits_log ) {
    c3_w san_w = (1 << met_g);
    c3_w mek_w = ((1 << san_w) - 1);
    c3_w baf_w = (fum_w << met_g);
    c3_w bat_w = (tou_w << met_g);

    // XX: efficiency: poor.  Iterate by words.
    //
    for ( i_w = 0; i_w < wid_w; i_w++ ) {
      c3_w waf_w = (baf_w >> u3a_word_bits_log);
      c3_g raf_g = (baf_w & (u3a_word_bits - 1));
      c3_w wat_w = (bat_w >> u3a_word_bits_log);
      c3_g rat_g = (bat_w & (u3a_word_bits - 1));
      c3_w hop_w;

      hop_w = (waf_w >= len_w) ? 0 : buf_w[waf_w];
      hop_w = (hop_w >> raf_g) & mek_w;

      dst_w[wat_w] ^= (hop_w << rat_g);

      baf_w += san_w;
      bat_w += san_w;
    }
  }
  else {
    c3_g hut_g = (met_g - u3a_word_bits_log);
    c3_w san_w = (1 << hut_g);
    c3_w j_w;

    for ( i_w = 0; i_w < wid_w; i_w++ ) {
      c3_w wuf_w = (fum_w + i_w) << hut_g;
      c3_w wut_w = (tou_w + i_w) << hut_g;

      for ( j_w = 0; j_w < san_w; j_w++ ) {
        dst_w[wut_w + j_w] ^=
            ((wuf_w + j_w) >= len_w)
              ? 0
              : buf_w[wuf_w + j_w];
      }
    }
  }
}

/* _test_chop_smol(): test permuations of chop from bloq 0-4
*/
static c3_i
_test_chop_smol(c3_c* cap_c, c3_y val_y)
{
  c3_i ret_i = 1;
  c3_g met_g;
  c3_w fum_w, wid_w, tou_w;
  c3_w len_w = 34;  //  (rsh [0 5] (mul 2 (mul 34 (bex 4))))
  c3_w src_w[len_w];
  c3_w   a_w[len_w];
  c3_w   b_w[len_w];

  memset(src_w, val_y, len_w * sizeof(c3_w));

  for ( met_g = 0; met_g < 5; met_g++ ) {
    for ( fum_w = 0; fum_w <= len_w; fum_w++ ) {
      for ( wid_w = 0; wid_w <= len_w; wid_w++ ) {
        for ( tou_w = 0; tou_w <= len_w; tou_w++ ) {
          memset(a_w, 0, len_w * sizeof(c3_w));
          memset(b_w, 0, len_w * sizeof(c3_w));
          u3r_chop_words(met_g, fum_w, wid_w, tou_w, a_w, len_w, src_w);
          _test_chop_slow(met_g, fum_w, wid_w, tou_w, b_w, len_w, src_w);

          if ( 0 != memcmp(a_w, b_w, len_w * sizeof(c3_w)) ) {
            c3_g sif_g = 5 - met_g;
            c3_w mas_w = (1 << met_g) - 1;
            c3_w out_w = tou_w >> sif_g;
            c3_w max_w = out_w + !!(fum_w & mas_w)
                       + (wid_w >> sif_g) + !!(wid_w & mas_w);

            fprintf(stderr, "%s (0x%x): met_g=%u fum_w=%" PRIc3_w " wid_w=%" PRIc3_w " tou_w=%" PRIc3_w "\r\n",
                            cap_c, val_y,
                            met_g, fum_w, wid_w, tou_w);


            fprintf(stderr, "%" PRIc3_w "-%" PRIc3_w ": ", out_w, max_w - 1);
            for ( ; out_w < max_w; out_w++ ) {
              fprintf(stderr, "[0x%" PRIxc3_w " 0x%" PRIxc3_w "] ", a_w[out_w], b_w[out_w]);
            }
            fprintf(stderr, "\r\n");
            ret_i = 0;
          }
        }
      }
    }
  }

  // architecture boundary tests for direct/indirect atom
#ifdef VERE64
  {
    // 64-bit: test at 0x7fffffffffffffff and 0x8000000000000000
    c3_y max_direct_y[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
    u3_atom src = u3i_bytes(8, max_direct_y);
    c3_w dst = 0;
    u3r_chop(3, 0, 8, 0, &dst, src);
    if (0 != memcmp(&dst, max_direct_y, 8)) {
      fprintf(stderr, "test: _test_chop_smol: 64-bit max direct boundary\n");
      ret_i = 0;
    }
    u3z(src);

    c3_y min_indirect_y[8] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80 };
    src = u3i_bytes(8, min_indirect_y);
    dst = 0;
    u3r_chop(3, 0, 8, 0, &dst, src);
    if (0 != memcmp(&dst, min_indirect_y, 8)) {
      fprintf(stderr, "test: _test_chop_smol: 64-bit min indirect boundary\n");
      ret_i = 0;
    }
    u3z(src);
  }
#else
  {
    // 32-bit: test at 0x7fffffff and 0x80000000
    c3_y max_direct_y[4] = { 0xff, 0xff, 0xff, 0x7f };
    u3_atom src = u3i_bytes(4, max_direct_y);
    c3_w dst = 0;
    u3r_chop(3, 0, 4, 0, &dst, src);
    if (0 != memcmp(&dst, max_direct_y, 4)) {
      fprintf(stderr, "test: _test_chop_smol: 32-bit max direct boundary\n");
      ret_i = 0;
    }
    u3z(src);

    c3_y min_indirect_y[4] = { 0x00, 0x00, 0x00, 0x80 };
    src = u3i_bytes(4, min_indirect_y);
    dst = 0;
    u3r_chop(3, 0, 4, 0, &dst, src);
    if (0 != memcmp(&dst, min_indirect_y, 4)) {
      fprintf(stderr, "test: _test_chop_smol: 32-bit min indirect boundary\n");
      ret_i = 0;
    }
    u3z(src);
  }
#endif

  return ret_i;
}

/* _test_chop_huge(): test permuations of chop from bloq 5+
*/
static c3_i
_test_chop_huge(c3_c* cap_c, c3_y val_y)
{
  c3_i ret_i = 1;
  c3_g met_g;
  c3_w fum_w, wid_w, tou_w;
  c3_w len_w = 192;  //   (rsh [0 5] (mul 2 (mul 3 (bex 10))))
  c3_w src_w[len_w];
  c3_w   a_w[len_w];
  c3_w   b_w[len_w];

  memset(src_w, val_y, len_w * sizeof(c3_w));

  for ( met_g = u3a_word_bits_log; met_g <= 10; met_g++ ) {
    for ( fum_w = 0; fum_w <= 3; fum_w++ ) {
      for ( wid_w = 0; wid_w <= 2; wid_w++ ) {
        for ( tou_w = 0; tou_w <= 1; tou_w++ ) {
          memset(a_w, 0, len_w * sizeof(c3_w));
          memset(b_w, 0, len_w * sizeof(c3_w));
          u3r_chop_words(met_g, fum_w, wid_w, tou_w, a_w, len_w, src_w);
          _test_chop_slow(met_g, fum_w, wid_w, tou_w, b_w, len_w, src_w);

          if ( 0 != memcmp(a_w, b_w, len_w * sizeof(c3_w)) ) {
            c3_g sif_g = met_g - u3a_word_bits_log;
            c3_w mas_w = (1 << met_g) - 1;
            c3_w out_w = tou_w << sif_g;
            c3_w max_w = out_w + !!(fum_w & mas_w)
                       + (wid_w << sif_g) + !!(wid_w & mas_w);

            fprintf(stderr, "%s (0x%x): met_g=%u fum_w=%" PRIc3_w " wid_w=%" PRIc3_w " tou_w=%" PRIc3_w "\r\n",
                            cap_c, val_y,
                            met_g, fum_w, wid_w, tou_w);


            fprintf(stderr, "%" PRIc3_w "-%" PRIc3_w ": ", out_w, max_w - 1);
            for ( ; out_w < max_w; out_w++ ) {
              fprintf(stderr, "[0x%" PRIxc3_w " 0x%" PRIxc3_w "] ", a_w[out_w], b_w[out_w]);
            }
            fprintf(stderr, "\r\n");
            ret_i = 0;
          }
        }
      }
    }
  }

  return ret_i;
}

/* _test_chop_rng(): xorshift64, a fixed sequence.
*/
static c3_d
_test_chop_rng(c3_d* sed_d)
{
  c3_d x_d = *sed_d;
  x_d ^= x_d << 13;
  x_d ^= x_d >> 7;
  x_d ^= x_d << 17;
  return *sed_d = x_d;
}

/* _test_chop_bit(): bit [i_d] of [buf_w] ([len_w] words), zero past the end.
*/
static c3_w
_test_chop_bit(const c3_w* buf_w, c3_w len_w, c3_d i_d)
{
  c3_d wor_d = i_d >> u3a_word_bits_log;
  return ( wor_d >= len_w )
         ? 0
         : (buf_w[wor_d] >> (i_d & (u3a_word_bits - 1))) & 1;
}

#define CHOP_DST 24  //  destination words, guards included

/* _test_chop_one(): one case of u3r_chop_words() (or of u3r_chop() on
**                   [src], when it isn't u3_none) against a bit-by-bit
**                   copy, into a random destination: the span is set,
**                   every bit outside it checked to be left alone.
*/
static c3_i
_test_chop_one(c3_d*   sed_d,
               c3_g    met_g,
               c3_w    fum_w,
               c3_w    wid_w,
               c3_w    tou_w,
               c3_w    len_w,
               const c3_w* src_w,
               u3_weak src)
{
  c3_w a_w[CHOP_DST], b_w[CHOP_DST];
  c3_d tou_d = (c3_d)tou_w << met_g;
  c3_d wid_d = (c3_d)wid_w << met_g;
  c3_d i_d;

  //  one guard word below the destination, some above
  //
  for ( i_d = 0; i_d < CHOP_DST; i_d++ ) {
    a_w[i_d] = (c3_w)_test_chop_rng(sed_d);
  }

  u3_assert( (u3a_word_bits + tou_d + wid_d)
             <= ((c3_d)(CHOP_DST - 1) << u3a_word_bits_log) );

  memcpy(b_w, a_w, sizeof(a_w));

  for ( i_d = 0; i_d < wid_d; i_d++ ) {
    c3_d j_d = u3a_word_bits + tou_d + i_d;
    c3_w*  b = &b_w[j_d >> u3a_word_bits_log];
    c3_g   o = j_d & (u3a_word_bits - 1);
    //  a position whose bits overflow is past any end
    //
    unsigned __int128 pos_x = ((unsigned __int128)fum_w << met_g) + i_d;
    c3_w bit_w = ( pos_x >> 64 )
                 ? 0
                 : _test_chop_bit(src_w, len_w, (c3_d)pos_x);

    *b = (*b & ~((c3_w)1 << o)) | (bit_w << o);
  }

  if ( u3_none == src ) {
    u3r_chop_words(met_g, fum_w, wid_w, tou_w, a_w + 1, len_w, src_w);
  }
  else {
    u3r_chop(met_g, fum_w, wid_w, tou_w, a_w + 1, src);
  }

  if ( 0 != memcmp(a_w, b_w, sizeof(a_w)) ) {
    fprintf(stderr, "test: chop %s: met_g=%u fum_w=%" PRIc3_w
                    " wid_w=%" PRIc3_w " tou_w=%" PRIc3_w " len_w=%" PRIc3_w "\r\n",
                    ( u3_none == src ) ? "words" : "atom",
                    met_g, fum_w, wid_w, tou_w, len_w);
    return 0;
  }

  return 1;
}

/* _test_chop_rand(): u3r_chop_words() and u3r_chop() against a
**                    bit-by-bit copy, over random sources, every bloq
**                    up to four words, and positions past the end.
*/
static c3_i
_test_chop_rand(void)
{
  c3_i ret_i = 1;
  c3_d sed_d = 0x9e3779b97f4a7c15ULL;
  c3_w src_w[6];
  c3_w i_w;

  for ( i_w = 0; i_w < 200000; i_w++ ) {
    c3_g met_g = _test_chop_rng(&sed_d) % (u3a_word_bits_log + 3);
    c3_w len_w = _test_chop_rng(&sed_d) % 7;
    c3_w bon_w = ( met_g < u3a_word_bits_log )
                 ? (len_w << (u3a_word_bits_log - met_g))
                 : (len_w >> (met_g - u3a_word_bits_log));
    //  destination room, in bits, for [tou_w + wid_w] bloqs
    //
    c3_d max_d = (c3_d)(CHOP_DST - 2) << u3a_word_bits_log;
    c3_d bot_d = max_d >> met_g;
    c3_w tou_w, wid_w, fum_w, j_w;

    for ( j_w = 0; j_w < 6; j_w++ ) {
      src_w[j_w] = (c3_w)_test_chop_rng(&sed_d);
      //  sparse and dense words too
      //
      switch ( _test_chop_rng(&sed_d) & 3 ) {
        case 0: src_w[j_w] = 0; break;
        case 1: src_w[j_w] = ~(c3_w)0; break;
        default: break;
      }
    }

    tou_w = _test_chop_rng(&sed_d) % (bot_d + 1);
    wid_w = _test_chop_rng(&sed_d) % (bot_d - tou_w + 1);
    fum_w = _test_chop_rng(&sed_d) % (bon_w + 3);

    //  far past the end, where a position's bits overflow
    //
    if ( 0 == (i_w & 63) ) {
      fum_w = ~(c3_w)0 - (c3_w)(_test_chop_rng(&sed_d) % 4);
    }

    ret_i &= _test_chop_one(&sed_d, met_g, fum_w, wid_w, tou_w,
                            len_w, src_w, u3_none);

    //  a direct atom through u3r_chop()
    //
    {
      u3_atom src = src_w[0] & (~(c3_w)0 >> 1);
      ret_i &= _test_chop_one(&sed_d, met_g, fum_w, wid_w, tou_w,
                              src ? 1 : 0, &src, src);
    }

    //  an indirect one
    //
    if ( len_w && (src_w[len_w - 1] >> (u3a_word_bits - 1)) ) {
      u3_atom src = u3i_words(len_w, src_w);
      ret_i &= _test_chop_one(&sed_d, met_g, fum_w, wid_w, tou_w,
                              len_w, src_w, src);
      u3z(src);
    }
  }

  return ret_i;
}

/* _test_slab_bare(): a bare slab written bloq by bloq mints the atom of
**                    those bloqs, whatever its memory held before.
*/
static c3_i
_test_slab_bare(void)
{
  c3_i ret_i = 1;
  c3_d sed_d = 0x2545f4914f6cdd1dULL;
  c3_w src_w[4];
  c3_g met_g;
  c3_w len_w, i_w;

  for ( i_w = 0; i_w < 4; i_w++ ) {
    src_w[i_w] = (c3_w)_test_chop_rng(&sed_d) | ((c3_w)1 << (u3a_word_bits - 1));
  }

  u3_atom src = u3i_words(4, src_w);

  for ( met_g = 0; met_g <= u3a_word_bits_log + 1; met_g++ ) {
    c3_w max_w = ( met_g <= u3a_word_bits_log )
                 ? (4 << (u3a_word_bits_log - met_g))
                 : 2;

    for ( len_w = 0; len_w <= max_w; len_w++ ) {
      c3_w     exp_w[4] = {0};
      c3_d     bit_d = (c3_d)len_w << met_g;
      u3i_slab sab_u;
      u3_atom  pro, exp;
      c3_d     j_d;

      //  leave garbage where the slab will be
      //
      {
        u3i_slab dir_u;
        u3i_slab_init(&dir_u, u3a_word_bits_log, 8);
        memset(dir_u.buf_w, 0xff, 8 * sizeof(c3_w));
        u3i_slab_free(&dir_u);
      }

      u3i_slab_bare(&sab_u, met_g, len_w);

      for ( j_d = 0; j_d < len_w; j_d++ ) {
        u3r_chop(met_g, j_d, 1, j_d, sab_u.buf_w, src);
      }

      pro = u3i_slab_mint(&sab_u);

      for ( j_d = 0; j_d < bit_d; j_d++ ) {
        exp_w[j_d >> u3a_word_bits_log] |=
          _test_chop_bit(src_w, 4, j_d) << (j_d & (u3a_word_bits - 1));
      }

      exp = u3i_words(4, exp_w);

      if ( c3n == u3r_sing(exp, pro) ) {
        fprintf(stderr, "test: slab bare: met_g=%u len_w=%" PRIc3_w "\r\n",
                        met_g, len_w);
        ret_i = 0;
      }

      u3z(pro);
      u3z(exp);
    }
  }

  u3z(src);
  return ret_i;
}

/* _test_chop(): bit slices
*/
static c3_i
_test_chop()
{
  return _test_u3r_chop()
       & _test_chop_rand()
       & _test_slab_bare()
       & _test_chop_smol("chop smol zeros", 0x0)
       & _test_chop_smol("chop smol ones", 0xff)
       & _test_chop_smol("chop smol alt 1", 0xaa)
       & _test_chop_smol("chop smol alt 2", 0x55)
       & _test_chop_huge("chop huge zeros", 0x0)
       & _test_chop_huge("chop huge ones", 0xff)
       & _test_chop_huge("chop huge alt 1", 0xaa)
       & _test_chop_huge("chop huge alt 2", 0x55)
      ;
}

/* _util_rand_string(): dynamically allocated len_w random string
*/
static c3_y*
_util_rand_string(c3_w len_w)
{
  c3_c* choice_c =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  c3_w choice_len_w = strlen(choice_c);

  c3_y* out_y = c3_malloc(len_w + 1);

  c3_w i_w;
  for (i_w = 0; i_w < len_w; i_w ++){
    out_y[i_w] = choice_c[ (c3_w) rand() % choice_len_w ];
  }
  out_y[i_w] = 0;

  return out_y;
}

/* _test_noun_bits_helper():
*/
static void
_test_noun_bits_helper(u3_noun a, int direct_o,
                                  int indirect_o,
                                  int indirect_atom_o,
                                  int cell_o)
{
#if 0
  printf("=========== %u\n", a);
  printf("    31 bit  %u\n", a & ( ((c3_w)1) << 31));
  printf("    30 bit  %u\n", a & ( ((c3_w)1) << 30));
  printf("    dir     %x\n", c3y == u3a_is_cat(a));
  printf("    ind     %x\n", c3y == u3a_is_dog(a));
  printf("  i cell    %x\n", c3y == u3a_is_cell(a));
  printf("  i atom    %x\n", c3y == u3a_is_pug(a));
#endif

  if ( direct_o != (c3y == u3a_is_cat(a)) ) {
    printf("*** _test_noun_bits_one() fail: u3a_is_direct\r\n");
  }

  if ( indirect_o != (c3y == u3a_is_dog(a)) ) {
    printf("*** fail-2 u3a_is_indirect %d\r\n", c3n == u3a_is_cat(a));
  }

  if ( cell_o != (c3y == u3a_is_cell(a)) ) {
    printf("*** fail-4 u3a_is_cell\r\n");
  }

  if ( indirect_atom_o != (c3y == u3a_is_pug(a)) ) {
    printf("*** fail-3 u3a_is_indirect_atom\r\n");
  }
}

/* _test_noun_bits_set(): allocate.h level 1a
*/
static void
_test_noun_bits_set()
{
  u3_noun a = 1;

  // flip indirect bit on
  a |= ((c3_w)1 << (u3a_word_bits - 1));
  if ( c3n == u3a_is_dog(a) ) {
    printf("*** fail-5a turn indirect bit on\r\n");
  }

  if ( c3y == u3a_is_cell(a) ) {
    printf("*** fail-5b turn indirect bit on\r\n");
  }

  if ( c3n == u3a_is_pug(a) ) {
    printf("*** fail-5c turn indirect bit on\r\n");
  }

  // flip all bits off
  a = u3a_to_off(a);

  if ( c3y == u3a_is_dog(a) ) {
    printf("*** fail-5d turn indirect bit off\r\n");
  }

  if ( c3y == u3a_is_cell(a) ) {
    printf("*** fail-5e turn indirect bit on\r\n");
  }

  if ( c3y == u3a_is_pug(a)) {
    printf("*** fail-5f turn indirect bit on\r\n");
  }

  // flip indirect & cell bit on
  a = u3a_to_pom(a);

  if ( c3n == u3a_is_dog(a) ) {
    printf("*** fail-5g turn indirect bit on\r\n");
  }

  if ( c3n == u3a_is_cell(a) ) {
    printf("*** fail-5h turn indirect bit on\r\n");
  }

  if ( c3y == u3a_is_pug(a) ) {
    printf("*** fail-5i turn indirect bit on\r\n");
  }
}

/* _test_noun_bits_read(): allocate.h level 1
*/
static void
_test_noun_bits_read()
{

  u3_noun a = (u3_noun)0x1;     // direct atom
  u3_noun b = u3a_to_pug(0x4);  // indirect atom
  u3_noun c = u3a_to_pom(0x8);  // indirect cell

                         // direct  indirect  indirect-atom  indirect-cell
                         //----------------------------------------
  _test_noun_bits_helper(a, TRUE,   FALSE,    FALSE,         FALSE);
  _test_noun_bits_helper(b, FALSE,  TRUE,     TRUE,          FALSE);
  _test_noun_bits_helper(c, FALSE,  TRUE,     FALSE,         TRUE);
}

static void _test_imprison_words()
{
  c3_w  input_w[10] = {0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8, 0x9, 0xa};
  c3_w  out_len_w = 300;
  c3_w* output_w = c3_malloc(out_len_w * sizeof(c3_w));
  u3_noun a;

  // size 1, always direct
  a = u3i_words(1, input_w);
  memset(output_w, 0, out_len_w * sizeof(c3_w));
  u3r_words(0, 1, output_w, a);
  if (0 != memcmp(output_w, input_w, sizeof(c3_w))) {
    printf("*** _test_imprison_words: fail-1\n");
  }

  // size 2, direct or indirect depending on architecture
  a = u3i_words(2, input_w);
  memset(output_w, 0, out_len_w * sizeof(c3_w));
  u3r_words(0, 2, output_w, a);
  if (0 != memcmp(output_w, input_w, 2 * sizeof(c3_w))) {
    printf("*** _test_imprison_words: fail-2\n");
  }

#ifdef VERE64
  // size 1, direct (64-bit)
  {
    c3_w data_w[] = { 0x0102030405060708ULL };
    a = u3i_words(1, data_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 1, output_w, a);
    if (0 != memcmp(output_w, data_w, sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-2.5 (64-bit)\n");
    }
  }
#else
  // size 2, indirect (32-bit)
  {
    c3_w data_w[] = { 0x01020304, 0x05060708 };
    a = u3i_words(2, data_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 2, output_w, a);
    if (0 != memcmp(output_w, data_w, 2 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-2.5 (32-bit)\n");
    }
  }
#endif

#ifdef VERE64
  // size 2, indirect (64-bit)
  a = u3i_words(2, input_w);
  memset(output_w, 0, out_len_w * sizeof(c3_w));
  u3r_words(0, 2, output_w, a);
  if (0 != memcmp(output_w, input_w, 2 * sizeof(c3_w))) {
    printf("*** _test_imprison_words: fail-3\n");
  }
#else
  // size 4, indirect (32-bit)
  a = u3i_words(4, input_w);
  memset(output_w, 0, out_len_w * sizeof(c3_w));
  u3r_words(0, 4, output_w, a);
  if (0 != memcmp(output_w, input_w, 4 * sizeof(c3_w))) {
    printf("*** _test_imprison_words: fail-3\n");
  }
#endif

  // size 10, indirect
  a = u3i_words(10, input_w);
  memset(output_w, 0, out_len_w * sizeof(c3_w));
  u3r_words(0, 10, output_w, a);
  if (0 != memcmp(output_w, input_w, 10 * sizeof(c3_w))) {
    printf("*** _test_imprison_words: fail-4\n");
  }

  // size 100, indirect
  {
    c3_w large_w[100];
    c3_w i_w;
    for (i_w = 0; i_w < 100; i_w++) {
      large_w[i_w] = i_w * 0x100 + i_w;
    }

    a = u3i_words(100, large_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 100, output_w, a);
    if (0 != memcmp(output_w, large_w, 100 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-5\n");
    }
  }

#ifdef VERE64
  // test with max 64-bit values (indirect)
  {
    c3_w max_w[3] = { 0xffffffffffffffffULL, 0x0ULL, 0xffffffffffffffffULL };
    a = u3i_words(3, max_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 3, output_w, a);
    if (0 != memcmp(output_w, max_w, 3 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-6 (64-bit max)\n");
    }
  }
#else
  // test with max 32-bit values
  {
    c3_w max_w[3] = { 0xffffffff, 0x0, 0xffffffff };
    a = u3i_words(3, max_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 3, output_w, a);
    if (0 != memcmp(output_w, max_w, 3 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-6 (32-bit max)\n");
    }
  }
#endif

  // edge case: 32-bit direct/indirect boundary (0x7fffffff)
  {
    c3_w boundary_w[] = { 0x7ffffffe, 0x7fffffff, 0x80000000, 0x80000001 };
    a = u3i_words(4, boundary_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 4, output_w, a);
    if (0 != memcmp(output_w, boundary_w, 4 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-7\n");
    }
  }

  // edge case: single word at 32-bit max direct atom
  {
    c3_w at_max_w[] = { 0x7fffffff };
    a = u3i_words(1, at_max_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 1, output_w, a);
    if (0 != memcmp(output_w, at_max_w, 1 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-8 (single at 32-bit max)\n");
    }
  }

  // edge case: single word just over 32-bit max direct atom
  {
    c3_w over_max_w[] = { 0x80000000 };
    a = u3i_words(1, over_max_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 1, output_w, a);
    if (0 != memcmp(output_w, over_max_w, 1 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-9 (single over 32-bit max)\n");
    }
  }

#ifdef VERE64
  // edge case: 64-bit direct/indirect boundary
  {
    c3_w boundary_w[] = { 0x7ffffffffffffffeULL, 0x7fffffffffffffffULL };
    a = u3i_words(2, boundary_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 2, output_w, a);
    if (0 != memcmp(output_w, boundary_w, 2 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-10 (64-bit boundary)\n");
    }
  }

  // edge case: single word at 64-bit max direct atom
  {
    c3_w at_max_w[] = { u3a_direct_max_d };
    a = u3i_words(1, at_max_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 1, output_w, a);
    if (0 != memcmp(output_w, at_max_w, 1 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-11 (single at 64-bit max)\n");
    }
  }

  // edge case: high-bit patterns in 64-bit
  {
    c3_w high_bits_w[] = { 0xfffffffffffffffeULL, 0xffffffffffffffffULL, 0x0ULL };
    a = u3i_words(3, high_bits_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 3, output_w, a);
    if (0 != memcmp(output_w, high_bits_w, 3 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-12 (64-bit high bits)\n");
    }
  }
#else
  // edge case: high-bit patterns in 32-bit
  {
    c3_w high_bits_w[] = { 0xfffffffe, 0xffffffff, 0x0 };
    a = u3i_words(3, high_bits_w);
    memset(output_w, 0, out_len_w * sizeof(c3_w));
    u3r_words(0, 3, output_w, a);
    if (0 != memcmp(output_w, high_bits_w, 3 * sizeof(c3_w))) {
      printf("*** _test_imprison_words: fail-12 (32-bit high bits)\n");
    }
  }
#endif

  c3_free(output_w);
}

/* _test_imprison_bytes(): test basic data into / out of nouns
** insert and retrieve bytes with u3i_bytes()/u3r_bytes()
*/
static void
_test_imprison_bytes()
{
  c3_c* input_c =  "abcdefghij";
  c3_w  out_len_w = 300;
  c3_y* output_y = c3_malloc(out_len_w);
  u3_noun a;

  // size 1, direct
  a = u3i_bytes(1, (c3_y*)input_c);
  memset(output_y, 0, out_len_w);
  u3r_bytes(0, 1, output_y, a);
  if (0 != memcmp(output_y, "a", 1)) {
    printf("*** _test_imprison: fail-1\n");
  }

  // size 2, direct
  a = u3i_bytes(2, (c3_y*)input_c);
  memset(output_y, 0, out_len_w);
  u3r_bytes(0, 2, output_y, a);
  if (0 != memcmp(output_y, "ab", 2)) {
    printf("*** _test_imprison: fail-2\n");
  }

  // size 6, direct (taken from an actual issue)
  {
    c3_y data_y[] = { 0x1, 0x1f, 0x8e, 0x2d, 0x2c, 0x2f };
    a = u3i_bytes(6, data_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 6, output_y, a);
    int ret;
    ret = memcmp(output_y, data_y, 6);
    if (0 != ret) {
      printf("*** _test_imprison: fail-2.5 %x\n", ret);
      printf("    %x %x %x %x %x %x\n", output_y[0],
                                        output_y[1],
                                        output_y[2],
                                        output_y[3],
                                        output_y[4],
                                        output_y[5]);
    }
  }

  // size 8, direct
  a = u3i_bytes(8, (c3_y*)input_c);
  memset(output_y, 0, out_len_w);
  u3r_bytes(0, 8, output_y, a);
  if (0 != memcmp(output_y, "abcdefgh", 8)) {
    printf("*** _test_imprison: fail-3\n");
  }

  // size 10, indirect
  a = u3i_bytes(10, (c3_y*)input_c);
  memset(output_y, 0, out_len_w);
  u3r_bytes(0, 10, output_y, a);
  if (0 != memcmp(output_y, "abcdefghij", 10)) {
    printf("*** _test_imprison: fail-4\n");
  }

  // size 200, indirect
  c3_y * rand_y = _util_rand_string(200);
  a = u3i_bytes(200, rand_y);
  memset(output_y, 0, out_len_w);
  u3r_bytes(0, 200, output_y, a);
  if (0 != memcmp(output_y, rand_y, 200)) {
    printf("*** _test_imprison: fail-5\n");
  }

  c3_free(rand_y);

  // edge case: 4-byte boundary (32-bit word size in 32-bit mode)
  // test 4, 5 bytes to cross the word boundary in 32-bit
  {
    c3_y four_y[] = { 0x01, 0x02, 0x03, 0x04 };
    a = u3i_bytes(4, four_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 4, output_y, a);
    if (0 != memcmp(output_y, four_y, 4)) {
      printf("*** _test_imprison: fail-6 (4 bytes at word boundary)\n");
    }
  }

  {
    c3_y five_y[] = { 0x01, 0x02, 0x03, 0x04, 0x05 };
    a = u3i_bytes(5, five_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 5, output_y, a);
    if (0 != memcmp(output_y, five_y, 5)) {
      printf("*** _test_imprison: fail-7 (5 bytes crossing word boundary)\n");
    }
  }

  // edge case: 8-byte boundary (important for both modes)
  // in 32-bit: crosses 2 words, in 64-bit: exactly 1 word
  {
    c3_y eight_y[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 };
    a = u3i_bytes(8, eight_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 8, output_y, a);
    if (0 != memcmp(output_y, eight_y, 8)) {
      printf("*** _test_imprison: fail-8 (8 bytes at word boundary)\n");
    }
  }

  {
    c3_y nine_y[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09 };
    a = u3i_bytes(9, nine_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 9, output_y, a);
    if (0 != memcmp(output_y, nine_y, 9)) {
      printf("*** _test_imprison: fail-9 (9 bytes crossing word boundary)\n");
    }
  }

#ifdef VERE64
  // edge case: 16-byte boundary (crosses 2 words in 64-bit mode)
  {
    c3_y sixteen_y[16] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                           0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10 };
    a = u3i_bytes(16, sixteen_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 16, output_y, a);
    if (0 != memcmp(output_y, sixteen_y, 16)) {
      printf("*** _test_imprison: fail-10 (16 bytes at word boundary 64-bit)\n");
    }
  }

  {
    c3_y seventeen_y[17] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                             0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11 };
    a = u3i_bytes(17, seventeen_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 17, output_y, a);
    if (0 != memcmp(output_y, seventeen_y, 17)) {
      printf("*** _test_imprison: fail-11 (17 bytes crossing word boundary 64-bit)\n");
    }
  }
#endif

  // edge case: byte patterns producing 32-bit direct/indirect boundary values
  {
    c3_y boundary_y[] = { 0xff, 0xff, 0xff, 0x7f };  // produces 0x7fffffff
    a = u3i_bytes(4, boundary_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 4, output_y, a);
    if (0 != memcmp(output_y, boundary_y, 4)) {
      printf("*** _test_imprison: fail-12 (bytes at 32-bit max direct)\n");
    }
  }

  {
    c3_y boundary_y[] = { 0x00, 0x00, 0x00, 0x80 };  // produces 0x80000000
    a = u3i_bytes(4, boundary_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 4, output_y, a);
    if (0 != memcmp(output_y, boundary_y, 4)) {
      printf("*** _test_imprison: fail-13 (bytes over 32-bit max direct)\n");
    }
  }

#ifdef VERE64
  // edge case: byte patterns producing 64-bit direct/indirect boundary values
  {
    c3_y boundary_y[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
    a = u3i_bytes(8, boundary_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 8, output_y, a);
    if (0 != memcmp(output_y, boundary_y, 8)) {
      printf("*** _test_imprison: fail-14 (bytes at 64-bit max direct)\n");
    }
  }
#endif

  // edge case: odd-sized arrays (3, 7, 11 bytes)
  {
    c3_y three_y[] = { 0xaa, 0xbb, 0xcc };
    a = u3i_bytes(3, three_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 3, output_y, a);
    if (0 != memcmp(output_y, three_y, 3)) {
      printf("*** _test_imprison: fail-15 (3 bytes odd size)\n");
    }
  }

  {
    c3_y seven_y[] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77 };
    a = u3i_bytes(7, seven_y);
    memset(output_y, 0, out_len_w);
    u3r_bytes(0, 7, output_y, a);
    if (0 != memcmp(output_y, seven_y, 7)) {
      printf("*** _test_imprison: fail-16 (7 bytes odd size)\n");
    }
  }

  c3_free(output_y);
}

/* _test_cells(): build and inspect cells: u3i_cell(), u3h(), u3t()
*/
static void
_test_cells()
{
  // very simple cell
  {
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = u3i_cell(a, b);

    u3_noun a2 = u3h(c);
    if (a2 != a){
      printf("*** _test_cells: fail-1\n");
    }

    u3_noun b2 = u3t(c);
    if (b2 != b){
      printf("*** _test_cells: fail-2\n");
    }
  }

  // very simple cell with indirect atoms
  {
    c3_w out_len_w = 200;
    c3_y * rand_a = _util_rand_string(out_len_w);
    c3_y * rand_b = _util_rand_string(out_len_w);

    u3_noun a = u3i_bytes(200, rand_a);
    u3_noun b = u3i_bytes(200, rand_b);
    u3_noun c = u3i_cell(a, b);

#if 0
    printf("a = %x\n", a);
    printf("b = %x\n", b);
    printf("c = %x\n", c);
    printf("a_rand = %s\n", rand_a);
    printf("b_rand = %s\n", rand_b);
#endif

    u3_noun a2 = u3h(c);
    c3_y * output_y = c3_malloc(out_len_w + 1);
    memset(output_y, 0, out_len_w + 1);
    u3r_bytes(0, out_len_w, output_y, a);

    if (0 != memcmp(output_y, rand_a, out_len_w)) {
      printf("*** _test_imprison: fail-3\n");
    }

    u3_noun b2 = u3h(c);
    memset(output_y, 0, out_len_w + 1);
    u3r_bytes(0, out_len_w, output_y, b);

    if (0 != memcmp(output_y, rand_b, out_len_w)) {
      printf("*** _test_imprison: fail-4\n");
    }

    c3_free(output_y);
    c3_free(rand_a);
    c3_free(rand_b);
  }

  // medium complicated cell
  //    q
  //   / \
  //  a1  r
  //     / \
  //    b2  s
  //       / \
  //      c3  d4
  {
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;

    u3_noun s = u3i_cell(c, d);
    u3_noun r = u3i_cell(b, s);
    u3_noun q = u3i_cell(a, r);

    u3_noun a2 = u3h(q);
    u3_noun r2 = u3t(q);
    if (a2 != a){
      printf("*** _test_cells: complicated a\n");
    }

    u3_noun b2 = u3h(r2);
    u3_noun s2 = u3t(r2);
    if (b2 != b){
      printf("*** _test_cells: complicated b\n");
    }


    u3_noun c2 = u3h(s2);
    u3_noun d2 = u3t(s2);
    if (c2 != c){
      printf("*** _test_cells: complicated c\n");
    }

    if (d2 != d){
      printf("*** _test_cells: complicated d\n");
    }

    a2 = 0;
    u3r_mean(q, {2, &a2});
    if (a2 != a){
      printf("*** _test_cells: complicated (via u3r_list) a\n");
    }
  }

  // trel
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   c

    // Produce the triple `[a b c]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;

    u3_noun trel = u3i_trel(a, b, c);

    u3_noun a2 = u3h(trel);
    u3_noun b2 = u3h(u3t(trel));
    u3_noun c2 = u3t(u3t(trel));

    if (a2 != a){
      printf("*** trel: 1 a\n");
    }
    if (b2 != b){
      printf("*** trel: 2 a\n");
    }
    if (c2 != c){
      printf("*** trel: 3 a\n");
    }
  }

  // qual
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   ?
    //        /  \
    //       c   d
    //

    // Produce the triple `[a b c]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;

    u3_noun qual = u3i_qual(a, b, c, d);

    u3_noun a2 = u3h(qual);
    u3_noun b2 = u3h(u3t(qual));
    u3_noun c2 = u3h(u3t(u3t(qual)));
    u3_noun d2 = u3t(u3t(u3t(qual)));

    if (a2 != a){
      printf("*** qual: 1 \n");
    }
    if (b2 != b){
      printf("*** qual: 2 \n");
    }
    if (c2 != c){
      printf("*** qual: 3 \n");
    }
    if (d2 != d){
      printf("*** qual: 4 \n");
    }
  }
}

/* _test_cells_complex(): build cells with more complex methods
*/
static void
_test_cells_complex()
{
  // trel
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   c

    // Produce the triple `[a b c]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;

    u3_noun q = u3i_trel(a, b, c);

    u3_noun a2 = 0;
    u3_noun b2 = 0;
    u3_noun c2 = 0;

    u3x_trel(q, &a2, &b2, &c2);

    if (a2 != a){
      printf("*** _test_cells_complex: trel() 1 a\n");
    }
    if (b2 != b){
      printf("*** _test_cells_complex: trel() 2 a\n");
    }
    if (c2 != c){
      printf("*** _test_cells_complex: trel() 3 a\n");
    }
  }

  // qual
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   z
    //        / \
    //       c   d

    // Produce the qual `[a b c d]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;

    u3_noun z = u3i_cell(c, d);
    u3_noun q = u3i_trel(a, b, z);

    u3_noun a2 = 0;
    u3_noun b2 = 0;
    u3_noun c2 = 0;
    u3_noun d2 = 0;

    u3x_qual(q, &a2, &b2, &c2, &d2);

    if (a2 != a){
      printf("*** _test_cells_complex: qual() a\n");
    }
    if (b2 != b){
      printf("*** _test_cells_complex: qual() b\n");
    }
    if (c2 != c){
      printf("*** _test_cells_complex: qual() c\n");
    }
    if (d2 != d){
      printf("*** _test_cells_complex: qual() d\n");
    }
  }

  // quil
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   z
    //        / \
    //       c   ?
    //          / \
    //         d   e

    // Produce `[a b c d e]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;
    u3_noun e = (u3_noun) 0x5;

    u3_noun z = u3i_trel(c, d, e);
    u3_noun q = u3i_trel(a, b, z);

    u3_noun a2 = 0;
    u3_noun b2 = 0;
    u3_noun c2 = 0;
    u3_noun d2 = 0;
    u3_noun e2 = 0;

    u3x_quil(q, &a2, &b2, &c2, &d2, &e2);

    if (a2 != a){
      printf("*** _test_cells_complex: quil() a\n");
    }
    if (b2 != b){
      printf("*** _test_cells_complex: quil() b\n");
    }
    if (c2 != c){
      printf("*** _test_cells_complex: quil() c\n");
    }
    if (d2 != d){
      printf("*** _test_cells_complex: quil() d\n");
    }
    if (e2 != e){
      printf("*** _test_cells_complex: quil() e\n");
    }
  }

  // hext
  {
    //     q
    //    / \
    //   a   ?
    //      / \
    //     b   z
    //        / \
    //       c   ?
    //          / \
    //         d   .
    //            / \
    //           e   f
    //
    // Produce `[a b c d e f]`.
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;
    u3_noun e = (u3_noun) 0x5;
    u3_noun f = (u3_noun) 0x6;

    u3_noun z = u3i_trel(d, e, f);
    u3_noun q = u3i_qual(a, b, c, z);

    u3_noun a2 = 0;
    u3_noun b2 = 0;
    u3_noun c2 = 0;
    u3_noun d2 = 0;
    u3_noun e2 = 0;
    u3_noun f2 = 0;

    u3x_hext(q, &a2, &b2, &c2, &d2, &e2, &f2);

    if (a2 != a){
      printf("*** _test_cells_complex: hext() a\n");
    }
    if (b2 != b){
      printf("*** _test_cells_complex: hext() b\n");
    }
    if (c2 != c){
      printf("*** _test_cells_complex: hext() c\n");
    }
    if (d2 != d){
      printf("*** _test_cells_complex: hext() d\n");
    }
    if (e2 != e){
      printf("*** _test_cells_complex: hext() e - e2 = %" PRIc3_w "\n", e2);
    }
    if (f2 != f){
      printf("*** _test_cells_complex: hext() f - f2 = %" PRIc3_w "\n", f2);
    }
  }
}

/* _test_imprison_complex(): more complicated into/out-of nouns
*/
static void
_test_imprison_complex()
{
  // vint
  {
    u3_noun a = 1;

    u3_noun b= u3i_vint(a);
    if (2 != b){
      printf("*** vint 1\n");
    }

    u3_noun c = u3i_vint(b);
    if (3 != c){
      printf("*** vint 2\n");
    }

#ifdef VERE64
    {
      c3_d d = 1ULL << 50;
      a = u3i_chubs(1, &d);
      b = u3i_vint(a);

      if ((a + 1) != b){
        printf("*** vint 3\n");
      }
    }
#endif
  }

    // bytes
  {
    c3_y in_y[10] = { 10, 20, 0xff};
    u3_noun a = u3i_bytes(3, in_y);

    c3_y out_a = u3r_byte(0, a);
    if (10 != out_a ){
      printf("*** u3r_byte 1\n");
    }

    c3_y out_b = u3r_byte(1, a);
    if (20 != out_b ){
      printf("*** u3r_byte 2\n");
    }

    c3_y out_c = u3r_byte(2, a);
    if (0xff != out_c ){
      printf("*** u3r_byte 3\n");
    }

    c3_y out_y[10];
    memset(out_y, 0, 10 * sizeof(c3_y));
    u3r_bytes(0, 3, out_y, a);

    if (10 != out_y[0] ||
        20 != out_y[1] ||
        0xff != out_y[2] ||
        0 != out_y[3]
        ){
      printf("*** u3r_byte 4\n");
    }
  }

  // halfs
  {
    c3_h in_h[10] = {10, 20, 0xffffffff};
    u3_noun noun = u3i_halfs(3, in_h);


    c3_h out_a = u3r_half(0, noun);
    if (10 != out_a ){
      printf("*** u3r_word 1\n");
    }

    c3_h out_b = u3r_half(1, noun);
    if (20 != out_b ){
      printf("*** u3r_word 2\n");
    }

    c3_h out_c = u3r_half(2, noun);
    if (0xffffffff != out_c ){
      printf("*** u3r_word 3\n");
    }

    c3_h out_h[10];
    memset(out_h, 0, 10 * sizeof(c3_h));
    u3r_halfs(0, 3, out_h, noun);

    if (10 != out_h[0] ||
        20 != out_h[1] ||
        0xffffffff != out_h[2] ||
        0 != out_h[3]
        ){
      printf("*** u3r_word 4\n");
    }
  }

  // chubs
  {
    c3_d in_d[10] = {1, 2, 0xffffffffffffffffULL};

    c3_d out_d[10];

    u3_noun a =  u3i_chubs(1, & in_d[0]);
    memset(out_d, 0, sizeof(c3_d) * 10);
    u3r_chubs(0, 1, out_d, a);
    if (1 != out_d[0] ){
      printf("*** u3r_chubs 1\n");
    }


    u3_noun b =  u3i_chubs(1, & in_d[1]);
    memset(out_d, 0, sizeof(c3_d) * 10);
    u3r_chubs(0, 1, out_d, b);
    if (2 != out_d[0] ){
      printf("*** u3r_chubs 2\n");
    }

    u3_noun c =  u3i_chubs(1, & in_d[2]);
    memset(out_d, 0, sizeof(c3_d) * 10);
    u3r_chubs(0, 1, out_d, c);
    if (0xffffffffffffffffULL != out_d[0] ){
      printf("*** u3r_chubs 3\n");
    }

    u3_noun d =  u3i_chubs(3, in_d);
    memset(out_d, 0, sizeof(c3_d) * 10);
    u3r_chubs(0, 3, out_d, d);
    if (1 != out_d[0] ){
      printf("*** u3r_chubs 4-a\n");
    }
    if (2 != out_d[1] ){
      printf("*** u3r_chubs 4-b\n");
    }
    if (0xffffffffffffffffULL != out_d[2] ){
      printf("*** u3r_chubs 4-c\n");
    }
  }

  // string
  {
    c3_c * in_c = "a";
    u3_noun noun = u3i_string(in_c);
    c3_c* out_c = u3r_string(noun);

    if (0 != strcmp(in_c, out_c)){
      printf("*** u3r_string: in '%s'; out '%s'\n", in_c, out_c);
    }

    c3_free(out_c);
    in_c = "ab";
    noun = u3i_string(in_c);
    out_c = u3r_string(noun);

    if (0 != strcmp(in_c, out_c)){
      printf("*** u3r_string: in '%s'; out '%s'\n", in_c, out_c);
    }

    c3_free(out_c);
    in_c = "abcd";
    noun = u3i_string(in_c);
    out_c = u3r_string(noun);

    if (0 != strcmp(in_c, out_c)){
      printf("*** u3r_string: in '%s'; out '%s'\n", in_c, out_c);
    }

    c3_free(out_c);
    in_c = "this is a test";
    noun = u3i_string(in_c);
    out_c = u3r_string(noun);

    if (0 != strcmp(in_c, out_c)){
      printf("*** u3r_string: in '%s'; out '%s'\n", in_c, out_c);
    }

    c3_free(out_c);
  }

  // tape
  {
    c3_c* in_c = "this is a test";
    u3_noun noun = u3i_tape(in_c);

    c3_y* out_y = u3r_tape(noun);

    if (0 != memcmp(in_c, out_y, strlen(in_c))){
      printf("*** u3r_tape 1\n");
    }

    c3_free(out_y);

    // tape stores each byte in the string as one atom in the tree
    u3_noun lent = u3qb_lent(noun);
    if ( (c3_w)lent != strlen(in_c) ){
      printf("*** u3r_tape 2\n");
    }
  }

  // edit
  {

  //    q
  //   / \
  //  a1  r
  //     / \
  //    b2  s
  //       / \
  //      c3  d4

    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;

    u3_noun s = u3i_cell(c, d);
    u3_noun r = u3i_cell(b, s);
    u3_noun q = u3i_cell(a, r);

    u3_noun axis = 2;
    u3_noun newval = 99;
    u3_noun hacked = u3i_edit(q, axis, newval);

    u3_noun read_1;
    u3r_mean(hacked, {axis, &read_1});

    if (newval != read_1){
      printf("*** u3i_edit 1\n");
    }
  }

  // molt
  {

    //    q
    //   / \
    //  a1  r
    //     / \
    //    b2  s
    //       / \
    //      c3  d4

    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x2;
    u3_noun c = (u3_noun) 0x3;
    u3_noun d = (u3_noun) 0x4;

    u3_noun s = u3i_cell(c, d);
    u3_noun r = u3i_cell(b, s);
    u3_noun q = u3i_cell(a, r);

    u3_noun axis_1 = 2;
    u3_noun newval_1 = 99;

    u3_noun axis_2 = 6;
    u3_noun newval_2 = 777;

    u3_noun hacked = u3i_molt(q, {axis_1, newval_1}, {axis_2, newval_2});

    u3_noun read_1;
    u3_noun read_2;
    u3r_mean(hacked, {axis_1, &read_1}, {axis_2, &read_2});

    if (newval_1 != read_1){
      printf("*** u3i_molt 1\n");
    }

    if (newval_2 != read_2){
      printf("*** u3i_molt 2\n");
    }
  }
}

/* _test_sing(): Yes iff (a) and (b) are the same noun.
*/
static void
_test_sing()
{
  // direct noun
  //
  {
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x1;
    u3_noun c = (u3_noun) 0x2;

    if (c3y != u3r_sing(a, a)) {
      printf("*** sing direct: 1 \n");
    }

    if (c3y != u3r_sing(a, b)) {
      printf("*** sing direct: 2 \n");
    }

    if (c3n != u3r_sing(a, c)) {
      printf("*** sing direct: 3 \n");
    }
  }

  // indirect
  //
  {
    c3_c* in_alpha_c =  "abcdefghijklmnopqrstuvwxyz";
    c3_c* in_numer_c =  "0123456789001234567890";


    u3_noun a = u3i_string(in_alpha_c);
    u3_noun b = u3i_string(in_alpha_c);
    u3_noun c = u3i_string(in_numer_c);

    if (c3y != u3r_sing(a, a)) {
      printf("*** sing indirect: 1 \n");
    }

    if (c3y != u3r_sing(a, b)) {
      printf("*** sing indirect: 2 \n");
    }

    if (c3n != u3r_sing(a, c)) {
      printf("*** sing indirect: \n");
    }
  }
}

/* _test_fing(): yes same copy of the same noun (ie, pointer equality)
*/
static void
_test_fing()
{
  // direct noun
  //
  {
    u3_noun a = (u3_noun) 0x1;
    u3_noun b = (u3_noun) 0x1;
    u3_noun c = (u3_noun) 0x2;

    if (c3y != u3r_fing(a, a)) {
      printf("*** fing direct: 1 \n");
    }

    if (c3y != u3r_fing(a, b)) {
      printf("*** fing direct: 2 \n");
    }

    if (c3n != u3r_fing(a, c)) {
      printf("*** fing direct: 3 \n");
    }
  }

  // indirect
  //
  {
    c3_c* in_alpha_c =  "abcdefghijklmnopqrstuvwxyz";
    c3_c* in_numer_c =  "0123456789001234567890";


    u3_noun a = u3i_string(in_alpha_c);
    u3_noun b = u3i_string(in_alpha_c);
    u3_noun c = u3i_string(in_numer_c);

    if (c3y != u3r_fing(a, a)) {
      printf("*** fing indirect: 1 \n");
    }

    if (c3n != u3r_fing(a, b)) {
      printf("*** fing indirect: 2 \n");
    }

    if (c3n != u3r_fing(a, c)) {
      printf("*** fing indirect: \n");
    }
  }
}

/* _test_met(): 'met' = measure / take size
*/
static void
_test_met()
{
  c3_w ret_w;
  u3_atom atom;

  // 1
   {
    atom = 1;

    ret_w = u3r_met(0, atom);
    if (1 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (1 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(4, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

  // 2 = 0b10
   {
    atom = 2;

    ret_w = u3r_met(0, atom);
    if (2 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (1 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

  // 8=0b1000
   {
    atom = 8;

    ret_w = u3r_met(0, atom);
    if (4 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (1 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

  // 0xff = 255 =0b 1111 1111
   {
    atom = 0xff;

    ret_w = u3r_met(0, atom);
    if (8 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (1 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

  // 0x100 = 256 =0b 0001 1111 1111
   {
    atom = 0x100;

    ret_w = u3r_met(0, atom);
    if (9 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (2 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

#ifdef VERE64
  // 32 bit direct
  // 0x ff ff ff ff
  {
    atom = 0xffffffffULL;

    ret_w = u3r_met(0, atom);
    if (32 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (4 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (1 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (1 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }
#endif

  // 4 halfs x 32 bits each = 128 bits = 16 bytes = 4 halfs = 2 doubles
  //
  {
    c3_h data_h[4] = { 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff };
    atom = u3i_halfs(4, data_h);

    ret_w = u3r_met(0, atom);
    if (128 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (16 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (4 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (2 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }

  // 4 halfs (top word is '1' )
  //
  {
    c3_h data_h[4] = { 0xffffffff, 0xffffffff, 0xffffffff, 1 };
    atom = u3i_halfs(4, data_h);

    ret_w = u3r_met(0, atom);
    if (97 != ret_w){
      printf("*** _test_met bit of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(3, atom);
    if (13 != ret_w){
      printf("*** _test_met byte of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(5, atom);
    if (4 != ret_w){
      printf("*** _test_met _w of 1 = %" PRIc3_w " \n", ret_w);
    }

    ret_w = u3r_met(6, atom);
    if (2 != ret_w){
      printf("*** _test_met _d of 1 = %" PRIc3_w " \n", ret_w);
    }
  }
}

/* _test_u3r_at(): inspect cells at arbitrary axis locations
** [ and utility function u3x_dep() ]
*/
static void
_test_u3r_at()
{
  c3_h a_h = u3x_dep(0);

  if (0xffffffff != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(1);
  if (0 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(0b10);
  if (1 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(0b11);
  if (1 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(0b100);
  if (2 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(0b110);
  if (2 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep(0b111);
  if (2 != a_h) {  printf("*** u3x_dep() \n"); }

  a_h = u3x_dep( ((c3_h) (((c3_d) 1  << 32) - 1)) );
  if (31 != a_h) {  printf("*** u3x_dep() \n"); }

#ifdef VERE64
  a_h = u3x_dep(0);
  a_h = u3x_dep(1);
  a_h = u3x_dep(0b10);
  a_h = u3x_dep(0b11);
  a_h = u3x_dep(0b100);
  a_h = u3x_dep( ((c3_h) (((c3_d) 1  << 32) - 1)) );
  a_h = u3x_dep( ((c3_h) (((c3_d) 1  << 33) - 1)) );
  a_h = u3x_dep( u3a_direct_max_d );
#endif

  u3_weak ret;

  // addr 1 in atom == atom value
  u3_noun tree = 1;
  ret = u3r_at( 1, tree);
  if (1 != ret) {  printf("*** u3r_at()\n"); }

  // addr 1 in atom == atom value
  tree = 2;
  ret = u3r_at( 1, tree);
  if (2 != ret) {  printf("*** u3r_at \n"); }

  // illegal
  ret = u3r_at( 2, tree);
  if (u3_none != ret) {  printf("*** u3r_at \n"); }


  // simple tree [ 1 2]
  tree = u3i_cell(10, 20);
  ret = u3r_at( 1, tree);
  if (tree != ret) {  printf("*** u3r_at \n"); }

  ret = u3r_at( 2, tree);
  if (10 != ret) {  printf("*** u3r_at \n"); }
  ret = u3r_at( 3, tree);
  if (20 != ret) {  printf("*** u3r_at \n"); }

  // simple tree [ 1 <BIGNUM>]
  c3_h in_h[10] = {10, 20, 0xffffffff};
  u3_noun bignum = u3i_halfs(3, in_h);

  tree = u3i_cell(99, bignum);
  ret = u3r_at( 2, tree);
  if (99 != ret) {  printf("*** u3r_at \n"); }
  ret = u3r_at( 3, tree);
  if (bignum != ret) {  printf("*** u3r_at \n"); }
}

//  XX disabled, static functions
//
#if 0
void _n_push(c3_ys mov, c3_ys off, u3_noun a);
u3_noun * _n_peek(c3_ys off);
u3_noun* _n_peet(c3_ys mov, c3_ys off);
void _n_pop(c3_ys mov);
u3_noun _n_pep(c3_ys mov, c3_ys off);
void _n_toss(c3_ys mov, c3_ys off);
u3_noun* _n_swap(c3_ys mov, c3_ys off);

/* _test_nvm_stack_inner():
*/
void
_test_nvm_stack_inner(c3_ys mov,  c3_ys off)
{
  u3_noun * peek;

  // push 1, peek, pop
  if(1)  {
    _n_push(mov, off, 0x1122334455667788);
    peek = _n_peek(off);
    if (0x1122334455667788 != *peek) {  printf("*** test_nvm_stack 1\n"); }
    _n_pop(mov);
  }

  // push 2, peek, pop, peek, pop
  if(1)  {
    _n_push(mov, off, 88);
    _n_push(mov, off, 99);
    peek = _n_peek(off);
    if (99 != *peek) {  printf("*** test_nvm_stack 2\n"); }
    _n_pop(mov);
    peek = _n_peek(off);
    if (88 != *peek) {  printf("*** test_nvm_stack 3\n"); }
    _n_pop(mov);
  }

  // 100 x (push, peek, pop)
  {
    int ii;
    for (ii=0; ii <= 100; ii++){
      _n_push(mov, off, (u3_noun) ii);
    }
    for (ii=100; ii >= 0; ii--){
      peek = _n_peek(off);
      if (ii != *peek) {  printf("*** test_nvm_stack 4\n"); }
      _n_pop(mov);
    }
  }

  // peet()
  {
    _n_push(mov, off, 333);
    _n_push(mov, off, 444);

    peek = _n_peet(mov, off);
    if (333 != *peek) {  printf("*** test_nvm_stack 5\n"); }

    _n_push(mov, off, 555);
    peek = _n_peet(mov, off);
    if (444 != *peek) {  printf("*** test_nvm_stack 6\n"); }
  }

  // pep()
  {
    _n_push(mov, off, 777);
    u3_noun ret =    _n_pep(mov, off);
    if (777 != ret) {  printf("*** test_nvm_stack 7\n"); }


    _n_push(mov, off, 777);
    _n_push(mov, off, 888);
    ret =    _n_pep(mov, off);
    if (888 != ret) {  printf("*** test_nvm_stack 8\n"); }
    ret =    _n_pep(mov, off);
    if (777 != ret) {  printf("*** test_nvm_stack 9\n"); }

  }

  // toss
  {
    _n_push(mov, off, 2777);
    _n_push(mov, off, 3888);
    _n_toss(mov, off);
    u3_noun ret =    _n_pep(mov, off);
    if (2777 != ret) {  printf("*** test_nvm_stack 10\n"); }

  }

  // swap
  {
    _n_push(mov, off, 2002);
    _n_push(mov, off, 3003);
    _n_swap(mov, off);
    u3_noun ret =    _n_pep(mov, off);
    if (2002 != ret) {  printf("*** test_nvm_stack 11\n"); }
    ret =    _n_pep(mov, off);
    if (3003 != ret) {  printf("*** test_nvm_stack 12\n"); }

  }
}

/* _test_nvm_stack_south(): test the stack usage in an inner, south road
*/
u3_noun
_test_nvm_stack_south(u3_noun arg)
{
  c3_ys mov = 2;
  c3_ys off = -2;

  _test_nvm_stack_inner(mov, off);

  return u3_nul;
}
#endif

/* _test_nvm_stack(): test the stack usage of the bytecode interpreter
** (growing in both directions: N and S)
*/
static void
_test_nvm_stack()
{
  //  XX disabled, static functions
  //  XX rewrite to use u3a_push/u3a_pop?
  //
#if 0
  // north road
  c3_ys mov = -2;
  c3_ys off = 0;
  _test_nvm_stack_inner(mov, off);

  // south road
  u3m_soft(100, &_test_nvm_stack_south, 0);
#endif
}

static c3_i
_test_noun(void)
{
  c3_i ret_i = 1;

  if ( !_test_chop() ) {
    fprintf(stderr, "test noun: chop failed\r\n");
    ret_i = 0;
  }

  return ret_i;
}

/* main(): run all test cases.
*/
int
main(int argc, char* argv[])
{
   _setup();

  if ( !_test_noun() ) {
    fprintf(stderr, "test noun: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  //  XX the following tests leak memory
  //  fix and move to _test_noun()
  //
  _test_noun_bits_set();
  _test_noun_bits_read();
  _test_imprison_bytes();
  _test_imprison_words();
  _test_imprison_complex();
  _test_sing();
  _test_fing();
  _test_met();
  _test_cells();
  _test_cells_complex();
  _test_u3r_at();
  _test_nvm_stack();

  fprintf(stderr, "test_noun: ok\n");

  return 0;
}
