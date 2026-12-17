/// @file

#include "noun.h"

#include "jets/w.h"

/* _setup(): prepare for tests, with room and a guard page for an inner
**           road.
*/
static void
_setup(void)
{
  u3m_boot_lite(1 << 26);
}

static inline c3_i
_ud_etch(c3_d num_d, const c3_c* num_c)
{
  u3_atom  num = u3i_chub(num_d);
  c3_c*  out_c;
  size_t len_i = u3s_etch_ud_c(num, &out_c);
  c3_i   ret_i = 1;

  if ( 0 != strcmp(num_c, out_c) ) {
    fprintf(stderr, "etch_ud: %" PRIu64 " fail; expected %s, got '%s'\r\n",
                    num_d, num_c, out_c);
    ret_i = 0;
  }
  else {
    u3_noun out = u3s_etch_ud(num);
    u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

    if ( c3n == u3r_sing(tou, out) ) {
      fprintf(stderr, "etch_ud: %" PRIu64 " mismatch; expected %s\r\n", num_d, num_c);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(out);
    u3z(tou);
  }

  c3_free(out_c);
  u3z(num);

  return ret_i;
}

static c3_i
_test_etch_ud(void)
{
  c3_i ret_i = 1;

  ret_i &= _ud_etch(0, "0");
  ret_i &= _ud_etch(1, "1");
  ret_i &= _ud_etch(12, "12");
  ret_i &= _ud_etch(123, "123");
  ret_i &= _ud_etch(1234, "1.234");
  ret_i &= _ud_etch(12345, "12.345");
  ret_i &= _ud_etch(123456, "123.456");
  ret_i &= _ud_etch(1234567, "1.234.567");
  ret_i &= _ud_etch(12345678, "12.345.678");
  ret_i &= _ud_etch(123456789, "123.456.789");
  ret_i &= _ud_etch(100000000, "100.000.000");
  ret_i &= _ud_etch(101101101, "101.101.101");
  ret_i &= _ud_etch(201201201, "201.201.201");
  ret_i &= _ud_etch(302201100, "302.201.100");

  ret_i &= _ud_etch(8589934592ULL, "8.589.934.592");
  ret_i &= _ud_etch(2305843009213693952ULL, "2.305.843.009.213.693.952");
  ret_i &= _ud_etch(18446744073709551615ULL, "18.446.744.073.709.551.615");

  {
    c3_c* num_c = "340.282.366.920.938.463.463.374.607.431.768.211.456";
    u3_atom num = u3qc_bex(128);
    c3_c*  out_c;
    size_t len_i = u3s_etch_ud_c(num, &out_c);

    if ( 0 != strncmp(num_c, out_c, len_i) ) {
      fprintf(stderr, "etch_ud: (bex 128) fail; expected %s, got '%s'\r\n",
                      num_c, out_c);
      ret_i = 0;
    }
    else {
      u3_noun out = u3s_etch_ud(num);
      u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

      if ( c3n == u3r_sing(tou, out) ) {
        fprintf(stderr, "etch_ud: (bex 128) mismatch; expected %s\r\n", num_c);
        u3m_p("out", out);
        ret_i = 0;
      }

      u3z(out);
      u3z(tou);
    }

    c3_free(out_c);
    u3z(num);
  }

  return ret_i;
}

static inline c3_i
_ux_etch(c3_d num_d, const c3_c* num_c)
{
  u3_atom  num = u3i_chub(num_d);
  c3_c*  out_c;
  size_t len_i = u3s_etch_ux_c(num, &out_c);
  c3_i   ret_i = 1;

  if ( 0 != strcmp(num_c, out_c) ) {
    fprintf(stderr, "etch_ux: 0x%" PRIx64 " fail; expected %s, got '%s'\r\n",
                    num_d, num_c, out_c);
    ret_i = 0;
  }
  else {
    u3_noun out = u3s_etch_ux(num);
    u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

    if ( c3n == u3r_sing(tou, out) ) {
      fprintf(stderr, "etch_ux: 0x%" PRIx64 " mismatch; expected %s\r\n", num_d, num_c);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(out);
    u3z(tou);
  }

  c3_free(out_c);
  u3z(num);

  return ret_i;
}

static c3_i
_test_etch_ux(void)
{
  c3_i ret_i = 1;

  ret_i &= _ux_etch(0x0, "0x0");
  ret_i &= _ux_etch(0x1, "0x1");
  ret_i &= _ux_etch(0x12, "0x12");
  ret_i &= _ux_etch(0x123, "0x123");
  ret_i &= _ux_etch(0x1234, "0x1234");
  ret_i &= _ux_etch(0x12345, "0x1.2345");
  ret_i &= _ux_etch(0x123456, "0x12.3456");
  ret_i &= _ux_etch(0x1234567, "0x123.4567");
  ret_i &= _ux_etch(0x12345678, "0x1234.5678");
  ret_i &= _ux_etch(0x123456789, "0x1.2345.6789");
  ret_i &= _ux_etch(0x100000000, "0x1.0000.0000");
  ret_i &= _ux_etch(0x101101101, "0x1.0110.1101");
  ret_i &= _ux_etch(0x201201201, "0x2.0120.1201");
  ret_i &= _ux_etch(0x302201100, "0x3.0220.1100");

  ret_i &= _ux_etch(0x123456789abcdefULL, "0x123.4567.89ab.cdef");
  ret_i &= _ux_etch(0x8589934592ULL, "0x85.8993.4592");
  ret_i &= _ux_etch(0x5843009213693952ULL, "0x5843.0092.1369.3952");
  ret_i &= _ux_etch(0x6744073709551615ULL, "0x6744.0737.0955.1615");

  {
    c3_c* num_c = "0x1.0000.0000.0000.0000.0000.0000.0000.0000";
    u3_atom num = u3qc_bex(128);
    c3_c*  out_c;
    size_t len_i = u3s_etch_ux_c(num, &out_c);

    if ( 0 != strncmp(num_c, out_c, len_i) ) {
      fprintf(stderr, "etch_ux: (bex 128) fail; expected %s, got '%s'\r\n",
                      num_c, out_c);
      ret_i = 0;
    }
    else {
      u3_noun out = u3s_etch_ux(num);
      u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

      if ( c3n == u3r_sing(tou, out) ) {
        fprintf(stderr, "etch_ux: (bex 128) mismatch; expected %s\r\n", num_c);
        u3m_p("out", out);
        ret_i = 0;
      }

      u3z(out);
      u3z(tou);
    }

    c3_free(out_c);
    u3z(num);
  }

  return ret_i;
}

static inline c3_i
_uv_etch(c3_d num_d, const c3_c* num_c)
{
  u3_atom  num = u3i_chub(num_d);
  c3_c*  out_c;
  size_t len_i = u3s_etch_uv_c(num, &out_c);
  c3_i   ret_i = 1;

  if ( 0 != strcmp(num_c, out_c) ) {
    fprintf(stderr, "etch_uv: 0x%" PRIx64 " fail; expected %s, got '%s'\r\n",
                    num_d, num_c, out_c);
    ret_i = 0;
  }
  else {
    u3_noun out = u3s_etch_uv(num);
    u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

    if ( c3n == u3r_sing(tou, out) ) {
      fprintf(stderr, "etch_uv: 0x%" PRIx64 " mismatch; expected %s\r\n", num_d, num_c);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(out);
    u3z(tou);
  }

  c3_free(out_c);
  u3z(num);

  return ret_i;
}

static c3_i
_test_etch_uv(void)
{
  c3_i ret_i = 1;

  ret_i &= _uv_etch(0x0, "0v0");
  ret_i &= _uv_etch(0x1, "0v1");
  ret_i &= _uv_etch(0x10, "0vg");
  ret_i &= _uv_etch(0x12, "0vi");
  ret_i &= _uv_etch(0x123, "0v93");
  ret_i &= _uv_etch(0x1234, "0v4hk");
  ret_i &= _uv_etch(0x12345, "0v28q5");
  ret_i &= _uv_etch(0x123456, "0v14d2m");
  ret_i &= _uv_etch(0x1234567, "0vi6hb7");
  ret_i &= _uv_etch(0x12345678, "0v9.38ljo");
  ret_i &= _uv_etch(0x123456789, "0v4h.kaps9");
  ret_i &= _uv_etch(0x100000000, "0v40.00000");
  ret_i &= _uv_etch(0x101101101, "0v40.h0481");
  ret_i &= _uv_etch(0x201201201, "0v80.i04g1");
  ret_i &= _uv_etch(0x302201100, "0vc1.20480");

  ret_i &= _uv_etch(0x123456789abcdefULL, "0v28.q5cu4.qnjff");
  ret_i &= _uv_etch(0x8589934592ULL, "0vgm4.p6hci");
  ret_i &= _uv_etch(0x5843009213693952ULL, "0v5gg.o0i89.mieai");
  ret_i &= _uv_etch(0x6744073709551615ULL, "0v6eh.076s4.la5gl");

  {
    c3_c* num_c = "0v8.00000.00000.00000.00000.00000";
    u3_atom num = u3qc_bex(128);
    c3_c*  out_c;
    size_t len_i = u3s_etch_uv_c(num, &out_c);

    if ( 0 != strncmp(num_c, out_c, len_i) ) {
      fprintf(stderr, "etch_uv: (bex 128) fail; expected %s, got '%s'\r\n",
                      num_c, out_c);
      ret_i = 0;
    }
    else {
      u3_noun out = u3s_etch_uv(num);
      u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

      if ( c3n == u3r_sing(tou, out) ) {
      //   fprintf(stderr, "etch_uv: (bex 128) mismatch; expected %s\r\n", num_c);
        u3m_p("out", out);
        ret_i = 0;
      }

      u3z(out);
      u3z(tou);
    }

    c3_free(out_c);
    u3z(num);
  }

  return ret_i;
}

static inline c3_i
_uw_etch(c3_d num_d, const c3_c* num_c)
{
  u3_atom  num = u3i_chub(num_d);
  c3_c*  out_c;
  size_t len_i = u3s_etch_uw_c(num, &out_c);
  c3_i   ret_i = 1;

  if ( 0 != strcmp(num_c, out_c) ) {
    fprintf(stderr, "etch_uw: 0x%" PRIx64 " fail; expected %s, got '%s'\r\n",
                    num_d, num_c, out_c);
    ret_i = 0;
  }
  else {
    u3_noun out = u3s_etch_uw(num);
    u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

    if ( c3n == u3r_sing(tou, out) ) {
      fprintf(stderr, "etch_uw: 0x%" PRIx64 " mismatch; expected %s\r\n", num_d, num_c);
      u3m_p("out", out);
      ret_i = 0;
    }

    u3z(out);
    u3z(tou);
  }

  c3_free(out_c);
  u3z(num);

  return ret_i;
}

static c3_i
_test_etch_uw(void)
{
  c3_i ret_i = 1;

  ret_i &= _uw_etch(0x0, "0w0");
  ret_i &= _uw_etch(0x1, "0w1");
  ret_i &= _uw_etch(0x10, "0wg");
  ret_i &= _uw_etch(0x12, "0wi");
  ret_i &= _uw_etch(0x123, "0w4z");
  ret_i &= _uw_etch(0x1234, "0w18Q");
  ret_i &= _uw_etch(0x12345, "0wid5");
  ret_i &= _uw_etch(0x123456, "0w4zhm");
  ret_i &= _uw_etch(0x1234567, "0w18QlD");
  ret_i &= _uw_etch(0x12345678, "0wid5pU");
  ret_i &= _uw_etch(0x123456789, "0w4.zhmu9");
  ret_i &= _uw_etch(0x100000000, "0w4.00000");
  ret_i &= _uw_etch(0x101101101, "0w4.14141");
  ret_i &= _uw_etch(0x201201201, "0w8.18181");
  ret_i &= _uw_etch(0x302201100, "0wc.28140");

  ret_i &= _uw_etch(0x123456789abcdefULL, "0w4zhmu.9GYTL");
  ret_i &= _uw_etch(0x8589934592ULL, "0w8m.9AQmi");
  ret_i &= _uw_etch(0x5843009213693952ULL, "0w5.x3098.jqjBi");
  ret_i &= _uw_etch(0x6744073709551615ULL, "0w6.t41Ps.9lhol");

  {
    c3_c* num_c = "0w40.00000.00000.00000.00000";
    u3_atom num = u3qc_bex(128);
    c3_c*  out_c;
    size_t len_i = u3s_etch_uw_c(num, &out_c);

    if ( 0 != strncmp(num_c, out_c, len_i) ) {
      fprintf(stderr, "etch_uw: (bex 128) fail; expected %s, got '%s'\r\n",
                      num_c, out_c);
      ret_i = 0;
    }
    else {
      u3_noun out = u3s_etch_uw(num);
      u3_noun tou = u3i_bytes(len_i, (c3_y*)out_c);

      if ( c3n == u3r_sing(tou, out) ) {
        fprintf(stderr, "etch_uw: (bex 128) mismatch; expected %s\r\n", num_c);
        u3m_p("out", out);
        ret_i = 0;
      }

      u3z(out);
      u3z(tou);
    }

    c3_free(out_c);
    u3z(num);
  }

  return ret_i;
}

static inline c3_i
_ud_good(c3_w num_w, const c3_c* num_c)
{
  u3_weak out;
  if ( num_w != (out = u3s_sift_ud_bytes(strlen(num_c), (c3_y*)num_c)) ) {
    if ( u3_none == out ) {
      fprintf(stderr, "sift_ud: %s fail; expected %"PRIc3_w"\r\n", num_c, num_w);
    }
    else {
      fprintf(stderr, "sift_ud: %s wrong; expected %"PRIc3_w": actual %"PRIc3_w"\r\n", num_c, num_w, out);
    }
    return 0;
  }

  return 1;
}

static inline c3_i
_ud_fail(const c3_c* num_c)
{
  u3_weak out;
  if ( u3_none != (out = u3s_sift_ud_bytes(strlen(num_c), (c3_y*)num_c)) ) {
    u3m_p("out", out);
    fprintf(stderr, "sift_ud: %s expected fail\r\n", num_c);
    return 0;
  }

  return 1;
}

static c3_i
_test_sift_ud(void)
{
  c3_i ret_i = 1;

  ret_i &= _ud_good(0, "0");
  ret_i &= _ud_good(1, "1");
  ret_i &= _ud_good(12, "12");
  ret_i &= _ud_good(123, "123");
  ret_i &= _ud_good(1234, "1.234");
  ret_i &= _ud_good(12345, "12.345");
  ret_i &= _ud_good(123456, "123.456");
  ret_i &= _ud_good(1234567, "1.234.567");
  ret_i &= _ud_good(12345678, "12.345.678");
  ret_i &= _ud_good(123456789, "123.456.789");
  ret_i &= _ud_good(100000000, "100.000.000");
  ret_i &= _ud_good(101101101, "101.101.101");
  ret_i &= _ud_good(201201201, "201.201.201");
  ret_i &= _ud_good(302201100, "302.201.100");

  ret_i &= _ud_fail("01");
  ret_i &= _ud_fail("02");
  ret_i &= _ud_fail("003");
  ret_i &= _ud_fail("1234");
  ret_i &= _ud_fail("1234.5");
  ret_i &= _ud_fail("1234.567.8");
  ret_i &= _ud_fail("1234.56..78.");
  ret_i &= _ud_fail("123.45a");
  ret_i &= _ud_fail(".123.456");

  {
    c3_c* num_c = "4.294.967.296";
    u3_weak out = u3s_sift_ud_bytes(strlen(num_c), (c3_y*)num_c);
    u3_atom pro = u3qc_bex(32);

    if ( u3_none == out ) {
      fprintf(stderr, "sift_ud: (bex 32) fail\r\n");
      ret_i = 0;
    }

    if ( c3n == u3r_sing(pro, out) ) {
      u3m_p("out", out);
      fprintf(stderr, "sift_ud: (bex 32) wrong\r\n");
      ret_i = 0;
    }

    u3z(out); u3z(pro);
  }


  {
    c3_c* num_c = "340.282.366.920.938.463.463.374.607.431.768.211.456";
    u3_weak out = u3s_sift_ud_bytes(strlen(num_c), (c3_y*)num_c);
    u3_atom pro = u3qc_bex(128);

    if ( u3_none == out ) {
      fprintf(stderr, "sift_ud: (bex 128) fail\r\n");
      ret_i = 0;
    }

    if ( c3n == u3r_sing(pro, out) ) {
      u3m_p("out", out);
      fprintf(stderr, "sift_ud: (bex 128) wrong\r\n");
      ret_i = 0;
    }

    u3z(out); u3z(pro);
  }

  return ret_i;
}

static c3_i
_test_en_base16(void)
{
  c3_i ret_i = 1;

  {
    u3_atom dat = 0xaa;
    u3_atom pro = u3qe_en_base16(u3r_met(3, dat), dat);

    if ( c3n == u3r_sing_c("aa", pro) ) {
      fprintf(stderr, "en_base16: fail (a)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_atom dat = 0x1234;
    u3_atom pro = u3qe_en_base16(u3r_met(3, dat), dat);

    if ( c3n == u3r_sing_c("1234", pro) ) {
      fprintf(stderr, "en_base16: fail (b)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_atom dat = 0xf012;
    u3_atom pro = u3qe_en_base16(u3r_met(3, dat), dat);

    if ( c3n == u3r_sing_c("f012", pro) ) {
      fprintf(stderr, "en_base16: fail (c)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_atom dat = 0x10b;
    u3_atom pro = u3qe_en_base16(u3r_met(3, dat), dat);

    if ( c3n == u3r_sing_c("010b", pro) ) {
      fprintf(stderr, "en_base16: fail (d)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_atom pro = u3qe_en_base16(3, 0x1234);

    if ( c3n == u3r_sing_c("001234", pro) ) {
      fprintf(stderr, "en_base16: fail (e)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  {
    u3_atom pro = u3qe_en_base16(1, 0x1234);

    if ( c3n == u3r_sing_c("34", pro) ) {
      fprintf(stderr, "en_base16: fail (f)\r\n");
      ret_i = 0;
    }

    u3z(pro);
  }

  return ret_i;
}


static c3_i
_test_de_base16(void)
{
  c3_i ret_i = 1;

  {
    u3_noun inp = u3i_string("aa");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (a)\r\n");
      ret_i = 0;
    }

    if ( 1 != len ) {
      fprintf(stderr, "de_base16: fail len (a)\r\n");
      ret_i = 0;
    }

    if ( 0xaa != dat ) {
      fprintf(stderr, "de_base16: fail dat (a)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("1234");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (b)\r\n");
      ret_i = 0;
    }

    if ( 2 != len ) {
      fprintf(stderr, "de_base16: fail len (b)\r\n");
      ret_i = 0;
    }

    if ( 0x1234 != dat ) {
      fprintf(stderr, "de_base16: fail dat (b)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("f012");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (c)\r\n");
      ret_i = 0;
    }

    if ( 2 != len ) {
      fprintf(stderr, "de_base16: fail len (c)\r\n");
      ret_i = 0;
    }

    if ( 0xf012 != dat ) {
      fprintf(stderr, "de_base16: fail dat (c)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("010b");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (d)\r\n");
      ret_i = 0;
    }

    if ( 2 != len ) {
      fprintf(stderr, "de_base16: fail len (d)\r\n");
      ret_i = 0;
    }

    if ( 0x10b != dat ) {
      fprintf(stderr, "de_base16: fail dat (d)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("10b");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (e)\r\n");
      ret_i = 0;
    }

    if ( 2 != len ) {
      fprintf(stderr, "de_base16: fail len (e)\r\n");
      ret_i = 0;
    }

    if ( 0x10b != dat ) {
      fprintf(stderr, "de_base16: fail dat (e)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("001234");
    u3_noun pro = u3qe_de_base16(inp);
    u3_atom len, dat;

    if ( c3n == u3r_pq(pro, u3_nul, &len, &dat) ) {
      fprintf(stderr, "de_base16: fail cell (f)\r\n");
      ret_i = 0;
    }

    if ( 3 != len ) {
      fprintf(stderr, "de_base16: fail len (f)\r\n");
      ret_i = 0;
    }

    if ( 0x1234 != dat ) {
      fprintf(stderr, "de_base16: fail dat (f)\r\n");
      ret_i = 0;
    }

    u3z(inp); u3z(pro);
  }

  return ret_i;
}

static c3_i
_test_base16(void)
{
  c3_i ret_i = 1;

  ret_i &= _test_en_base16();
  ret_i &= _test_de_base16();

  return ret_i;
}

static c3_w
_fein_ob_w(c3_w inp_w)
{
  u3_atom inp = u3i_word(inp_w);
  u3_atom act = u3qe_fein_ob(inp);
  c3_w  act_w = u3r_word(0, act);
  u3z(inp); u3z(act);
  return act_w;
}

static c3_i
_expect_fein_ob_w(c3_w inp_w, c3_w exp_w)
{
  c3_w act_w = _fein_ob_w(inp_w);

  if ( act_w != exp_w ) {
    fprintf(stderr, "fein: inp=0x%08"PRIxc3_w" exp=0x%08"PRIxc3_w" act=0x%08"PRIxc3_w"\n",
                    inp_w, exp_w, act_w);
    return 0;
  }

  return 1;
}

static c3_i
_test_fein_ob(void)
{
  c3_i ret_i = 1;

  ret_i &= _expect_fein_ob_w(0, 0);
  ret_i &= _expect_fein_ob_w(0xffff, 0xffff);
  ret_i &= _expect_fein_ob_w(0x1b08f, 0x76b920e5);
  ret_i &= _expect_fein_ob_w(0x10000, 0x423e60bf);
  ret_i &= _expect_fein_ob_w(0x10001, 0xd4400acb);
  ret_i &= _expect_fein_ob_w(0x10002, 0xf429043);
  ret_i &= _expect_fein_ob_w(0x10000000, 0xa04bc7fa);
  ret_i &= _expect_fein_ob_w(0x1234abcd, 0x686f6c25);
  ret_i &= _expect_fein_ob_w(0xabcd1234, 0x4a220c8);
  ret_i &= _expect_fein_ob_w(0xdeadbeef, 0x909bc4a9);
  ret_i &= _expect_fein_ob_w(0xfffff, 0x6746b96b);
  ret_i &= _expect_fein_ob_w(0xffffffff, 0xbba4dcce);

  return ret_i;
}

static c3_w
_fynd_ob_w(c3_w inp_w)
{
  u3_atom inp = u3i_word(inp_w);
  u3_atom act = u3qe_fynd_ob(inp);
  c3_w  act_w = u3r_word(0, act);
  u3z(inp); u3z(act);
  return act_w;
}

static c3_i
_expect_fynd_ob_w(c3_w exp_w, c3_w inp_w)
{
  c3_w act_w = _fynd_ob_w(inp_w);

  if ( act_w != exp_w ) {
    fprintf(stderr, "fynd: inp=0x%08"PRIxc3_w" exp=0x%08"PRIxc3_w" act=0x%08"PRIxc3_w"\n",
                    inp_w, exp_w, act_w);
    return 0;
  }

  return 1;
}

static c3_i
_test_fynd_ob(void)
{
  c3_i ret_i = 1;

  ret_i &= _expect_fynd_ob_w(0, 0);
  ret_i &= _expect_fynd_ob_w(0xffff, 0xffff);
  ret_i &= _expect_fynd_ob_w(0x10000, 0x423e60bf);
  ret_i &= _expect_fynd_ob_w(0x10001, 0xd4400acb);
  ret_i &= _expect_fynd_ob_w(0x10002, 0xf429043);
  ret_i &= _expect_fynd_ob_w(0x10000000, 0xa04bc7fa);
  ret_i &= _expect_fynd_ob_w(0x1234abcd, 0x686f6c25);
  ret_i &= _expect_fynd_ob_w(0xabcd1234, 0x4a220c8);
  ret_i &= _expect_fynd_ob_w(0xdeadbeef, 0x909bc4a9);
  ret_i &= _expect_fynd_ob_w(0xfffff, 0x6746b96b);
  ret_i &= _expect_fynd_ob_w(0xffffffff, 0xbba4dcce);

  return ret_i;
}

static c3_i
_exhaust_roundtrip_fein_fynd_ob(void)
{
  c3_i ret_i = 1;
  c3_w fyn_w, i_w;

  {
    u3_atom fen, fyn;

    for ( i_w = 0x10000; i_w < 0x80000000; i_w++ ) {
      fen   = u3qe_fein_ob(i_w);
      fyn   = u3qe_fynd_ob(fen);
      fyn_w = u3r_word(0, fyn);

      if ( i_w != fyn_w ) {
        fprintf(stderr, "fein/fynd: inp=0x%08"PRIxc3_w" fein=0x%08"PRIxc3_w" fynd=0x%08"PRIxc3_w"\n",
                        i_w, u3r_word(0, fen), fyn_w);
        ret_i = 0;
      }
      u3z(fen); u3z(fyn);

      if ( !(i_w % 0x1000000) ) {
        fprintf(stderr, "fein/fynd: 0x%"PRIxc3_w" done\n", i_w);
      }
    }
  }

  {
    c3_w fen_w;

    do {
      fen_w = _fein_ob_w(i_w);
      fyn_w = _fynd_ob_w(fen_w);
      if ( i_w != fyn_w ) {
        fprintf(stderr, "fein/fynd: inp=0x%08"PRIxc3_w" fein=0x%08"PRIxc3_w" fynd=0x%08"PRIxc3_w"\n",
                        i_w, fen_w, fyn_w);
        ret_i = 0;
      }

      if ( !(i_w % 0x1000000) ) {
        fprintf(stderr, "fein/fynd: 0x%"PRIxc3_w" done\n", i_w);
      }
    }
    while ( ++i_w );
  }

  return ret_i;
}

static c3_i
_test_ob(void)
{
  c3_i ret_i = 1;
  ret_i &= _test_fein_ob();
  ret_i &= _test_fynd_ob();
  //  disabled, takes almost ~m15
  //
  // ret_i &= _exhaust_roundtrip_fein_fynd_ob();
  return ret_i;
}

static c3_i
_test_mas(void)
{
  c3_i  ret_i = 1;
  u3_atom res;

  if ( 0x4000 != (res = u3qc_mas(0x8000)) ) {
    fprintf(stderr, "test mas fail: (mas 0x8000) != 0x4000: 0x'%"PRIxc3_w"'\r\n", res);
    ret_i = 0;
  }

  if ( 0x20000000 != (res = u3qc_mas(0x40000000)) ) {
    fprintf(stderr, "test mas fail: (mas 0x4000.0000) != 0x2000.0000: 0x%"PRIxc3_w"\r\n", res);
    ret_i = 0;
  }

  {
    u3_atom sam, pro;

    sam = u3qc_bex(36);
    pro = u3qc_bex(35);
    res = u3qc_mas(sam);

    if ( c3n == u3r_sing(pro, res) ) {
      c3_c* out_c;
      u3s_etch_ux_c(res, &out_c);
      fprintf(stderr, "test mas fail: (mas (bex 36)) != (bex 35): %s\r\n", out_c);
      c3_free(out_c);
      ret_i = 0;
    }

    u3z(res); u3z(sam); u3z(pro);

    sam = u3qc_bex(64);
    pro = u3qc_bex(63);
    res = u3qc_mas(sam);

    if ( c3n == u3r_sing(pro, res) ) {
      c3_c* out_c;
      u3s_etch_ux_c(res, &out_c);
      fprintf(stderr, "test mas fail: (mas (bex 64)) != (bex 63): %s\r\n", out_c);
      c3_free(out_c);
      ret_i = 0;
    }

    u3z(res); u3z(sam); u3z(pro);

    sam = u3qc_bex(65);
    pro = u3qc_bex(64);
    res = u3qc_mas(sam);

    if ( c3n == u3r_sing(pro, res) ) {
      c3_c* out_c;
      u3s_etch_ux_c(res, &out_c);
      fprintf(stderr, "test mas fail: (mas (bex 65)) != (bex 64): %s\r\n", out_c);
      c3_free(out_c);
      ret_i = 0;
    }

    u3z(res); u3z(sam); u3z(pro);
  }

  return ret_i;
}

/* _test_slaw_nul(): %p text with an embedded NUL is rejected (u3_none,
** a fall back to the Hoon), not accepted as the prefix (#1143).
*/
static c3_i
_test_slaw_nul(void)
{
  c3_i    ret_i = 1;
  c3_y    byt[9] = { '~', 'z', 'o', 'd', 0, 'j', 'u', 'n', 'k' };
  u3_noun txt = u3i_bytes(9, byt);
  u3_noun cor = u3nc(0, u3nc(u3nc('p', txt), 0));   //  sample [mod txt]
  u3_noun pro = u3we_slaw(cor);

  if ( u3_none != pro ) {
    fprintf(stderr, "slaw: %%p with an embedded NUL should be u3_none\r\n");
    ret_i = 0;
    u3z(pro);
  }

  u3z(cor);
  return ret_i;
}

/* _test_blake3_dirty(): leave a pattern in stack and loom memory, where
** the next call's frames and allocations will find it.
*/
static void __attribute__((noinline))
_test_blake3_dirty(void)
{
  volatile c3_y buf_y[4096];

  memset((c3_y*)buf_y, 0xa5, sizeof(buf_y));

  for ( c3_w i_w = 1; i_w < 8; i_w++ ) {
    c3_w* wor_w = u3a_walloc(i_w + 4);
    memset(wor_w, 0xa5, (c3_z)(i_w + 4) * sizeof(c3_w));
    u3a_wfree(wor_w);
  }
}

/* _test_blake3_hash(): +hash:blake3 of any length is the first bytes of
** the 32-byte hash, nothing after them (#1185).
*/
static c3_i
_test_blake3_hash(void)
{
  //  BLAKE3("abc"), the reference implementation's test vector
  //
  static const c3_y exp_y[32] = {
    0x64, 0x37, 0xb3, 0xac, 0x38, 0x46, 0x51, 0x33,
    0xff, 0xb6, 0x3b, 0x75, 0x27, 0x3a, 0x8d, 0xb5,
    0x48, 0xc5, 0x58, 0x46, 0x5d, 0x79, 0xdb, 0x03,
    0xfd, 0x35, 0x9c, 0x6c, 0xd5, 0xbd, 0x9d, 0x85,
  };
  //  the IV, as the core's chaining value
  //
  static const c3_y ivy_y[32] = {
    0x67, 0xe6, 0x09, 0x6a, 0x85, 0xae, 0x67, 0xbb,
    0x72, 0xf3, 0x6e, 0x3c, 0x3a, 0xf5, 0x4f, 0xa5,
    0x7f, 0x52, 0x0e, 0x51, 0x8c, 0x68, 0x05, 0x9b,
    0xab, 0xd9, 0x83, 0x1f, 0x19, 0xcd, 0xe0, 0x5b,
  };
  c3_i ret_i = 1;

  for ( c3_w out_w = 0; out_w <= 9; out_w++ ) {
    //  [battery [[out msg] [battery [[key flags] context]]]]
    //
    u3_noun cor = u3nc(0, u3nc(u3nc(out_w, u3nc(3, u3i_bytes(3, (c3_y*)"abc"))),
                               u3nc(0, u3nc(u3nc(u3i_bytes(32, ivy_y), 0), 0))));
    u3_noun exp = u3i_bytes(out_w, exp_y);
    u3_noun pro;

    _test_blake3_dirty();
    pro = u3we_blake3_hash(cor);

    if ( c3n == u3r_sing(exp, pro) ) {
      fprintf(stderr, "blake3: %" PRIc3_w " bytes: wrong product\r\n", out_w);
      u3m_p("expected", exp);
      u3m_p("produced", pro);
      ret_i = 0;
    }

    u3z(pro);
    u3z(exp);
    u3z(cor);
  }

  return ret_i;
}

/* _test_json_de_array(): a parse error inside an array returns ~, and the
** happy path still parses. The fix guards the error-path free of the
** array frame's borrowed tail pointer (#1142); this is a smoke test of
** the error path (the loom corruption it guards against is
** layout-dependent and only reliably bails on a large, populated loom).
*/
static c3_i
_test_json_de_array(void)
{
  c3_i ret_i = 1;

  {
    u3_noun inp = u3i_string("[1,2");
    u3_noun pro = u3qe_json_de(inp);

    if ( u3_nul != pro ) {
      fprintf(stderr, "json_de: unterminated array should be ~\r\n");
      ret_i = 0;
    }
    u3z(inp); u3z(pro);
  }

  {
    u3_noun inp = u3i_string("[1,2]");
    u3_noun pro = u3qe_json_de(inp);

    if ( (c3n == u3du(pro)) || (u3_nul != u3h(pro)) ) {
      fprintf(stderr, "json_de: happy path should parse to [~ json]\r\n");
      ret_i = 0;
    }
    u3z(inp); u3z(pro);
  }

  return ret_i;
}

/* _json_en_double(): [%a ~[a a]] [n] times over, from [a]: a noun of
** 3n cells more than [a], whose json is 2^n copies of [a]'s.
*/
static u3_noun
_json_en_double(u3_noun a, c3_w n_w)
{
  while ( n_w-- ) {
    a = u3nc(c3__a, u3nt(u3k(a), a, u3_nul));
  }
  return a;
}

/* _json_en_meme(): [a]'s json is larger than the loom: the jet bails
** %meme, as the arm does when it runs out of memory.
*/
static c3_i
_json_en_meme(const c3_c* cap_c, u3_noun a)
{
  u3_noun pro = u3m_soft(0, u3qe_json_en, a);
  c3_i  ret_i = 1;

  if ( c3__meme != u3h(pro) ) {
    fprintf(stderr, "json_en: %s: expected %%meme\r\n", cap_c);
    u3m_p("got", u3h(pro));
    ret_i = 0;
  }

  u3z(pro);
  return ret_i;
}

/* _test_json_en_size(): the output's length is measured without
** wrapping, and the measure stops once it passes the loom (it costs
** the output's size, not the noun's, since subtrees can be shared).
*/
static c3_i
_test_json_en_size(void)
{
  c3_i ret_i = 1;

  //  a 64 KB number 2^16 times: 2^32 + 3 * (2^16 - 1) bytes, which a
  //  32-bit length wraps to 196,605
  //
  {
    u3i_slab sab_u;
    u3i_slab_bare(&sab_u, 3, 1 << 16);
    memset(sab_u.buf_y, '1', 1 << 16);

    u3_noun num = u3nc(c3__n, u3i_slab_mint_bytes(&sab_u));
    ret_i &= _json_en_meme("wrap", _json_en_double(num, 16));
  }

  //  2^100 copies of "1": nothing could ever measure it all
  //
  ret_i &= _json_en_meme("deep", _json_en_double(u3nc(c3__n, '1'), 100));

  //  small outputs are unchanged
  //
  {
    u3_noun a   = _json_en_double(u3nc(c3__s, u3i_string("a\"")), 2);
    u3_noun pro = u3qe_json_en(a);
    u3_noun exp = u3i_string("[[\"a\\\"\",\"a\\\"\"],[\"a\\\"\",\"a\\\"\"]]");

    if ( c3n == u3r_sing(exp, pro) ) {
      fprintf(stderr, "json_en: small output differs\r\n");
      u3m_p("got", pro);
      ret_i = 0;
    }
    u3z(a); u3z(pro); u3z(exp);
  }

  return ret_i;
}

static c3_i
_cut_check(c3_g a_g, u3_atom b, u3_atom c, u3_atom d,
           u3_atom exp, const c3_c* cas_c)
{
  u3_atom pro = u3qc_cut(a_g, b, c, d);
  c3_i  ret_i = 1;

  if ( c3n == u3r_sing(exp, pro) ) {
    fprintf(stderr, "test cut fail: %s\r\n", cas_c);
    u3m_p("expected", exp);
    u3m_p("got", pro);
    ret_i = 0;
  }

  u3z(b); u3z(c); u3z(exp); u3z(pro);
  return ret_i;
}

static c3_i
_test_cut(void)
{
  c3_i    ret_i = 1;
  u3_atom d     = u3qc_bex(100);   //  101 bits

  ret_i &= _cut_check(0, 0, 0, d, 0, "zero width");
  ret_i &= _cut_check(0, 100, 1, d, 1, "top bit");
  ret_i &= _cut_check(0, 101, 1, d, 0, "past the end");
  ret_i &= _cut_check(0, 0, 101, d, u3k(d), "whole atom");
  ret_i &= _cut_check(0, 64, 1000, d, u3qc_bex(36), "clamped width");

  //  an offset or width wider than a word used to bail %fail;
  //  hoon's +cut gives 0 or the rest of the atom
  //
  ret_i &= _cut_check(0, 0, u3qc_bex(40), d, u3k(d), "huge width");
  ret_i &= _cut_check(0, 64, u3qc_bex(40), d, u3qc_bex(36),
                      "huge width at offset");
  ret_i &= _cut_check(0, u3qc_bex(40), 1, d, 0, "huge offset");
  ret_i &= _cut_check(0, u3qc_bex(40), u3qc_bex(40), d, 0,
                      "huge offset and width");

  //  .b + .c used to wrap around a word and skip the clamp
  //
  ret_i &= _cut_check(0, 64, u3i_word((c3_w)0 - 16), d, u3qc_bex(36),
                      "width that wraps");

  u3z(d);
  return ret_i;
}

static c3_i
_test_rub(void)
{
  c3_i ret_i = 1;

  //  40 leading zeros claim a 2^39-bit value: the jet used to bail
  //  %fail, which +mole can't catch.  hoon gives [(add 80 (bex 39)) 0]
  //
  {
    u3_atom b   = u3qc_bex(40);
    u3_atom e   = u3qc_bex(39);
    u3_noun pro = u3qe_rub(0, b);
    u3_noun exp = u3nc(u3qa_add(80, e), 0);

    if ( c3n == u3r_sing(exp, pro) ) {
      fprintf(stderr, "test rub fail: (rub 0 (bex 40))\r\n");
      u3m_p("got", pro);
      ret_i = 0;
    }

    u3z(b); u3z(e); u3z(pro); u3z(exp);
  }

  //  a well-formed +mat still decodes
  //
  {
    u3_noun mat = u3qe_mat(c3__ames);
    u3_noun pro = u3qe_rub(0, u3t(mat));
    u3_noun exp = u3nc(u3k(u3h(mat)), c3__ames);

    if ( c3n == u3r_sing(exp, pro) ) {
      fprintf(stderr, "test rub fail: (rub 0 q:(mat %%ames))\r\n");
      u3m_p("got", pro);
      ret_i = 0;
    }

    u3z(mat); u3z(pro); u3z(exp);
  }

  return ret_i;
}

/* _lug_check(): run +lug on [e a] with f32 options, compare to [exp].
**   p=24, v=-149, w=253, so emx is --104 and lfn is [--104 0xff.ffff].
**   @s atoms: --n is 2n, -n is 2n-1.
*/
static c3_i
_lug_check(c3_m t_m, c3_w e_w, c3_w a_w, u3_noun exp, const c3_c* cas_c)
{
  u3_noun a   = u3nc(e_w, a_w);
  u3_noun b   = u3nt(u3nt(24, 297, 253), c3__z, c3__d);
  u3_noun pro = u3qef_lug(a, b, t_m, c3y);
  c3_i  ret_i = 1;

  if ( c3n == u3r_sing(exp, pro) ) {
    fprintf(stderr, "test lug fail: %s\r\n", cas_c);
    u3m_p("expected", exp);
    u3m_p("got", pro);
    ret_i = 0;
  }

  u3z(a); u3z(b); u3z(exp); u3z(pro);
  return ret_i;
}

static c3_i
_test_lug(void)
{
  c3_i ret_i = 1;

  //  2 * MAX (exponent --105) overflows: toward zero saturates,
  //  every other direction gives infinity (urbit/urbit#7426)
  //
  ret_i &= _lug_check(c3__fl, 210, 0xffffff,
                      u3nq(c3__f, c3y, 208, 0xffffff), "%fl overflow");
  ret_i &= _lug_check(c3__sm, 210, 0xffffff,
                      u3nq(c3__f, c3y, 208, 0xffffff), "%sm overflow");
  ret_i &= _lug_check(c3__ce, 210, 0xffffff, u3nc(c3__i, c3y), "%ce overflow");
  ret_i &= _lug_check(c3__lg, 210, 0xffffff, u3nc(c3__i, c3y), "%lg overflow");
  ret_i &= _lug_check(c3__ne, 210, 0xffffff, u3nc(c3__i, c3y), "%ne overflow");

  //  MAX itself is in range in every direction
  //
  ret_i &= _lug_check(c3__fl, 208, 0xffffff,
                      u3nq(c3__f, c3y, 208, 0xffffff), "%fl max");
  ret_i &= _lug_check(c3__ce, 208, 0xffffff,
                      u3nq(c3__f, c3y, 208, 0xffffff), "%ce max");

  return ret_i;
}

/* _test_rand(): xorshift64, a fixed sequence.
*/
static c3_d
_test_rand(c3_d* sed_d)
{
  c3_d x_d = *sed_d;
  x_d ^= x_d << 13;
  x_d ^= x_d >> 7;
  x_d ^= x_d << 17;
  return *sed_d = x_d;
}

/* _test_rand_atom(): an atom of [len_w] words, its top word nonzero:
**                    random, all ones, or alternating (kin_w).
*/
static u3_atom
_test_rand_atom(c3_d* sed_d, c3_w len_w, c3_w kin_w)
{
  c3_w* buf_w = c3_malloc(len_w * sizeof(c3_w));
  u3_atom pro;

  for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
    switch ( kin_w ) {
      case 0:  buf_w[i_w] = (c3_w)_test_rand(sed_d); break;
      case 1:  buf_w[i_w] = ~(c3_w)0; break;
      default: buf_w[i_w] = (i_w & 1) ? 0 : ~(c3_w)0; break;
    }
  }
  if ( !buf_w[len_w - 1] ) {
    buf_w[len_w - 1] = 1;
  }

  pro = u3i_words(len_w, buf_w);
  c3_free(buf_w);
  return pro;
}

/* _test_bitwise_one(): +dis, +con and +mix's drivers against mpz.
*/
static c3_i
_test_bitwise_one(u3_atom a, u3_atom b)
{
  c3_i    ret_i = 1;
  mpz_t   a_mp, b_mp, x_mp;
  u3_atom ea, eo, ex, pa, po, px;

  u3r_mp(a_mp, a);
  u3r_mp(b_mp, b);
  mpz_init(x_mp);
  mpz_and(x_mp, a_mp, b_mp);  ea = u3i_mp(x_mp);
  mpz_init(x_mp);
  mpz_ior(x_mp, a_mp, b_mp);  eo = u3i_mp(x_mp);
  mpz_init(x_mp);
  mpz_xor(x_mp, a_mp, b_mp);  ex = u3i_mp(x_mp);
  mpz_clear(a_mp);
  mpz_clear(b_mp);

  pa = u3qc_dis(a, b);
  po = u3qc_con(a, b);
  px = u3qc_mix(a, b);

  if (  (c3n == u3r_sing(ea, pa))
     || (c3n == u3r_sing(eo, po))
     || (c3n == u3r_sing(ex, px)) )
  {
    fprintf(stderr, "test jets: bitwise: %" PRIc3_w " and %" PRIc3_w " words: %s%s%s\r\n",
                    u3r_met(u3a_word_bits_log, a), u3r_met(u3a_word_bits_log, b),
                    _(u3r_sing(ea, pa)) ? "" : " dis",
                    _(u3r_sing(eo, po)) ? "" : " con",
                    _(u3r_sing(ex, px)) ? "" : " mix");
    ret_i = 0;
  }

  u3z(ea); u3z(eo); u3z(ex); u3z(pa); u3z(po); u3z(px);
  return ret_i;
}

/* _test_bitwise(): +dis, +con and +mix against mpz: zero, direct atoms,
**                  1 to 300 words both ways, and +mix's cancelling tops.
*/
static c3_i
_test_bitwise(void)
{
  c3_i ret_i = 1;
  c3_d sed_d = 0x3c6ef372fe94f82bULL;
  c3_w len_w[] = { 1, 2, 3, 5, 17, 64, 300 };
  c3_w num_w   = sizeof(len_w) / sizeof(len_w[0]);
  u3_atom dir_u[] = { 0, 1, 0x55, 0x7fff, u3a_direct_max - 1, u3a_direct_max };
  c3_w    dir_w   = sizeof(dir_u) / sizeof(dir_u[0]);

  for ( c3_w i_w = 0; i_w < num_w; i_w++ ) {
    for ( c3_w j_w = 0; j_w < num_w; j_w++ ) {
      for ( c3_w kin_w = 0; kin_w < 3; kin_w++ ) {
        u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], kin_w);
        u3_atom b = _test_rand_atom(&sed_d, len_w[j_w], (kin_w + 1) % 3);

        ret_i &= _test_bitwise_one(a, b);
        ret_i &= _test_bitwise_one(b, a);
        u3z(a); u3z(b);
      }
    }

    //  +mix: equal, and equal but in the lowest word
    //
    {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], 0);
      u3_atom b = u3qc_mix(a, 1);
      ret_i &= _test_bitwise_one(a, a);
      ret_i &= _test_bitwise_one(a, b);
      u3z(a); u3z(b);
    }

    for ( c3_w d_w = 0; d_w < dir_w; d_w++ ) {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], d_w % 3);
      ret_i &= _test_bitwise_one(a, dir_u[d_w]);
      ret_i &= _test_bitwise_one(dir_u[d_w], a);
      u3z(a);
    }
  }

  for ( c3_w i_w = 0; i_w < dir_w; i_w++ ) {
    for ( c3_w j_w = 0; j_w < dir_w; j_w++ ) {
      ret_i &= _test_bitwise_one(dir_u[i_w], dir_u[j_w]);
    }
  }

  return ret_i;
}

/* _test_tree(): +by and +in jets on nouns that aren't maps or sets.
**
**   a jet returns what its formula returns and crashes where it
**   crashes, whatever the sample. these are cases where the formula
**   returns: it doesn't read the part of the noun that is missing,
**   or (+int:in) the treap is out of order.
*/
static c3_i
_tree_is(const c3_c* cap_c, u3_noun pro, u3_noun exp)
{
  c3_i ret_i = ( c3y == u3r_sing(pro, exp) );

  if ( !ret_i ) {
    fprintf(stderr, "test jets: tree: %s: failed\r\n", cap_c);
  }

  u3z(pro); u3z(exp);
  return ret_i;
}

static c3_i
_test_tree(void)
{
  c3_i ret_i = 1;

  //  through 135, +int:in swaps when the root of [a] doesn't come
  //  first in +mor; after it, it splits [a] around the root of [b]
  //
  {
    u3_noun a = u3nt(4, u3nt(2, 0, 0), 0);
    u3_noun b = u3nt(3, 0, u3nt(2, 0, 0));

    ret_i &= _tree_is("int:in 135", u3qdi_int_135(a, b), u3nt(2, 0, 0));
    ret_i &= _tree_is("int:in", u3qdi_int(a, b), u3_nul);
    u3z(a); u3z(b);
  }

  //  a node without children, found by its key
  //
  {
    u3_noun a = u3nc(5, 7);
    u3_noun b = u3nc(u3nc(1, 2), 7);

    ret_i &= _tree_is("bif:in", u3qdi_bif(a, 5), 7);
    ret_i &= _tree_is("put:in", u3qdi_put(a, 5), u3k(a));
    ret_i &= _tree_is("bif:by", u3qdb_bif(b, 1), 7);
    ret_i &= _tree_is("put:by same", u3qdb_put(b, 1, 2), u3k(b));
    ret_i &= _tree_is("put:by new", u3qdb_put(b, 1, 3),
                                     u3nc(u3nc(1, 3), 7));
    u3z(a); u3z(b);
  }

  //  +apt:by reads a key only to compare it
  //
  {
    u3_noun a = u3nt(7, 0, 0);

    ret_i &= _tree_is("apt:by", u3qdb_apt(a), c3y);
    u3z(a);
  }

  //  +apt:in is false at a bound before it reads the children
  //
  {
    c3_w x_w = 1, y_w = 2;

    while (  (c3n == u3qc_mor(x_w, y_w))
          || (c3y == u3qc_gor(y_w, x_w)) )
    {
      if ( ++y_w == 64 ) { x_w++; y_w = 1; }
    }

    u3_noun a = u3nt(x_w, u3nc(y_w, 9), 0);

    ret_i &= _tree_is("apt:in", u3qdi_apt(a), c3n);
    u3z(a);
  }

  //  +del reads the children of the side it rotates up only
  //
  {
    c3_w x_w = 1, y_w = 2;   //  +mor of [x y], the first of them roots

    if ( c3n == u3qc_mor(x_w, y_w) ) { x_w = 2; y_w = 1; }

    {
      u3_noun l = u3nt(x_w, 0, 0);
      u3_noun r = u3nc(y_w, 9);
      u3_noun a = u3nt(3, u3k(l), u3k(r));

      ret_i &= _tree_is("del:in left", u3qdi_del(a, 3),
                                       u3nt(x_w, 0, u3k(r)));
      u3z(a);
      a = u3nt(3, u3k(r), u3k(l));
      ret_i &= _tree_is("del:in right", u3qdi_del(a, 3),
                                        u3nt(x_w, u3k(r), 0));
      u3z(a); u3z(l); u3z(r);
    }

    {
      u3_noun l = u3nt(u3nc(x_w, 0), 0, 0);
      u3_noun r = u3nc(u3nc(y_w, 0), 9);
      u3_noun a = u3nt(u3nc(3, 0), u3k(l), u3k(r));

      ret_i &= _tree_is("del:by left", u3qdb_del(a, 3),
                                       u3nt(u3nc(x_w, 0), 0, u3k(r)));
      u3z(a);
      a = u3nt(u3nc(3, 0), u3k(r), u3k(l));
      ret_i &= _tree_is("del:by right", u3qdb_del(a, 3),
                                        u3nt(u3nc(x_w, 0), u3k(r), 0));
      u3z(a); u3z(l); u3z(r);
    }
  }

  return ret_i;
}

// Individual puts independently specify the entire canonical tree and the
// winning map value for every key, including distinct keys with equal mugs.
static void
_test_bulk_trees(void)
{
  const unsigned sizes[] = {0, 1, 2, 31, 32, 33, 255, 1024};
  for ( size_t i = 0; i < sizeof(sizes) / sizeof(*sizes); i++ ) {
    u3_noun keys = u3_nul, pairs = u3_nul, set = u3_nul, map = u3_nul;
    for ( unsigned j = sizes[i]; j > 0; --j ) {
      u3_noun key;
      switch ( j % 7 ) {
        case 0: key = u3i_chub(UINT64_C(0xc001d00d0000b33f)); break;
        case 1: key = u3i_chub(UINT64_C(0xc001d00d00012a3e)); break;
        case 2: key = u3nc(j % 11, j % 5); break;
        case 3: case 4: key = 0; break;
        default: key = j; break;
      }
      keys = u3nc(u3k(key), keys);
      pairs = u3nc(u3nc(key, j), pairs);
    }
    for ( u3_noun rest = pairs; rest; rest = u3t(rest) ) {
      u3_noun pair = u3h(rest), key = u3h(pair);
      u3_noun next_set = u3qdi_put(set, key);
      u3_noun next_map = u3qdb_put(map, key, u3t(pair));
      u3z(set); u3z(map);
      set = next_set; map = next_map;
    }
    u3_noun built_set = u3qdi_gas(u3_nul, keys);
    u3_noun built_map = u3qdb_gas(u3_nul, pairs);
    u3_assert(c3y == u3r_sing(set, built_set));
    u3_assert(c3y == u3r_sing(map, built_map));
    u3_noun projected = u3qdb_key(map);
    u3_assert(c3y == u3r_sing(projected, set));
    u3z(projected);
    u3z(built_set); u3z(built_map);
    u3z(set); u3z(map); u3z(keys); u3z(pairs);
  }
  // Equal heap priorities for different mugs. gor places 136618 first,
  // while the mor tie is decided by dor in favor of 114115.
  u3_noun x = 114115, y = 136618;
  u3_assert(u3r_mug(x) > u3r_mug(y));
  u3_assert(u3r_mug_word(u3r_mug(x)) == u3r_mug_word(u3r_mug(y)));
  u3_noun tie_keys = u3nc(y, u3nc(x, 0));
  u3_noun tie_set = u3qdi_gas(0, tie_keys);
  u3_noun tie_want = u3nt(x, u3nt(y, 0, 0), 0);
  u3_assert(c3y == u3r_sing(tie_set, tie_want));
  u3z(tie_keys); u3z(tie_set); u3z(tie_want);

  // A noncanonical map can place the same key on either side. Through
  // 135 the arm inserts each key, and after it copies the map's shape.
  u3_noun list = u3nc(4, u3nc(7, 0));
  u3_noun expected = u3qdi_gas(0, list);
  u3_noun tree = u3nt(u3nc(7, 0), u3nt(u3nc(7, 1), 0, 0),
                                    u3nt(u3nc(4, 2), 0, 0));
  u3_noun actual = u3qdb_key_135(tree);
  u3_assert(c3y == u3r_sing(expected, actual));
  u3z(expected); u3z(actual);
  expected = u3nt(7, u3nt(7, 0, 0), u3nt(4, 0, 0));
  actual   = u3qdb_key(tree);
  u3_assert(c3y == u3r_sing(expected, actual));
  u3z(list); u3z(expected); u3z(tree); u3z(actual);

}

static void
_test_tree_find(void)
{
  u3_noun a = u3i_chub(UINT64_C(0xc001d00d0000b33f));
  u3_noun b = u3i_chub(UINT64_C(0xc001d00d00012a3e));
  u3_assert(u3r_mug(a) == u3r_mug(b));
  u3_noun map = u3kdb_put(u3kdb_put(0, u3k(a), 0), u3k(b), u3k(b));
  u3_assert(0 == u3qdb_git(map, a));
  u3_assert(u3_none == u3qdb_git(map, 0));
  u3_assert(c3y == u3qdb_has(map, b));

  // Deletion distinguishes the keys even though both treap ranks collide.
  u3_noun rest = u3qdb_del(map, a);
  u3_noun want = u3qdb_put(0, b, b);
  u3_assert(c3y == u3r_sing(rest, want));
  u3z(rest); u3z(want);

  // The result owns its value after both the map and the key are released.
  u3_noun got = u3kdb_get(map, b);
  u3_assert(u3r_chub(0, got) == UINT64_C(0xc001d00d00012a3e));
  u3z(got);

  // An equal root returns before its branches are inspected.
  u3_noun set = u3nc(a, 17);
  u3_noun key = u3i_chub(UINT64_C(0xc001d00d0000b33f));
  u3_assert(c3y == u3qdi_has(set, key));
  u3z(set); u3z(key);
}

static void
_test_put_rotation(void)
{
  // An equal-key put still rotates an out-of-order ancestor.
  u3_noun top = 1, key = 2;
  if ( c3y == u3qc_mor(top, key) ) {
    top = 2;
    key = 1;
  }
  c3_o left_o = u3qc_gor(key, top);
  for ( c3_t map_t = 0; map_t < 2; map_t++ ) {
    u3_noun node = map_t ? u3nc(top, 10) : top;
    u3_noun item = map_t ? u3nc(key, 20) : key;
    u3_noun child = u3nt(u3k(item), 0, 0);
    u3_noun tree = (c3y == left_o) ? u3nt(u3k(node), child, 0)
                                   : u3nt(u3k(node), 0, child);
    u3_noun leaf = u3nt(node, 0, 0);
    u3_noun want = (c3y == left_o) ? u3nt(item, 0, leaf)
                                   : u3nt(item, leaf, 0);
    u3_noun got = map_t ? u3qdb_put(tree, key, 20) : u3qdi_put(tree, key);
    u3_assert(c3y == u3r_sing(got, want));
    u3z(got); u3z(want); u3z(tree);
  }
}

static void
_test_bif_del(void)
{
  u3_noun map = 0, set = 0;
  for ( c3_w i = 0; i < 64; i++ ) {
    map = u3kdb_put(map, i, i + 1);
    set = u3kdi_put(set, i);
  }

  for ( c3_w key = 0; key <= 64; key++ ) {
    u3_noun maps[2] = {0}, sets[2] = {0};
    for ( c3_w i = 0; i < 64; i++ ) {
      if ( i != key ) {
        c3_o side = u3qc_gor(i, key);
        maps[side] = u3kdb_put(maps[side], i, i + 1);
        sets[side] = u3kdi_put(sets[side], i);
      }
    }
    u3_noun m = u3qdb_bif(map, key);
    u3_noun t = u3qdi_bif(set, key);
    u3_assert(c3y == u3r_sing(u3h(m), maps[0]));
    u3_assert(c3y == u3r_sing(u3t(m), maps[1]));
    u3_assert(c3y == u3r_sing(u3h(t), sets[0]));
    u3_assert(c3y == u3r_sing(u3t(t), sets[1]));
    u3z(m); u3z(t);

    m = u3qdb_del(map, key); t = u3qdi_del(set, key);
    u3_noun want_m = u3qdb_uni(maps[0], maps[1]);
    u3_noun want_t = u3qdi_uni(sets[0], sets[1]);
    u3_assert(c3y == u3r_sing(m, want_m) && c3y == u3r_sing(t, want_t));
    if ( key == 64 ) u3_assert(m == map && t == set);
    u3z(m); u3z(t); u3z(want_m); u3z(want_t);
    u3z(maps[0]); u3z(maps[1]); u3z(sets[0]); u3z(sets[1]);
  }
  u3z(map); u3z(set);
}

static void
_test_map_union(void)
{
  u3_noun a = 0, b = 0, want = 0;
  for ( c3_w i = 0; i < 2048; ++i ) {
    u3_noun key = i;
    switch ( i ) {
      case 0: key = u3i_chub(UINT64_C(0xc001d00d0000b33f)); break;
      case 1: key = u3i_chub(UINT64_C(0xc001d00d00012a3e)); break;
      case 2: key = 114115; break;
      case 3: key = 136618; break;
    }
    if ( !(i & 1) || !(i % 5) ) a = u3kdb_put(a, u3k(key), 11);
    if ( (i & 1) || !(i % 5) ) b = u3kdb_put(b, u3k(key), 22);
    want = u3kdb_put(want, key, ((i & 1) || !(i % 5)) ? 22 : 11);
  }
  u3_noun got = u3qdb_uni(a, b);
  u3_assert(c3y == u3r_sing(got, want));
  u3z(got);

  // Independently allocated equal keys may exceed the streaming tie budget.
  u3_noun ka = 0, kb = 0;
  for ( c3_w i = 0; i < 96; ++i ) {
    ka = u3nc(i, ka);
    kb = u3nc(i, kb);
  }
  a = u3kdb_put(a, ka, 33);
  b = u3kdb_put(b, u3k(kb), 44);
  want = u3kdb_put(want, kb, 44);
  got = u3kdb_uni(a, b);
  u3_assert(c3y == u3r_sing(got, want));
  u3z(got); u3z(want);
}

static void
_test_tree_difference(void)
{
  for ( c3_t map_t = 0; map_t < 2; map_t++ ) {
    u3_noun lo = map_t ? u3nc(1, 11) : 1;
    u3_noun hi = map_t ? u3nc(4, 44) : 4;
    // gor orders 1, 2, 4. Joining across the absent key promotes 4 by mor.
    // Through 135 the arm splits the tree around each key of the mask
    // and joins it again; after it, a tree the mask takes nothing from
    // is produced as it is.
    u3_noun tree = u3nt(u3k(lo), 0, u3nt(u3k(hi), 0, 0));
    u3_noun mask = u3nt(map_t ? u3nc(2, 22) : 2, 0, 0);
    u3_noun want = u3nt(hi, u3nt(lo, 0, 0), 0);
    u3_noun got = map_t ? u3qdb_dif_135(tree, mask) : u3qdi_dif_135(tree, mask);
    u3_assert(c3y == u3r_sing(got, want));
    u3z(got);
    got = map_t ? u3qdb_dif(tree, mask) : u3qdi_dif(tree, mask);
    u3_assert(got == tree);
    u3z(got); u3z(want); u3z(mask); u3z(tree);
  }
}

static void
_test_tree_intersection(void)
{
  u3_noun maps[2] = {0}, sets[2] = {0};
  u3_noun common = 0, values[2] = {0};
  for ( c3_w i = 0; i < 1024; ++i ) {
    for ( c3_w side = 0; side < 2; ++side ) {
      if ( (i & 1) == side || !(i % 3) ) {
        maps[side] = u3kdb_put(maps[side], i, i + side);
        sets[side] = u3kdi_put(sets[side], i);
      }
      if ( !(i % 3) ) values[side] = u3kdb_put(values[side], i, i + side);
    }
    if ( !(i % 3) ) common = u3kdi_put(common, i);
  }
  for ( c3_w side = 0; side < 2; ++side ) {
    u3_noun map = u3qdb_int(maps[1 - side], maps[side]);
    u3_noun set = u3qdi_int(sets[1 - side], sets[side]);
    u3_assert(c3y == u3r_sing(map, values[side]));
    u3_assert(c3y == u3r_sing(set, common));
    u3z(map); u3z(set);
  }
  u3_noun leaf = u3kdb_put(0, 27, 42);
  u3_noun from_tree = u3qdb_int(leaf, maps[0]);
  u3_noun from_leaf = u3qdb_int(maps[0], leaf);
  u3_assert(27 == u3t(u3h(from_tree)));
  u3_assert(c3y == u3r_sing(from_leaf, leaf));
  u3z(from_tree); u3z(from_leaf); u3z(leaf); u3z(common);
  for ( c3_w side = 0; side < 2; ++side ) {
    u3z(maps[side]); u3z(sets[side]); u3z(values[side]);
  }
}

//  _tree_ran(): the state of the generator, seeded for each case
//
static c3_d _tree_ran_d;

/* _tree_ran(): a pseudo-random number below [top_w].
*/
static c3_w
_tree_ran(c3_w top_w)
{
  _tree_ran_d = (_tree_ran_d * 6364136223846793005ULL)
              + 1442695040888963407ULL;
  return (c3_w)((_tree_ran_d >> 33) % top_w);
}

/* _tree_key(): a random key: small atoms, atoms whose mugs are equal in
**              pairs, cells, indirect atoms.
*/
static u3_noun
_tree_key(void)
{
  //  six pairs of atoms, each pair with one mug
  //
  static const c3_w par_w[] = {
    228527, 258008, 169944, 256044,  95208, 232580,
    123098, 231643,  11165, 222228, 114115, 136618
  };
  u3_noun hed;
  c3_w    ran_w;

  switch ( _tree_ran(10) ) {
    case 0: case 1: case 2: {
      return _tree_ran(40);
    }

    case 3: case 4: {
      return par_w[_tree_ran(12)];
    }

    case 5: {
      hed = par_w[_tree_ran(12)];
      return u3nc(hed, _tree_ran(2));
    }

    case 6: {
      hed = _tree_ran(4);
      return u3nc(hed, _tree_ran(4));
    }

    case 7: {
      return u3i_chub(0xc001d00d00000000ULL
                      + (_tree_ran(2) ? 0xb33f : 0x12a3e));
    }

    case 8: {
      ran_w = _tree_ran(1000);
      return u3i_chub((0x100000000ULL * (1 + ran_w)) + _tree_ran(7));
    }

    default: {
      return _tree_ran(100000);
    }
  }
}

/* _tree_size(): a random size, mostly small.
*/
static c3_w
_tree_size(void)
{
  switch ( _tree_ran(8) ) {
    case 0: case 1: case 2: return _tree_ran(6);
    case 3: case 4:         return _tree_ran(40);
    case 5: case 6:         return 100 + _tree_ran(300);
    default:                return 300 + _tree_ran(900);
  }
}

/* _tree_list(): a list of [len_w] random keys, or key-value pairs.
*/
static u3_noun
_tree_list(c3_w len_w, c3_t map_t)
{
  u3_noun lis = u3_nul;
  u3_noun key;

  while ( len_w-- ) {
    key = _tree_key();
    lis = u3nc(map_t ? u3nc(key, _tree_ran(3)) : key, lis);
  }

  return lis;
}

/* _tree_bend(): [a] with one node out of order; retains [a].
*/
static u3_noun
_tree_bend(u3_noun a, c3_t map_t)
{
  u3_noun n, l, r, key;

  if ( u3_nul == a ) {
    return u3_nul;
  }

  u3x_trel(a, &n, &l, &r);

  switch ( _tree_ran(14) ) {
    case 0: {
      return u3nt(u3k(n), u3k(r), u3k(l));
    }

    case 1: {
      key = _tree_key();
      return u3nt(map_t ? u3nc(key, u3k(u3t(n))) : key, u3k(l), u3k(r));
    }

    case 2: {
      return u3nt(u3k(n), u3nt(u3k(n), u3_nul, u3_nul), u3k(r));
    }

    case 3: {
      return u3nt(u3k(n), u3k(l), u3k(l));
    }

    case 4: case 5: case 6: case 7: case 8: {
      return u3nt(u3k(n), _tree_bend(l, map_t), u3k(r));
    }

    default: {
      return u3nt(u3k(n), u3k(l), _tree_bend(r, map_t));
    }
  }
}

/* _tree_keys(): the set of the keys of map [a], in its shape; retains [a].
*/
static u3_noun
_tree_keys(u3_noun a)
{
  u3_noun n, l, r;

  if ( u3_nul == a ) {
    return u3_nul;
  }

  u3x_trel(a, &n, &l, &r);
  return u3nt(u3k(u3h(n)), _tree_keys(l), _tree_keys(r));
}

/* _tree_ops(): every +by and +in jet on maps [a] [b], sets [sa] [sb],
**              key [x], and lists [g] (of pairs) and [h] (of keys);
**              retains them all and keeps nothing.
*/
static void
_tree_ops(u3_noun a,  u3_noun b,  u3_noun sa, u3_noun sb,
          u3_noun x,  u3_noun g,  u3_noun h)
{
  u3z(u3qdb_put(a, x, 1));    u3z(u3qdb_del(a, x));    u3z(u3qdb_get(a, x));
  u3z(u3qdb_has(a, x));       u3z(u3qdb_bif(a, x));    u3z(u3qdb_gas(a, g));
  u3z(u3qdb_key(a));          u3z(u3qdb_apt(a));       u3z(u3qdb_tap(a));
  u3z(u3qdb_uni(a, b));       u3z(u3qdb_int(a, b));    u3z(u3qdb_dif(a, b));
  u3z(u3qdb_uni(b, a));       u3z(u3qdb_int(b, a));    u3z(u3qdb_dif(b, a));
  u3z(u3qdb_uni(a, a));       u3z(u3qdb_int(a, a));    u3z(u3qdb_dif(a, a));

  u3z(u3qdi_put(sa, x));      u3z(u3qdi_del(sa, x));   u3z(u3qdi_has(sa, x));
  u3z(u3qdi_bif(sa, x));      u3z(u3qdi_gas(sa, h));   u3z(u3qdi_apt(sa));
  u3z(u3qdi_tap(sa));
  u3z(u3qdi_uni(sa, sb));     u3z(u3qdi_int(sa, sb));  u3z(u3qdi_dif(sa, sb));
  u3z(u3qdi_uni(sa, sa));     u3z(u3qdi_int(sa, sa));  u3z(u3qdi_dif(sa, sa));

  //  the jets of earlier kelvins, which the tables still register
  //
  u3z(u3qdb_key_135(a));
  u3z(u3qdb_uni_135(a, b));   u3z(u3qdb_int_135(a, b));
  u3z(u3qdb_dif_135(a, b));
  u3z(u3qdb_uni_135(b, a));   u3z(u3qdb_int_135(b, a));
  u3z(u3qdb_dif_135(b, a));
  u3z(u3qdb_uni_135(a, a));   u3z(u3qdb_int_135(a, a));
  u3z(u3qdb_dif_135(a, a));

  u3z(u3qdi_uni_135(sa, sb)); u3z(u3qdi_int_135(sa, sb));
  u3z(u3qdi_dif_135(sa, sb));
  u3z(u3qdi_uni_135(sa, sa)); u3z(u3qdi_int_135(sa, sa));
  u3z(u3qdi_dif_135(sa, sa));
}

/* _test_tree_leaks(): +by and +in jets on random maps and sets, some of
**   them out of order, on the home road and again on an inner road with
**   the samples senior; then a counting sweep with no roots finds what
**   they leaked.
**
**   the cases come from a fixed generator, the same on every platform.
**   raise [num_w] for a longer run.
*/
static c3_i
_test_tree_leaks(void)
{
  c3_w    num_w = 2000;
  c3_w    cas_w, kin_w, len_w, leq_w;
  c3_t    big_t;
  c3_h    wag_h;
  u3_noun lis, ext, a0, b0, a, b, sa, sb, x, g, h;

  for ( cas_w = 0; cas_w < num_w; cas_w++ ) {
    _tree_ran_d = 0x9e3779b97f4a7c15ULL * (cas_w + 1);
    kin_w = _tree_ran(8);
    big_t = !_tree_ran(3);

    //  [a0], a well-formed map; [b0], the same with a few more keys,
    //  or another
    //
    len_w = big_t ? 150 + _tree_ran(800) : _tree_size();
    lis   = _tree_list(len_w, 1);
    a0    = u3qdb_gas(u3_nul, lis);

    if ( !_tree_ran(3) ) {
      ext = _tree_list(_tree_ran(6), 1);
      b0  = u3qdb_gas(a0, ext);
    }
    else {
      len_w = big_t ? 150 + _tree_ran(800) : _tree_size();
      ext   = _tree_list(len_w, 1);
      b0    = u3qdb_gas(u3_nul, ext);
    }

    //  [a] out of order in half the cases, [b] in a quarter
    //
    a  = ( kin_w >= 4 ) ? _tree_bend(a0, 1) : u3k(a0);
    b  = ( kin_w >= 6 ) ? _tree_bend(b0, 1) : u3k(b0);
    sa = _tree_keys(a);
    sb = _tree_keys(b);
    x  = ( (u3_nul != lis) && _tree_ran(2) ) ? u3k(u3h(u3h(lis)))
                                              : _tree_key();
    len_w = !_tree_ran(3) ? 64 + _tree_ran(200) : _tree_ran(10);
    g     = _tree_list(len_w, 1);
    len_w = !_tree_ran(3) ? 64 + _tree_ran(200) : _tree_ran(10);
    h     = _tree_list(len_w, 0);

    _tree_ops(a, b, sa, sb, x, g, h);

    u3m_hate(1 << 18);
    _tree_ops(a, b, sa, sb, x, g, h);
    u3z(u3m_love(u3_nul));

    u3z(lis); u3z(ext); u3z(a0); u3z(b0); u3z(a); u3z(b);
    u3z(sa); u3z(sb); u3z(x); u3z(g); u3z(h);
  }

  //  a counting sweep reports a leak and frees it, so that main()'s
  //  final sweep doesn't crash on it without naming this test
  //
  wag_h = u3C.wag_h;
  u3C.wag_h |= u3o_debug_ram;
  u3m_grab();
  u3C.wag_h = wag_h;

  if ( 0 != (leq_w = u3a_sweep_leaked()) ) {
    fprintf(stderr, "test jets: tree leaks: %" PRIc3_w " words\r\n", leq_w);
    return 0;
  }

  return 1;
}

/* _ord_rand(): xorshift64*, from a fixed seed.
*/
static c3_d _ord_sed_d = 0x9e3779b97f4a7c15ULL;

static c3_d
_ord_rand(void)
{
  c3_d x_d = _ord_sed_d;
  x_d ^= x_d >> 12;
  x_d ^= x_d << 25;
  x_d ^= x_d >> 27;
  _ord_sed_d = x_d;
  return x_d * 0x2545f4914f6cdd1dULL;
}

/* _ord_atom(): an atom from a set whose byte order (+aor) and value order
**   (+dor) disagree, direct and indirect at either width.
*/
static u3_atom
_ord_atom(void)
{
  switch ( _ord_rand() % 10 ) {
    default:
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x100;
    case 3: return 0x102;
    case 4: return 0x201;
    case 5: return u3i_chub(0x0100000000000002ULL);
    case 6: return u3i_chub(0x0200000000000001ULL);
    case 7: return u3i_chub(~0ULL);
    case 8: return u3i_chub(~0ULL - 0xff);
    case 9: {
      c3_y buf_y[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0 };
      buf_y[_ord_rand() % 12] ^= 0x80;
      return u3i_bytes(12, buf_y);
    }
  }
}

/* _ord_noun(): a random noun at most [dep_w] deep.
*/
static u3_noun
_ord_noun(c3_w dep_w)
{
  if ( !dep_w || !(_ord_rand() % 3) ) {
    return _ord_atom();
  }
  else {
    u3_noun hed = _ord_noun(dep_w - 1);
    return u3nc(hed, _ord_noun(dep_w - 1));
  }
}

/* _ord_copy(): [a] (RETAINED) rebuilt, sharing nothing but direct atoms.
*/
static u3_noun
_ord_copy(u3_noun a)
{
  if ( c3y == u3a_is_cat(a) ) {
    return a;
  }
  else if ( c3y == u3a_is_atom(a) ) {
    c3_y buf_y[64];
    c3_w len_w = u3r_met(3, a);
    u3_assert( len_w <= sizeof(buf_y) );
    u3r_bytes(0, len_w, buf_y, a);
    return u3i_bytes(len_w, buf_y);
  }
  else {
    u3_noun hed = _ord_copy(u3h(a));
    return u3nc(hed, _ord_copy(u3t(a)));
  }
}

/* _ord_mutate(): a copy of [a] (RETAINED) changed at one random place.
*/
static u3_noun
_ord_mutate(u3_noun a)
{
  if ( (c3y == u3a_is_atom(a)) || !(_ord_rand() % 4) ) {
    return _ord_noun(2);
  }
  else if ( _ord_rand() & 1 ) {
    u3_noun hed = _ord_mutate(u3h(a));
    return u3nc(hed, _ord_copy(u3t(a)));
  }
  else {
    u3_noun hed = _ord_copy(u3h(a));
    return u3nc(hed, _ord_mutate(u3t(a)));
  }
}

/* _ord_ref_aor(): +aor as the arm is written.
*/
static c3_o
_ord_ref_aor(u3_noun a, u3_noun b)
{
  if ( c3y == u3r_sing(a, b) ) return c3y;
  if ( c3y == u3du(a) ) {
    if ( c3y == u3ud(b) ) return c3n;
    if ( c3y == u3r_sing(u3h(a), u3h(b)) ) {
      return _ord_ref_aor(u3t(a), u3t(b));
    }
    return _ord_ref_aor(u3h(a), u3h(b));
  }
  if ( c3y == u3du(b) ) return c3y;
  {
    c3_w i_w;
    for ( i_w = 0; ; i_w++ ) {
      c3_y c_y = u3r_byte(i_w, a);
      c3_y d_y = u3r_byte(i_w, b);
      if ( c_y != d_y ) return __(c_y < d_y);
    }
  }
}

/* _ord_ref_dor(): +dor as the arm is written.
*/
static c3_o
_ord_ref_dor(u3_noun a, u3_noun b)
{
  if ( c3y == u3r_sing(a, b) ) return c3y;
  if ( c3y == u3du(a) ) {
    if ( c3y == u3ud(b) ) return c3n;
    if ( c3y == u3r_sing(u3h(a), u3h(b)) ) {
      return _ord_ref_dor(u3t(a), u3t(b));
    }
    return _ord_ref_dor(u3h(a), u3h(b));
  }
  if ( c3y == u3du(b) ) return c3y;
  return __(u3r_comp(a, b) < 0);
}

/* _ord_pair(): the jets against the arms, both ways round.
*/
static c3_i
_ord_pair(const c3_c* nam_c, u3_noun a, u3_noun b)
{
  c3_i ret_i = 1;
  c3_o ref_o, jet_o;

#define _ORD_CHECK(arm, x, y)                                         \
  ref_o = _ord_ref_##arm(x, y);                                       \
  jet_o = u3qc_##arm(x, y);                                           \
  if ( ref_o != jet_o ) {                                             \
    fprintf(stderr, #arm ": %s: jet %s, arm %s\r\n", nam_c,           \
                    _(jet_o) ? "&" : "|", _(ref_o) ? "&" : "|");      \
    u3m_p("a", x);                                                    \
    u3m_p("b", y);                                                    \
    ret_i = 0;                                                        \
  }

  _ORD_CHECK(aor, a, b);
  _ORD_CHECK(aor, b, a);
  _ORD_CHECK(dor, a, b);
  _ORD_CHECK(dor, b, a);

#undef _ORD_CHECK

  return ret_i;
}

/* _ord_spine(): [n] cells deep along a path set by [pat_w] (bit i: the
**   i'th step goes into the head), the innermost noun [end] (TRANSFERRED),
**   each off-path child the atom [i].
*/
static u3_noun
_ord_spine(c3_w n_w, c3_w pat_w, u3_noun end)
{
  u3_noun pro = end;
  c3_w    i_w;

  for ( i_w = n_w; i_w--; ) {
    pro = ( (pat_w >> (i_w % 32)) & 1 )
          ? u3nc(pro, i_w)
          : u3nc(i_w, pro);
  }

  return pro;
}

/* _test_mul_one(): u3qa_mul() against mpz_mul(), both orders.
*/
static c3_i
_test_mul_one(u3_atom a, u3_atom b)
{
  c3_i    ret_i = 1;
  mpz_t   a_mp, b_mp;
  u3_atom exp, ab, ba;

  u3r_mp(a_mp, a);
  u3r_mp(b_mp, b);
  mpz_mul(a_mp, a_mp, b_mp);
  mpz_clear(b_mp);
  exp = u3i_mp(a_mp);

  ab = u3qa_mul(a, b);
  ba = u3qa_mul(b, a);

  if ( (c3n == u3r_sing(exp, ab)) || (c3n == u3r_sing(exp, ba)) ) {
    fprintf(stderr, "test jets: mul: %" PRIc3_w " by %" PRIc3_w " words\r\n",
                    u3r_met(u3a_word_bits_log, a), u3r_met(u3a_word_bits_log, b));
    ret_i = 0;
  }

  u3z(exp); u3z(ab); u3z(ba);
  return ret_i;
}

/* _test_mul(): +mul's driver against GMP's mpz_mul(): direct atoms,
**              and indirect ones of 1 to 1,500 words, past the
**              thresholds where mpn_mul() changes algorithm.
*/
static c3_i
_test_mul(void)
{
  c3_i ret_i = 1;
  c3_d sed_d = 0x6a09e667f3bcc909ULL;
  c3_w len_w[] = { 1, 2, 3, 4, 5, 8, 17, 33, 64, 100, 300, 1500 };
  c3_w num_w   = sizeof(len_w) / sizeof(len_w[0]);
  u3_atom dir_u[] = { 0, 1, 2, 3, 0x7fff, u3a_direct_max, u3a_direct_max - 1 };

  for ( c3_w i_w = 0; i_w < num_w; i_w++ ) {
    for ( c3_w j_w = i_w; j_w < num_w; j_w++ ) {
      for ( c3_w kin_w = 0; kin_w < 3; kin_w++ ) {
        u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], kin_w);
        u3_atom b = _test_rand_atom(&sed_d, len_w[j_w], (kin_w + 1) % 3);

        ret_i &= _test_mul_one(a, b);
        u3z(a); u3z(b);
      }
    }

    for ( c3_w d_w = 0; d_w < sizeof(dir_u) / sizeof(dir_u[0]); d_w++ ) {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], 0);
      ret_i &= _test_mul_one(a, dir_u[d_w]);
      u3z(a);
    }
  }

  for ( c3_w i_w = 0; i_w < sizeof(dir_u) / sizeof(dir_u[0]); i_w++ ) {
    for ( c3_w j_w = 0; j_w < sizeof(dir_u) / sizeof(dir_u[0]); j_w++ ) {
      ret_i &= _test_mul_one(dir_u[i_w], dir_u[j_w]);
    }
  }

  return ret_i;
}

/* _test_divide_one(): +div, +mod and +dvr's drivers against mpz.
*/
static c3_i
_test_divide_one(u3_atom a, u3_atom b)
{
  c3_i    ret_i = 1;
  mpz_t   a_mp, b_mp, q_mp, r_mp;
  u3_atom eq, er, q, r, qr;

  u3r_mp(a_mp, a);
  u3r_mp(b_mp, b);
  mpz_init(q_mp);
  mpz_init(r_mp);
  mpz_tdiv_qr(q_mp, r_mp, a_mp, b_mp);
  mpz_clear(a_mp);
  mpz_clear(b_mp);
  eq = u3i_mp(q_mp);
  er = u3i_mp(r_mp);

  q  = u3qa_div(a, b);
  r  = u3qa_mod(a, b);
  qr = u3qc_dvr(a, b);

  if (  (c3n == u3r_sing(eq, q))
     || (c3n == u3r_sing(er, r))
     || (c3n == u3r_sing(eq, u3h(qr)))
     || (c3n == u3r_sing(er, u3t(qr))) )
  {
    fprintf(stderr, "test jets: divide: %" PRIc3_w " by %" PRIc3_w " words\r\n",
                    u3r_met(u3a_word_bits_log, a), u3r_met(u3a_word_bits_log, b));
    ret_i = 0;
  }

  u3z(eq); u3z(er); u3z(q); u3z(r); u3z(qr);
  return ret_i;
}

/* _test_divide(): +div, +mod and +dvr against mpz: direct atoms, one-word
**                 divisors (the top bit set or not), longer ones, and
**                 dividends shorter than, equal to and just over the
**                 divisor.
*/
static c3_i
_test_divide(void)
{
  c3_i ret_i = 1;
  c3_d sed_d = 0xbb67ae8584caa73bULL;
  c3_w len_w[] = { 1, 2, 3, 4, 5, 17, 64, 300 };
  c3_w num_w   = sizeof(len_w) / sizeof(len_w[0]);
  u3_atom dir_u[] = { 1, 2, 3, 7, 0x7fff, u3a_direct_max - 1, u3a_direct_max };
  c3_w    dir_w   = sizeof(dir_u) / sizeof(dir_u[0]);

  for ( c3_w i_w = 0; i_w < num_w; i_w++ ) {
    for ( c3_w j_w = 0; j_w < num_w; j_w++ ) {
      for ( c3_w kin_w = 0; kin_w < 3; kin_w++ ) {
        u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], kin_w);
        u3_atom b = _test_rand_atom(&sed_d, len_w[j_w], (kin_w + 2) % 3);

        ret_i &= _test_divide_one(a, b);
        ret_i &= _test_divide_one(b, a);
        ret_i &= _test_divide_one(a, a);
        u3z(a); u3z(b);
      }
    }

    //  equal lengths, differing only in the lowest word
    //
    {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], 0);
      u3_atom one = 1;
      u3_atom b = u3qa_add(a, one);
      ret_i &= _test_divide_one(a, b);
      ret_i &= _test_divide_one(b, a);
      u3z(a); u3z(b);
    }

    for ( c3_w d_w = 0; d_w < dir_w; d_w++ ) {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], d_w % 3);
      ret_i &= _test_divide_one(a, dir_u[d_w]);
      ret_i &= _test_divide_one(dir_u[d_w], a);
      u3z(a);
    }
  }

  //  a one-word divisor with its top bit set (indirect at 32 bits)
  //
  {
    c3_w top_w = ((c3_w)1 << (u3a_word_bits - 1)) | 0x12345;
    u3_atom b = u3i_words(1, &top_w);

    for ( c3_w i_w = 0; i_w < num_w; i_w++ ) {
      u3_atom a = _test_rand_atom(&sed_d, len_w[i_w], 0);
      ret_i &= _test_divide_one(a, b);
      ret_i &= _test_divide_one(b, a);
      u3z(a);
    }
    for ( c3_w d_w = 0; d_w < dir_w; d_w++ ) {
      ret_i &= _test_divide_one(b, dir_u[d_w]);
      ret_i &= _test_divide_one(dir_u[d_w], b);
    }
    u3z(b);
  }

  for ( c3_w i_w = 0; i_w < dir_w; i_w++ ) {
    for ( c3_w j_w = 0; j_w < dir_w; j_w++ ) {
      ret_i &= _test_divide_one(dir_u[i_w], dir_u[j_w]);
    }
    ret_i &= _test_divide_one(0, dir_u[i_w]);
  }

  return ret_i;
}

