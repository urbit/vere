/// @file
// Exercise native failure classification, including old-kernel compatibility.
#include "noun.h"
#include "jets/w.h"

static u3_noun (*_en[])(u3_noun) = {
  u3wea_siva_en, u3wea_sivb_en, u3wea_sivc_en
};
static u3_noun (*_de[])(u3_noun) = {
  u3wea_siva_de_unit, u3wea_sivb_de_unit, u3wea_sivc_de_unit
};
static u3_noun (*_legacy[])(u3_noun) = {
  u3wea_siva_de, u3wea_sivb_de, u3wea_sivc_de
};

// Build a gate core with the SIV door's key/ad sample in its context.
static u3_noun
_core(u3_noun sample, u3_noun key, u3_noun ads)
{
  return u3nt(0, sample, u3nt(0, u3nc(key, ads), 0));
}

static u3_noun
_decrypt_case(u3_noun arg)
{
  c3_w suite = u3h(arg);
  c3_w mode = u3t(arg);
  u3_noun cor = _core(0x123456, 42, u3nc(99, 0));
  u3_noun enc = _en[suite](cor);
  u3z(cor);

  u3_noun tag, len, txt;
  u3x_trel(enc, &tag, &len, &txt);
  cor = _core(u3nt(u3k(tag), u3k(len), u3k(txt)),
              (mode == 1 || mode >= 4) ? 43 : 42,
              u3nc(mode == 2 ? 98 : 99, 0));
  if ( mode == 3 ) {
    u3z(cor);
    cor = _core(u3nt(u3qc_mix(tag, 1), u3k(len), u3k(txt)),
                42, u3nc(99, 0));
  }
  u3z(enc);
  u3_noun pro = (mode == 4 ? _legacy[suite] : _de[suite])(cor);
  u3z(cor);
  if ( mode == 5 ) {
    cor = u3nt(0, pro, 0);
    pro = u3we_need_auth(cor);
    u3z(cor);
  }
  u3z(arg);
  return pro;
}

static u3_noun
_need_case(u3_noun arg)
{
  u3_noun cor = u3nt(0, arg, 0);
  u3_noun pro = u3we_need_auth(cor);
  u3z(cor);
  return pro;
}

static void
_expect(u3_funk fun, u3_noun arg, u3_noun expected)
{
  u3_noun actual = u3m_soft(0, fun, arg);
  if ( c3n == u3r_sing(expected, actual) ) {
    u3m_p("expected", expected);
    u3m_p("actual", actual);
    exit(1);
  }
  u3z(actual);
  u3z(expected);
}

int
main(void)
{
  u3m_boot_lite(1 << 27);
  _expect(_need_case, 0, u3nc(c3__evil, 0));
  _expect(_need_case, u3nc(0, 0), u3nc(0, 0));
  _expect(_need_case, u3nc(0, u3nc(42, 43)), u3nt(0, 42, 43));
  for ( c3_w suite = 0; suite < 3; suite++ ) {
    for ( c3_w mode = 0; mode < 6; mode++ ) {
      u3_noun expected = mode >= 4 ? u3nc(c3__evil, 0)
                        : mode ? u3nc(0, 0) : u3nt(0, 0, 0x123456);
      _expect(_decrypt_case, u3nc(suite, mode), expected);
    }
  }
  u3C.wag_h |= u3o_leak_crash;
  u3m_grab();
  fprintf(stderr, "crypto auth tests: ok\r\n");
  return 0;
}
