/// @file

#include "noun.h"

#include "jets/w.h"
#include "urcrypt.h"

/* _setup(): prepare for tests.
*/
static void
_setup(void)
{
  u3m_init(1 << 20);
  u3m_pave(c3y);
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

/* _hash_is(): check that (pro) is exactly the (len_w) bytes at (wan_y).
**             loses (pro).
*/
static c3_i
_hash_is(const c3_c* nam_c,
         c3_w        met_w,
         c3_w        wid_w,
         u3_weak     pro,
         const c3_y* wan_y,
         c3_w        len_w)
{
  c3_i ret_i = 1;
  c3_y hav_y[64];

  if (  (u3_none == pro)
     || (c3n == u3ud(pro))
     || (u3r_met(3, pro) > len_w) )
  {
    ret_i = 0;
  }
  else {
    u3r_bytes(0, len_w, hav_y, pro);
    ret_i = ( 0 == memcmp(hav_y, wan_y, len_w) );
  }

  if ( !ret_i ) {
    fprintf(stderr, "hash: %s: fail (%u bytes as %u)\r\n",
                    nam_c, (c3_h)met_w, (c3_h)wid_w);
  }

  if ( u3_none != pro ) {
    u3z(pro);
  }
  return ret_i;
}

/* _hash_hex(): parse (len_w) bytes of hex.
*/
static void
_hash_hex(const c3_c* hex_c, c3_y* out_y, c3_w len_w)
{
  c3_w i_w;

  for ( i_w = 0; i_w < len_w; i_w++ ) {
    c3_h byt_h;
    sscanf(hex_c + (2 * i_w), "%2x", &byt_h);
    out_y[i_w] = (c3_y)byt_h;
  }
}

/* _hash_wid(): a jet core with sample [wid dat].
*/
static u3_noun
_hash_wid(c3_w wid_w, u3_atom dat)
{
  return u3nt(0, u3nc(u3i_word(wid_w), u3k(dat)), 0);
}

/* _test_hash_one(): hash the low (met_w) bytes of the test message as a
**                   (wid_w)-byte input, against urcrypt on a plain buffer.
*/
static c3_i
_test_hash_one(c3_w met_w, c3_w wid_w)
{
  c3_i    ret_i = 1;
  c3_y    msg_y[64], ref_y[64], wan_y[64];
  c3_w    i_w;
  u3_atom dat;
  u3_noun cor;

  //  no zero bytes, so [met_w] is the atom's exact byte-width
  //
  for ( i_w = 0; i_w < 64; i_w++ ) {
    msg_y[i_w] = (c3_y)(i_w + 1);
  }

  dat = u3i_bytes(met_w, msg_y);

  //  the input as the jets must see it: truncated or zero-padded
  //
  memset(ref_y, 0, sizeof(ref_y));
  memcpy(ref_y, msg_y, c3_min(met_w, wid_w));

  cor = _hash_wid(wid_w, dat);

  urcrypt_shay(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("shay", met_w, wid_w, u3we_shay(cor), wan_y, 32);

  urcrypt_shal(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("shal", met_w, wid_w, u3we_shal(cor), wan_y, 64);

  urcrypt_keccak_224(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("kecc224", met_w, wid_w, u3we_kecc224(cor), wan_y, 28);

  urcrypt_keccak_256(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("kecc256", met_w, wid_w, u3we_kecc256(cor), wan_y, 32);

  urcrypt_keccak_384(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("kecc384", met_w, wid_w, u3we_kecc384(cor), wan_y, 48);

  urcrypt_keccak_512(ref_y, wid_w, wan_y);
  ret_i &= _hash_is("kecc512", met_w, wid_w, u3we_kecc512(cor), wan_y, 64);

  u3z(cor);

  //  +shax and +shas take the atom's own width
  //
  if ( met_w == wid_w ) {
    c3_y    sal_y[40];
    u3_atom sal;

    cor = u3nt(0, u3k(dat), 0);
    urcrypt_shay(ref_y, wid_w, wan_y);
    ret_i &= _hash_is("shax", met_w, wid_w, u3we_shax(cor), wan_y, 32);
    u3z(cor);

    //  short salt (mixed into the digest) and long salt (written to)
    //
    for ( i_w = 5; i_w <= 40; i_w += 35 ) {
      memset(sal_y, 0xa5, sizeof(sal_y));
      sal = u3i_bytes(i_w, sal_y);
      cor = u3nt(0, u3nc(u3k(sal), u3k(dat)), 0);

      urcrypt_shas(sal_y, i_w, ref_y, wid_w, wan_y);
      ret_i &= _hash_is("shas", met_w, wid_w, u3we_shas(cor), wan_y, 32);

      //  the salt atom must be untouched
      //
      memset(sal_y, 0xa5, sizeof(sal_y));
      {
        u3_atom las = u3i_bytes(i_w, sal_y);
        if ( c3n == u3r_sing(las, sal) ) {
          fprintf(stderr, "hash: shas: salt modified\r\n");
          ret_i = 0;
        }
        u3z(las);
      }

      u3z(cor); u3z(sal);
    }
  }

  //  blake3
  //
  {
    c3_y    key_y[32], cv_y[32], blk_y[64], len_y, fag_y;
    c3_d    cnt_d = 7;
    u3_atom key;
    u3_noun con, pro, wan;

    for ( i_w = 0; i_w < 32; i_w++ ) {
      key_y[i_w] = (c3_y)(0xc0 + i_w);
    }
    key = u3i_bytes(32, key_y);
    con = u3nt(0, u3nc(u3k(key), 0), 0);

    cor = u3nt(0, u3nt(32, u3i_word(wid_w), u3k(dat)), u3k(con));
    urcrypt_blake3_hash(wid_w, ref_y, key_y, 0, 32, wan_y);
    ret_i &= _hash_is("blake3_hash", met_w, wid_w,
                      u3we_blake3_hash(cor), wan_y, 32);
    u3z(cor);

    cor = u3nt(0, u3nt(7, u3i_word(wid_w), u3k(dat)), u3k(con));
    pro = u3we_blake3_chunk_output(cor);

    memcpy(cv_y, key_y, 32);
    fag_y = 0;
    urcrypt_blake3_chunk_output(wid_w, ref_y, cv_y, blk_y,
                                &len_y, &cnt_d, &fag_y);
    wan = u3nc(u3i_bytes(32, cv_y),
               u3nq(7, u3i_bytes(64, blk_y), len_y, fag_y));

    if ( (u3_none == pro) || (c3n == u3r_sing(wan, pro)) ) {
      fprintf(stderr, "hash: blake3_chunk_output: fail (%u bytes as %u)\r\n",
                      (c3_h)met_w, (c3_h)wid_w);
      ret_i = 0;
    }
    if ( u3_none != pro ) {
      u3z(pro);
    }
    u3z(wan); u3z(cor); u3z(con); u3z(key);
  }

  //  the input atom must be untouched
  //
  {
    u3_atom tad = u3i_bytes(met_w, msg_y);
    if ( c3n == u3r_sing(tad, dat) ) {
      fprintf(stderr, "hash: input modified (%u bytes as %u)\r\n",
                      (c3_h)met_w, (c3_h)wid_w);
      ret_i = 0;
    }
    u3z(tad);
  }

  u3z(dat);
  return ret_i;
}

/* _test_hash_kat(): known answers for sha-256 and sha-512.
*/
static c3_i
_test_hash_kat(void)
{
  static const struct {
    const c3_c* nam_c;
    c3_w        wid_w;   //  explicit byte-width of "abc"
    const c3_c* hex_c;
    c3_w        len_w;
  } kat_u[] = {
    { "sha-256 empty", 0,
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", 32 },
    { "sha-256 abc", 3,
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", 32 },
    { "sha-256 abc, padded to 8", 8,
      "ce3172860f253e5bfdc1556198b48076f408dd224a83bbb75bd97a5f80374efd", 32 },
    { "sha-512 abc", 3,
      "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
      "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f", 64 },
    { "sha-512 abc, padded to 13", 13,
      "7eea9744920000bc32deaf3450a439f722563c744eb9b52f5b35362de76ce234"
      "02be38559bf8feadcc1c5c3c07cbdc068c0652f0605f5256434defb14ee0e474", 64 },
  };

  c3_i    ret_i = 1;
  c3_w    i_w;
  u3_atom abc = u3i_string("abc");

  for ( i_w = 0; i_w < (sizeof(kat_u) / sizeof(kat_u[0])); i_w++ ) {
    c3_y    wan_y[64];
    u3_atom dat = kat_u[i_w].wid_w ? abc : 0;
    u3_noun cor = _hash_wid(kat_u[i_w].wid_w, dat);

    _hash_hex(kat_u[i_w].hex_c, wan_y, kat_u[i_w].len_w);

    ret_i &= _hash_is(kat_u[i_w].nam_c, 3, kat_u[i_w].wid_w,
                      ( 32 == kat_u[i_w].len_w ) ? u3we_shay(cor)
                                                 : u3we_shal(cor),
                      wan_y, kat_u[i_w].len_w);
    u3z(cor);

    if ( (32 == kat_u[i_w].len_w) && (kat_u[i_w].wid_w <= 3) ) {
      cor = u3nt(0, u3k(dat), 0);
      ret_i &= _hash_is("shax", 3, kat_u[i_w].wid_w,
                        u3we_shax(cor), wan_y, 32);
      u3z(cor);
    }
  }

  u3z(abc);
  return ret_i;
}

/* _test_hash(): hash jets that read their input in place.
*/
static c3_i
_test_hash(void)
{
  //  [atom bytes, requested bytes]: direct and indirect atoms; exact,
  //  truncated, padded within the atom's last word, and padded past it
  //
  static const c3_w cas_w[][2] = {
    {  0,  0 }, {  0,  1 }, {  0, 24 },
    {  3,  3 }, {  3,  2 }, {  3,  4 }, {  3,  8 }, {  3,  9 }, {  3, 20 },
    {  7,  7 }, {  7,  8 }, {  7, 33 },
    { 20, 20 }, { 20,  7 }, { 20, 21 }, { 20, 24 }, { 20, 25 }, { 20, 64 },
    { 32, 32 }, { 32, 33 }, { 40, 40 }, { 64, 64 }, { 64, 63 }
  };

  c3_i ret_i = 1;
  c3_w i_w;

  ret_i &= _test_hash_kat();

  for ( i_w = 0; i_w < (sizeof(cas_w) / sizeof(cas_w[0])); i_w++ ) {
    ret_i &= _test_hash_one(cas_w[i_w][0], cas_w[i_w][1]);
  }

  return ret_i;
}

static c3_i
_test_tree(void)
{
  c3_i ret_i = 1;

  //  +int:in swaps when the root of [a] doesn't come first in +mor
  //
  {
    u3_noun a = u3nt(4, u3nt(2, 0, 0), 0);
    u3_noun b = u3nt(3, 0, u3nt(2, 0, 0));

    ret_i &= _tree_is("int:in", u3qdi_int(a, b), u3nt(2, 0, 0));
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

static c3_i
_test_jets(void)
{
  c3_i ret_i = 1;

  if ( !_test_slaw_nul() ) {
    fprintf(stderr, "test jets: slaw_nul: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_json_de_array() ) {
    fprintf(stderr, "test jets: json_de_array: failed\r\n");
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

  if ( !_test_tree() ) {
    fprintf(stderr, "test jets: tree: failed\r\n");
    ret_i = 0;
  }

  if ( !_test_hash() ) {
    fprintf(stderr, "test jets: hash: failed\r\n");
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