/* _test_order(): +aor and +dor against the arms: random pairs, copies,
**   single changes, and deep pairs equal down to one place.
*/
static c3_i
_test_order(void)
{
  c3_i ret_i = 1;
  c3_w i_w;

  for ( i_w = 0; i_w < 20000; i_w++ ) {
    u3_noun a = _ord_noun(6);
    u3_noun b;

    switch ( _ord_rand() % 3 ) {
      default:
      case 0: b = _ord_noun(6); break;
      case 1: b = _ord_copy(a); break;
      case 2: b = _ord_mutate(a); break;
    }

    ret_i &= _ord_pair("random", a, b);
    u3z(a); u3z(b);
  }

  //  deep pairs, equal but at the bottom: a list (every step a tail), a
  //  left-nested chain (every step a head), and a mixed path. built
  //  apart, so equal only by value; and one a prefix of the other
  //
  {
    c3_w pat_w[3] = { 0, 0xffffffff, 0x5a5a5a5a };
    c3_w j_w;

    for ( j_w = 0; j_w < 3; j_w++ ) {
      u3_noun a = _ord_spine(2000, pat_w[j_w], 0x102);
      u3_noun b = _ord_spine(2000, pat_w[j_w], 0x201);
      u3_noun c = _ord_spine(2000, pat_w[j_w], u3nc(0, 0));
      u3_noun d = _ord_copy(a);

      ret_i &= _ord_pair("deep atoms", a, b);
      ret_i &= _ord_pair("deep atom cell", a, c);
      ret_i &= _ord_pair("deep equal", a, d);
      u3z(a); u3z(b); u3z(c); u3z(d);
    }
  }

  return ret_i;
}

/* _plot_fax_soft(), _plot_met_soft(): +fax:plot and +met:plot under
**                                     u3m_soft(), on [a b].
*/
static u3_noun
_plot_fax_soft(u3_noun arg)
{
  u3_noun pro = u3qg_plot_fax(u3h(arg), u3t(arg));
  u3z(arg);
  return pro;
}

static u3_noun
_plot_met_soft(u3_noun arg)
{
  u3_noun pro = u3qg_plot_met(u3h(arg), u3t(arg));
  u3z(arg);
  return pro;
}

/* _test_plot_fail(): +fax:plot and +met:plot of [arg] both bail %fail.
*/
static c3_i
_test_plot_fail(const c3_c* cap_c, u3_noun arg)
{
  c3_i    ret_i = 1;
  u3_noun fax = u3m_soft(0, _plot_fax_soft, u3k(arg));
  u3_noun met = u3m_soft(0, _plot_met_soft, arg);

  if ( (c3__fail != u3h(fax)) || (c3__fail != u3h(met)) ) {
    fprintf(stderr, "test jets: plot: %s: expected %%fail\r\n", cap_c);
    ret_i = 0;
  }

  u3z(fax); u3z(met);
  return ret_i;
}

/* _test_plot(): lengths that don't fit a word bail, where they wrapped
**               (writing past +fax's slab, a wrong length from +met);
**               a measured slice ([%m ~]) at bloq 5.
*/
static c3_i
_test_plot(void)
{
  c3_i ret_i = 1;

  //  three prefix fields of the largest direct step, at bloq 0
  //
  {
    u3_noun fel = u3nc(u3a_direct_max, 1);
    u3_noun arg = u3nc(0, u3nl(u3k(fel), u3k(fel), u3k(fel)));
    u3z(fel);
    ret_i &= _test_plot_fail("prefix sum", arg);
  }

  //  a subslice of that many 64-bit bloqs, in bits
  //
  {
    u3_noun sub = u3nc(6, u3nl(u3nc(u3a_direct_max, 1)));
    u3_noun arg = u3nc(0, u3nl(u3nt(u3nc('s', u3_nul), u3h(sub), u3k(u3t(sub)))));
    u3z(sub);
    ret_i &= _test_plot_fail("subslice in bits", arg);
  }

  //  [[%m ~] [0 2] dat] at bloq 5: two 32-bit bloqs where [dat] has them
  //
  {
#ifdef VERE64
    c3_w    dat_w = (c3_w)1 << 32;
    u3_noun exm   = u3nc(5, 2);
    u3_noun exf   = u3nt(u3i_word(dat_w), 5, 2);
#else
    c3_w    dat_w = 0x7fffffff;
    u3_noun exm   = u3nc(5, 1);
    u3_noun exf   = u3nt(dat_w, 5, 1);
#endif
    u3_noun pla = u3nl(u3nt(u3nc('m', u3_nul), u3nc(0, 2), u3i_word(dat_w)));
    u3_noun met = u3qg_plot_met(5, pla);
    u3_noun fax = u3qg_plot_fax(5, pla);

    if ( (c3n == u3r_sing(exm, met)) || (c3n == u3r_sing(exf, fax)) ) {
      fprintf(stderr, "test jets: plot: measured slice at bloq 5\r\n");
      ret_i = 0;
    }

    u3z(pla); u3z(met); u3z(fax); u3z(exm); u3z(exf);
  }

  return ret_i;
}

static c3_i
_test_jets(void)
{
  c3_i ret_i = 1;

  //  first, so that its sweep finds only its own leaks
  //
  if ( !_test_tree_leaks() ) {
    fprintf(stderr, "test jets: tree leaks: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_slaw_nul() ) {
    fprintf(stderr, "test jets: slaw_nul: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_json_de_array() ) {
    fprintf(stderr, "test jets: json_de_array: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_blake3_hash() ) {
    fprintf(stderr, "test jets: blake3_hash: failed\r\n");
    ret_i = 0;
  }
  
  _test_bulk_trees();
  _test_map_union();
  _test_tree_difference();
  _test_tree_intersection();
  _test_bif_del();
  _test_put_rotation();
  _test_tree_find();

  if ( !_test_json_en_size() ) {
    fprintf(stderr, "test jets: json_en_size: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_plot() ) {
    fprintf(stderr, "test jets: plot: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_cut() ) {
    fprintf(stderr, "test jets: cut: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_rub() ) {
    fprintf(stderr, "test jets: rub: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_etch_ud() ) {
    fprintf(stderr, "test jets: etch_ud: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_etch_ux() ) {
    fprintf(stderr, "test jets: etch_ux: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_etch_uv() ) {
    fprintf(stderr, "test jets: etch_uv: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_etch_uw() ) {
    fprintf(stderr, "test jets: etch_uw: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_sift_ud() ) {
    fprintf(stderr, "test jets: sift_ud: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_base16() ) {
    fprintf(stderr, "test jets: base16: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_ob() ) {
    fprintf(stderr, "test jets: ob: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_mas() ) {
    fprintf(stderr, "test jets: mas: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_lug() ) {
    fprintf(stderr, "test jets: lug: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_bitwise() ) {
    fprintf(stderr, "test jets: bitwise: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_tree() ) {
    fprintf(stderr, "test jets: tree: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_order() ) {
    fprintf(stderr, "test jets: order: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_mul() ) {
    fprintf(stderr, "test jets: mul: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_divide() ) {
    fprintf(stderr, "test jets: divide: failed\r\n");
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

  if ( !_test_jets() ) {
    fprintf(stderr, "test jets: failed\r\n");
    exit(1);
  }

  //  GC, failing on a leak
  //
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();

  fprintf(stderr, "test jets: ok\r\n");
  return 0;
}
