/// @file
///
/// atom-bench: what large atoms cost, and whether the answers are right.
///
/// Every case is one scenario (an operation on atoms) at one size (the
/// byte length [n] of its inputs). It answers three questions:
///
///   outcome  does the operation finish, and is its product correct?
///   time     how long does it take, as a multiple of a memcpy of [n]?
///   memory   how far does resident memory rise while it runs, as a
///            multiple of [n]?
///
/// 1. One process per case. The parent forks; the child boots a loom,
///    builds the inputs, runs the scenario, and writes one line back.
///    So a crash, an assertion, or a hang is an outcome like any other
///    (`crash:SIGSEGV`, `hang`), not the end of the run, and no case
///    inherits another's fragmentation or its resident pages.
///
/// 2. The operation runs under u3m_soft(), on an inner road, as a jet
///    does in Arvo. A bail is an outcome (`bail:meme`, `bail:fail`).
///
/// 3. Inputs are pseudorandom, a function of (seed, n) alone, with the
///    top bit of the top byte set: an input of [n] bytes is exactly
///    8n bits wide, so the sizes straddle the bit- and byte-count
///    boundaries exactly (2^31 and 2^32 bits at 256M and 512M, 2^31
///    and 2^32 bytes at 2G and 4G).
///
/// 4. Products are checked against an oracle that shares no code with
///    the operation: GMP on the inputs' raw words for arithmetic and
///    bit surgery, plain C for SHA-256 and byte order, +mat rebuilt
///    from its definition for jam. A product is compared word buffer
///    to limb buffer, and must be normalized (no high zero word, no
///    indirect atom that fits a direct one). u3r_* is not trusted to
///    read a product, since it is under test too. A few scenarios can
///    only check that two paths agree; their names say so (-agree).
///
/// 5. Time and memory are taken around the operation alone, after the
///    inputs are built and before the oracle runs. On linux the peak
///    is VmHWM, reset just before the operation, less VmRSS then; on
///    other hosts it is the rise in ru_maxrss, which reads low when
///    setup peaked higher than the operation.
///
/// 6. A case that would not fit in memory is skipped, not attempted:
///    each scenario declares its peak (loom and oracle together) as a
///    multiple of [n], and the run has a budget (--mem). A scenario
///    whose cost is not linear has a cap on [n].
///
/// Output is one tab-separated line per case on stdout (or --out):
///
///   scenario  bytes  outcome  ns  x-memcpy  peak-kb  x-mem  note
///
/// Outcomes:
///
///   ok            finished, product correct
///   wrong         finished, product incorrect (the note says how)
///   bail:<mote>   bailed: a limit, enforced
///   crash:<sig>   died on a signal: a limit, not enforced (or a bail
///                 on the home road, where the few scenarios whose
///                 operation is home-only run)
///   hang          ran past --timeout
///   skip          not run, or the inputs could not be built (the
///                 note says why)
///
/// atom-report.py renders runs as a table and compares two of them.
///
/// Usage: atom-bench [--full] [--sizes LIST] [--max SIZE] [--only STR]
///                   [--timeout SEC] [--mem SIZE] [--loom LOG2]
///                   [--out FILE] [--list] [--strict] [--verbose]
///
///   sizes are bytes, with K, M, G suffixes and an optional -N: 512M-1

#include "noun.h"
#include "jets/q.h"
#include "jets/w.h"

#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#  error "atom-bench: little-endian hosts only"
#endif

/* _ctx: one case, in the child.
*/
typedef struct {
  c3_d    siz_d;                //  n: input bytes
  u3_atom a;                    //  input, n bytes (seed 1)
  u3_atom b;                    //  input, n bytes (seed 2), or none
  u3_atom h;                    //  input, n/2 bytes (seed 3), or none
  c3_d    beg_d;                //  operation start, ns
  c3_d    ned_d;                //  operation time, ns
  c3_d    rss_d;                //  resident before, kb
  c3_d    pek_d;                //  peak rise during, kb
  c3_t    tak_t;                //  product returned through u3m_love
  c3_t    ski_t;                //  scenario declined (note says why)
  c3_c    not_c[160];           //  note
} _ctx;

typedef c3_t (*_scen_f)(_ctx*);

#define _in_b  1                //  needs [b]
#define _in_h  2                //  needs [h]
#define _no_a  8                //  takes no input atom
#define _home  4                //  runs on the home road, not under
                                //  u3m_soft(): a bail there aborts

/* _scen: a scenario.
*/
typedef struct {
  const c3_c* nam_c;            //  name
  _scen_f     fun_f;            //  1: correct, 0: wrong
  c3_w        inp_w;            //  inputs beyond [a]
  c3_w        mem_w;            //  peak memory, multiple of n
  c3_d        max_d;            //  cap on n (0: none)
} _scen;

static _ctx _c;

/* _now(): monotonic nanoseconds.
*/
static c3_d
_now(void)
{
  struct timespec tim_u;
  clock_gettime(CLOCK_MONOTONIC, &tim_u);
  return ((c3_d)tim_u.tv_sec * 1000000000ULL) + (c3_d)tim_u.tv_nsec;
}

#ifdef __linux__
/* _status_kb(): a kB field of /proc/self/status.
*/
static c3_d
_status_kb(const c3_c* key_c)
{
  FILE* fil_u = fopen("/proc/self/status", "r");
  c3_c  lin_c[256];
  c3_d  val_d = 0;
  size_t len_i = strlen(key_c);

  if ( !fil_u ) return 0;

  while ( fgets(lin_c, sizeof(lin_c), fil_u) ) {
    if ( 0 == strncmp(lin_c, key_c, len_i) ) {
      val_d = strtoull(lin_c + len_i, 0, 10);
      break;
    }
  }
  fclose(fil_u);
  return val_d;
}
#endif

/* _maxrss_kb(): ru_maxrss in kb.
*/
static c3_d
_maxrss_kb(void)
{
  struct rusage use_u;
  getrusage(RUSAGE_SELF, &use_u);
#ifdef __APPLE__
  return (c3_d)use_u.ru_maxrss >> 10;
#else
  return (c3_d)use_u.ru_maxrss;
#endif
}

/* _tic(): start the clock and the memory watermark.
*/
static void
_tic(_ctx* c)
{
#ifdef __linux__
  {
    FILE* fil_u = fopen("/proc/self/clear_refs", "w");
    if ( fil_u ) {
      fputs("5", fil_u);
      fclose(fil_u);
    }
  }
  c->rss_d = _status_kb("VmRSS:");
#else
  c->rss_d = _maxrss_kb();
#endif
  c->beg_d = _now();
}

/* _toc(): stop them.
*/
static void
_toc(_ctx* c)
{
  c3_d pek_d;

  c->ned_d = _now() - c->beg_d;
#ifdef __linux__
  pek_d = _status_kb("VmHWM:");
#else
  pek_d = _maxrss_kb();
#endif
  c->pek_d = (pek_d > c->rss_d) ? (pek_d - c->rss_d) : 0;
}

#define _note(c, ...)  snprintf((c)->not_c, sizeof((c)->not_c), __VA_ARGS__)

/* _skip(): decline a case from inside a scenario.
*/
#define _skip(c, ...)  ({ _note(c, __VA_ARGS__); (c)->ski_t = 1; 1; })

/* _fill(): [len_d] pseudorandom bytes from [sed_d], top bit set.
*/
static void
_fill(c3_y* buf_y, c3_d len_d, c3_d sed_d)
{
  c3_d sat_d = (sed_d * 0x9e3779b97f4a7c15ULL) ^ len_d;
  c3_d i_d   = 0;

  while ( i_d < len_d ) {
    c3_d z_d = (sat_d += 0x9e3779b97f4a7c15ULL);
    z_d = (z_d ^ (z_d >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z_d = (z_d ^ (z_d >> 27)) * 0x94d049bb133111ebULL;
    z_d =  z_d ^ (z_d >> 31);

    if ( len_d - i_d >= 8 ) {
      memcpy(buf_y + i_d, &z_d, 8);
      i_d += 8;
    }
    else {
      memcpy(buf_y + i_d, &z_d, len_d - i_d);
      i_d = len_d;
    }
  }

  if ( len_d ) buf_y[len_d - 1] |= 0x80;
}

/* _input(): the input atom of [len_d] bytes from [sed_d].
*/
static u3_atom
_input(c3_d len_d, c3_d sed_d)
{
  u3i_slab sab_u;
  u3i_slab_init(&sab_u, 3, len_d);
  _fill(sab_u.buf_y, len_d, sed_d);
  return u3i_slab_mint(&sab_u);
}

/* _buf(): the bytes of an atom, by its word buffer. [a] must outlive
**         the pointer (a direct atom's bytes are [a] itself).
*/
static const c3_y*
_buf(u3_atom* a, c3_d* len_d)
{
  c3_w  len_w;
  c3_w* buf_w = u3r_word_buffer(a, &len_w);

  *len_d = (c3_d)len_w * sizeof(c3_w);
  return (const c3_y*)buf_w;
}

/* _copy(): a second atom with the bytes of [a].
*/
static u3_atom
_copy(u3_atom a)
{
  c3_d        len_d;
  const c3_y* buf_y = _buf(&a, &len_d);
  u3i_slab    sab_u;

  u3i_slab_init(&sab_u, 3, len_d);
  memcpy(sab_u.buf_y, buf_y, len_d);
  return u3i_slab_mint(&sab_u);
}

/* _z_of(): the oracle's copy of an atom, from its raw words.
*/
static void
_z_of(mpz_t a_mp, u3_atom a)
{
  c3_d        len_d;
  const c3_y* buf_y = _buf(&a, &len_d);

  mpz_init(a_mp);
  mpz_import(a_mp, len_d, -1, 1, 0, 0, buf_y);
}

/* _z_chub(): the oracle's copy of a c3_d.
*/
static void
_z_chub(mpz_t a_mp, c3_d a_d)
{
  mpz_init(a_mp);
  mpz_import(a_mp, 1, -1, sizeof(a_d), 0, 0, &a_d);
}

/* _same_bytes(): [pro] is the normalized atom of [len_d] bytes at
**                [byt_y] (which may end in zeros). RETAINS.
*/
static c3_t
_same_bytes(_ctx* c, u3_noun pro, const c3_y* byt_y, c3_d len_d)
{
  c3_d        pen_d;
  const c3_y* pro_y;
  c3_d        min_d, i_d;

  if ( u3_none == pro ) {
    _note(c, "no product");
    return 0;
  }
  if ( c3n == u3ud(pro) ) {
    _note(c, "product is a cell");
    return 0;
  }

  if ( c3n == u3a_is_cat(pro) ) {
    c3_w  len_w;
    c3_w* buf_w = u3r_word_buffer(&pro, &len_w);

    if ( !len_w || !buf_w[len_w - 1] ) {
      _note(c, "product not normalized: high word is zero");
      return 0;
    }
    if ( (1 == len_w) && (buf_w[0] <= u3a_direct_max) ) {
      _note(c, "product not normalized: indirect, fits direct");
      return 0;
    }
  }

  pro_y = _buf(&pro, &pen_d);
  min_d = c3_min(pen_d, len_d);

  if ( memcmp(pro_y, byt_y, min_d) ) {
    for ( i_d = 0; pro_y[i_d] == byt_y[i_d]; i_d++ ) {}
    _note(c, "differs at byte %" PRIu64 ": %02x, expected %02x",
             i_d, pro_y[i_d], byt_y[i_d]);
    return 0;
  }

  for ( i_d = min_d; i_d < pen_d; i_d++ ) {
    if ( pro_y[i_d] ) {
      _note(c, "too long: byte %" PRIu64 " is %02x, expected %" PRIu64
               " bytes", i_d, pro_y[i_d], len_d);
      return 0;
    }
  }
  for ( i_d = min_d; i_d < len_d; i_d++ ) {
    if ( byt_y[i_d] ) {
      _note(c, "too short: %" PRIu64 " bytes, expected byte %" PRIu64
               " to be %02x", pen_d, i_d, byt_y[i_d]);
      return 0;
    }
  }

  return 1;
}

/* _same_z(): [pro] is the oracle's [exp_mp]. RETAINS.
*/
static c3_t
_same_z(_ctx* c, u3_noun pro, mpz_t exp_mp)
{
  return _same_bytes(c, pro, (const c3_y*)mpz_limbs_read(exp_mp),
                     (c3_d)mpz_size(exp_mp) * sizeof(mp_limb_t));
}

/* _is_z(): [pro] is [exp_mp]; both are disposed of.
*/
static c3_t
_is_z(_ctx* c, u3_noun pro, mpz_t exp_mp)
{
  c3_t pas_t = _same_z(c, pro, exp_mp);
  mpz_clear(exp_mp);
  if ( u3_none != pro ) u3z(pro);
  return pas_t;
}

/* _is_d(): [pro] is the number [exp_d]; [pro] is disposed of.
*/
static c3_t
_is_d(_ctx* c, u3_noun pro, c3_d exp_d)
{
  c3_t pas_t = _same_bytes(c, pro, (const c3_y*)&exp_d, sizeof(exp_d));

  if ( !pas_t && (u3_none != pro) && (c3y == u3ud(pro)) ) {
    c3_d        len_d, got_d = 0;
    const c3_y* buf_y = _buf(&pro, &len_d);

    memcpy(&got_d, buf_y, c3_min(len_d, sizeof(got_d)));
    _note(c, "got %" PRIu64 ", expected %" PRIu64, got_d, exp_d);
  }
  if ( u3_none != pro ) u3z(pro);
  return pas_t;
}

/* _same_atom(): two atoms hold the same number. RETAINS.
*/
static c3_t
_same_atom(_ctx* c, u3_noun pro, u3_atom exp)
{
  c3_d        len_d;
  const c3_y* buf_y = _buf(&exp, &len_d);

  return _same_bytes(c, pro, buf_y, len_d);
}

/* _jam_z(): the jam of an atom, from the definition of +mat.
**           [len_d] is the length of the +mat in bits.
*/
static void
_jam_z(mpz_t jam_mp, mpz_t a_mp, c3_d* len_d)
{
  mpz_init(jam_mp);

  if ( 0 == mpz_sgn(a_mp) ) {
    mpz_set_ui(jam_mp, 2);
    if ( len_d ) *len_d = 1;
    return;
  }

  {
    c3_d  b_d = mpz_sizeinbase(a_mp, 2);
    c3_d  c_d = 64 - __builtin_clzll(b_d);
    mpz_t low_mp;

    //  (cat 0 (bex c) (mix (end [0 (dec c)] b) (lsh [0 (dec c)] a)))
    //
    _z_chub(low_mp, b_d & ((1ULL << (c_d - 1)) - 1));
    mpz_mul_2exp(jam_mp, a_mp, c_d - 1);
    mpz_xor(jam_mp, jam_mp, low_mp);
    mpz_mul_2exp(jam_mp, jam_mp, c_d + 1);
    mpz_setbit(jam_mp, c_d);
    mpz_clear(low_mp);

    if ( len_d ) *len_d = c_d + c_d + b_d;

    //  the atom tag
    //
    mpz_mul_2exp(jam_mp, jam_mp, 1);
  }
}

/* _sha256(): SHA-256, FIPS 180-4.
*/
static void
_sha256(const c3_y* byt_y, c3_d len_d, c3_y out_y[32])
{
  static const c3_h k_h[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
  };
  c3_h h_h[8] = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
  };
  c3_y tal_y[128];
  c3_d ful_d = len_d / 64;
  c3_d rem_d = len_d % 64;
  c3_d tal_d = (rem_d < 56) ? 64 : 128;
  c3_d blk_d = ful_d + (tal_d / 64);
  c3_d i_d;

  memset(tal_y, 0, sizeof(tal_y));
  memcpy(tal_y, byt_y + (ful_d * 64), rem_d);
  tal_y[rem_d] = 0x80;
  for ( i_d = 0; i_d < 8; i_d++ ) {
    tal_y[tal_d - 1 - i_d] = (c3_y)((len_d * 8) >> (8 * i_d));
  }

#define _ror(x, n)  (((x) >> (n)) | ((x) << (32 - (n))))

  for ( i_d = 0; i_d < blk_d; i_d++ ) {
    const c3_y* p_y = (i_d < ful_d) ? (byt_y + (i_d * 64))
                                    : (tal_y + ((i_d - ful_d) * 64));
    c3_h w_h[64], s_h[8], t_h, u_h;
    c3_w j_w;

    for ( j_w = 0; j_w < 16; j_w++ ) {
      w_h[j_w] = ((c3_h)p_y[4 * j_w] << 24) | ((c3_h)p_y[4 * j_w + 1] << 16)
               | ((c3_h)p_y[4 * j_w + 2] << 8) | (c3_h)p_y[4 * j_w + 3];
    }
    for ( ; j_w < 64; j_w++ ) {
      t_h = _ror(w_h[j_w - 15], 7) ^ _ror(w_h[j_w - 15], 18)
          ^ (w_h[j_w - 15] >> 3);
      u_h = _ror(w_h[j_w - 2], 17) ^ _ror(w_h[j_w - 2], 19)
          ^ (w_h[j_w - 2] >> 10);
      w_h[j_w] = w_h[j_w - 16] + t_h + w_h[j_w - 7] + u_h;
    }

    memcpy(s_h, h_h, sizeof(s_h));

    for ( j_w = 0; j_w < 64; j_w++ ) {
      t_h = s_h[7] + (_ror(s_h[4], 6) ^ _ror(s_h[4], 11) ^ _ror(s_h[4], 25))
          + ((s_h[4] & s_h[5]) ^ (~s_h[4] & s_h[6])) + k_h[j_w] + w_h[j_w];
      u_h = (_ror(s_h[0], 2) ^ _ror(s_h[0], 13) ^ _ror(s_h[0], 22))
          + ((s_h[0] & s_h[1]) ^ (s_h[0] & s_h[2]) ^ (s_h[1] & s_h[2]));
      s_h[7] = s_h[6]; s_h[6] = s_h[5]; s_h[5] = s_h[4]; s_h[4] = s_h[3] + t_h;
      s_h[3] = s_h[2]; s_h[2] = s_h[1]; s_h[1] = s_h[0]; s_h[0] = t_h + u_h;
    }

    for ( j_w = 0; j_w < 8; j_w++ ) h_h[j_w] += s_h[j_w];
  }

#undef _ror

  for ( i_d = 0; i_d < 8; i_d++ ) {
    out_y[4 * i_d]     = (c3_y)(h_h[i_d] >> 24);
    out_y[4 * i_d + 1] = (c3_y)(h_h[i_d] >> 16);
    out_y[4 * i_d + 2] = (c3_y)(h_h[i_d] >> 8);
    out_y[4 * i_d + 3] = (c3_y)(h_h[i_d]);
  }
}

/* _fits_w(): [n] fits a c3_w, or the case is declined.
*/
#define _fits_w(c)  ( (c)->siz_d <= (c3_d)c3_w_max )

/***  imprison, retrieve
***/

static c3_t
_i_bytes(_ctx* c)
{
  c3_y*   byt_y;
  u3_noun pro;
  c3_t    pas_t;

  if ( !_fits_w(c) ) return _skip(c, "length exceeds c3_w");

  byt_y = c3_malloc(c->siz_d);
  _fill(byt_y, c->siz_d, 7);

  _tic(c);
  pro = u3i_bytes((c3_w)c->siz_d, byt_y);
  _toc(c);

  pas_t = _same_bytes(c, pro, byt_y, c->siz_d);
  u3z(pro);
  c3_free(byt_y);
  return pas_t;
}

static c3_t
_i_mp(_ctx* c)
{
  mpz_t   a_mp, exp_mp;
  u3_noun pro;

  _z_of(a_mp, c->a);

  _tic(c);
  pro = u3i_mp(a_mp);       //  clears [a_mp]
  _toc(c);

  _z_of(exp_mp, c->a);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_r_mp(_ctx* c)
{
  mpz_t a_mp, exp_mp;
  c3_t  pas_t;

  _tic(c);
  u3r_mp(a_mp, c->a);
  _toc(c);

  _z_of(exp_mp, c->a);
  pas_t = ( 0 == mpz_cmp(a_mp, exp_mp) );
  if ( !pas_t ) {
    _note(c, "%zu limbs, expected %zu", mpz_size(a_mp), mpz_size(exp_mp));
  }
  mpz_clear(a_mp);
  mpz_clear(exp_mp);
  return pas_t;
}

static c3_t
_r_met(_ctx* c, c3_y a_y, c3_d exp_d)
{
  c3_d got_d;

  _tic(c);
  got_d = u3r_met(a_y, c->a);
  _toc(c);

  if ( got_d != exp_d ) {
    _note(c, "got %" PRIu64 ", expected %" PRIu64, got_d, exp_d);
    return 0;
  }
  return 1;
}

static c3_t _r_met_0(_ctx* c) { return _r_met(c, 0, c->siz_d * 8); }
static c3_t _r_met_3(_ctx* c) { return _r_met(c, 3, c->siz_d); }

static c3_t
_r_bytes(_ctx* c)
{
  c3_y* byt_y;
  c3_t  pas_t;

  if ( !_fits_w(c) ) return _skip(c, "length exceeds c3_w");

  //  resident before the clock starts (zeros would be folded into a
  //  calloc, and the pages counted against the operation)
  //
  byt_y = c3_malloc(c->siz_d);
  memset(byt_y, 0xa5, c->siz_d);

  _tic(c);
  u3r_bytes(0, (c3_w)c->siz_d, byt_y, c->a);
  _toc(c);

  pas_t = _same_bytes(c, c->a, byt_y, c->siz_d);
  c3_free(byt_y);
  return pas_t;
}

static c3_t
_r_mug_agree(_ctx* c)
{
  u3_atom     cop = _copy(c->a);
  c3_d        len_d;
  const c3_y* buf_y = _buf(&c->a, &len_d);
  c3_h        one_h, two_h, tre_h;
  c3_t        pas_t = 1;

  _tic(c);
  one_h = u3r_mug(c->a);
  _toc(c);

  two_h = u3r_mug(cop);
  u3z(cop);

  if ( one_h != two_h ) {
    _note(c, "equal atoms, mugs %x and %x", one_h, two_h);
    pas_t = 0;
  }
  else if ( c->siz_d <= 0xffffffffULL ) {
    tre_h = u3r_mug_bytes(buf_y, (c3_h)c->siz_d);
    if ( one_h != tre_h ) {
      _note(c, "u3r_mug %x, u3r_mug_bytes %x", one_h, tre_h);
      pas_t = 0;
    }
  }
  return pas_t;
}

static c3_t
_r_sing(_ctx* c, c3_t sam_t)
{
  u3_atom cop;
  c3_o    got_o;

  if ( sam_t ) {
    cop = _copy(c->a);
  }
  else {
    //  differs in the last byte compared, whichever end that is
    //
    u3i_slab    sab_u;
    c3_d        len_d;
    const c3_y* buf_y = _buf(&c->a, &len_d);

    u3i_slab_init(&sab_u, 3, len_d);
    memcpy(sab_u.buf_y, buf_y, len_d);
    sab_u.buf_y[0] ^= 1;
    sab_u.buf_y[c->siz_d - 1] ^= 1;
    cop = u3i_slab_mint(&sab_u);
  }

  _tic(c);
  got_o = u3r_sing(c->a, cop);
  _toc(c);

  u3z(cop);

  if ( got_o != (sam_t ? c3y : c3n) ) {
    _note(c, "%s atoms compare %s", sam_t ? "equal" : "unequal",
             sam_t ? "unequal" : "equal");
    return 0;
  }
  return 1;
}

static c3_t _r_sing_eq(_ctx* c) { return _r_sing(c, 1); }
static c3_t _r_sing_ne(_ctx* c) { return _r_sing(c, 0); }

/***  memory
***/

/* _m_take(): the product crosses to the outer road; main() stops the
**            clock when u3m_soft() returns, and checks it there.
*/
static c3_t
_m_take(_ctx* c)
{
  c->a = _copy(c->a);       //  junior now; the senior original is main()'s
  c->tak_t = 1;
  _tic(c);
  return 1;
}

static c3_t
_m_free(_ctx* c)
{
  u3_atom cop = _copy(c->a);

  _tic(c);
  u3z(cop);
  _toc(c);
  return 1;
}

/***  serial
***/

static c3_t
_s_jam(_ctx* c)
{
  u3i_slab sab_u;
  u3_noun  pro;
  mpz_t    a_mp, exp_mp;

  _tic(c);
  u3s_jam(&sab_u, c->a);
  pro = u3i_slab_mint(&sab_u);
  _toc(c);

  _z_of(a_mp, c->a);
  _jam_z(exp_mp, a_mp, 0);
  mpz_clear(a_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_s_jam_xeno(_ctx* c)
{
  c3_d  len_d;
  c3_y* byt_y;
  mpz_t a_mp, exp_mp;
  c3_t  pas_t;
  c3_d  exp_d;

  _tic(c);
  u3s_jam_xeno(c->a, &len_d, &byt_y);
  _toc(c);

  _z_of(a_mp, c->a);
  _jam_z(exp_mp, a_mp, 0);
  mpz_clear(a_mp);

  exp_d = (mpz_sizeinbase(exp_mp, 2) + 7) / 8;

  if ( len_d != exp_d ) {
    _note(c, "%" PRIu64 " bytes, expected %" PRIu64, len_d, exp_d);
    pas_t = 0;
  }
  else if ( memcmp(byt_y, mpz_limbs_read(exp_mp), len_d) ) {
    _note(c, "bytes differ");
    pas_t = 0;
  }
  else {
    pas_t = 1;
  }

  mpz_clear(exp_mp);
  c3_free(byt_y);
  return pas_t;
}

static c3_t
_s_cue(_ctx* c)
{
  u3i_slab sab_u;
  u3_atom  jam;
  u3_noun  pro;
  c3_t     pas_t;

  u3s_jam(&sab_u, c->a);
  jam = u3i_slab_mint(&sab_u);

  _tic(c);
  pro = u3s_cue(jam);
  _toc(c);

  u3z(jam);
  pas_t = _same_atom(c, pro, c->a);
  u3z(pro);
  return pas_t;
}

static c3_d  _xen_d;
static c3_y* _xen_y;

/* _jam_xeno_soft(): jam [a] off the loom, under u3m_soft().
*/
static u3_noun
_jam_xeno_soft(u3_noun arg)
{
  u3s_jam_xeno(_c.a, &_xen_d, &_xen_y);
  return 0;
}

static c3_t
_s_cue_xeno(_ctx* c)
{
  c3_d    len_d;
  c3_y*   byt_y;
  u3_weak pro;
  c3_t    pas_t;

  //  this scenario runs on the home road, where the jam's bail would
  //  abort: an atom that cannot be jammed is no input for a cue
  //
  {
    u3_noun jam = u3m_soft(0, _jam_xeno_soft, 0);
    c3_t    bal_t = (0 != u3h(jam));

    u3z(jam);
    if ( bal_t ) return _skip(c, "building the inputs: the jam bailed");
  }
  len_d = _xen_d;
  byt_y = _xen_y;

  _tic(c);
  pro = u3s_cue_xeno(len_d, byt_y);
  _toc(c);

  c3_free(byt_y);
  pas_t = _same_atom(c, pro, c->a);
  if ( u3_none != pro ) u3z(pro);
  return pas_t;
}

/* _s_pair(): jam and cue [a b] (or [a a]): timed is the jam. only the
**            round trip is checked, and that a repeat is a backreference.
*/
static c3_t
_s_pair(_ctx* c, c3_t dup_t)
{
  u3_noun  cel = u3nc(u3k(c->a), u3k(dup_t ? c->a : c->b));
  u3i_slab sab_u;
  u3_atom  jam;
  u3_noun  pro;
  c3_d     bit_d;
  c3_t     pas_t = 0;

  _tic(c);
  bit_d = u3s_jam(&sab_u, cel);
  jam   = u3i_slab_mint(&sab_u);
  _toc(c);

  pro = u3s_cue(jam);
  u3z(jam);

  if ( c3n == u3du(pro) ) {
    _note(c, "cue of a jammed cell is an atom");
  }
  else if (  !_same_atom(c, u3h(pro), u3h(cel))
          || !_same_atom(c, u3t(pro), u3t(cel)) )
  {
    //  note is set
  }
  else if ( dup_t && (bit_d > (c->siz_d * 8) + 512) ) {
    _note(c, "repeat not a backreference: %" PRIu64 " bits", bit_d);
  }
  else {
    pas_t = 1;
  }

  u3z(pro);
  u3z(cel);
  return pas_t;
}

static c3_t _s_jam_pair_trip(_ctx* c) { return _s_pair(c, 0); }
static c3_t _s_jam_dup_trip(_ctx* c)  { return _s_pair(c, 1); }

static c3_t
_e_mat(_ctx* c)
{
  u3_noun pro;
  mpz_t   a_mp, exp_mp;
  c3_d    len_d;
  c3_t    pas_t;

  _tic(c);
  pro = u3qe_mat(c->a);
  _toc(c);

  _z_of(a_mp, c->a);
  _jam_z(exp_mp, a_mp, &len_d);
  mpz_clear(a_mp);
  mpz_tdiv_q_2exp(exp_mp, exp_mp, 1);

  if ( c3n == u3du(pro) ) {
    _note(c, "product is an atom");
    pas_t = 0;
  }
  else {
    pas_t = _is_d(c, u3k(u3h(pro)), len_d)
         && _same_z(c, u3t(pro), exp_mp);
  }

  mpz_clear(exp_mp);
  u3z(pro);
  return pas_t;
}

/***  bit surgery (hoon 2c)
***/

static c3_t
_c_bex(_ctx* c)
{
  c3_d    bit_d = (c->siz_d * 8) - 1;
  u3_atom arg   = u3i_chub(bit_d);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_bex(arg);
  _toc(c);

  u3z(arg);
  mpz_init(exp_mp);
  mpz_setbit(exp_mp, bit_d);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_met(_ctx* c, c3_y a_y, c3_d exp_d)
{
  u3_noun pro;

  _tic(c);
  pro = u3qc_met(a_y, c->a);
  _toc(c);

  return _is_d(c, pro, exp_d);
}

static c3_t _c_met_0(_ctx* c) { return _c_met(c, 0, c->siz_d * 8); }
static c3_t _c_met_3(_ctx* c) { return _c_met(c, 3, c->siz_d); }

static c3_t
_c_xeb(_ctx* c)
{
  u3_noun pro;

  _tic(c);
  pro = u3qc_xeb(c->a);
  _toc(c);

  return _is_d(c, pro, c->siz_d * 8);
}

static c3_t
_c_lsh(_ctx* c, c3_y a_y, c3_d b_d)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_lsh(a_y, b_d, c->a);
  _toc(c);

  _z_of(exp_mp, c->a);
  mpz_mul_2exp(exp_mp, exp_mp, b_d << a_y);
  return _is_z(c, pro, exp_mp);
}

static c3_t _c_lsh_bit(_ctx* c)  { return _c_lsh(c, 0, 13); }
static c3_t _c_lsh_byte(_ctx* c) { return _c_lsh(c, 3, 3); }

static c3_t
_c_rsh(_ctx* c, c3_y a_y, c3_d b_d)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_rsh(a_y, b_d, c->a);
  _toc(c);

  _z_of(exp_mp, c->a);
  mpz_tdiv_q_2exp(exp_mp, exp_mp, b_d << a_y);
  return _is_z(c, pro, exp_mp);
}

static c3_t _c_rsh_bit(_ctx* c)  { return _c_rsh(c, 0, 13); }
static c3_t _c_rsh_byte(_ctx* c) { return _c_rsh(c, 3, 3); }

/* _cat_z(): the oracle's (cat 3 a b), [a] being [n] bytes wide.
*/
static void
_cat_z(_ctx* c, mpz_t exp_mp)
{
  mpz_t a_mp;

  _z_of(a_mp, c->a);
  _z_of(exp_mp, c->b);
  mpz_mul_2exp(exp_mp, exp_mp, c->siz_d * 8);
  mpz_add(exp_mp, exp_mp, a_mp);
  mpz_clear(a_mp);
}

static c3_t
_c_cat(_ctx* c)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_cat(3, c->a, c->b);
  _toc(c);

  _cat_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_can(_ctx* c)
{
  u3_atom len = u3i_chub(c->siz_d);
  u3_noun lis = u3nt(u3nc(u3k(len), u3k(c->a)),
                     u3nc(u3k(len), u3k(c->b)),
                     u3_nul);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_can(3, lis);
  _toc(c);

  u3z(lis);
  u3z(len);
  _cat_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_rap(_ctx* c)
{
  u3_noun lis = u3nt(u3k(c->a), u3k(c->b), u3_nul);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_rap(3, lis);
  _toc(c);

  u3z(lis);
  _cat_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_rep(_ctx* c)
{
  u3_atom len = u3i_chub(c->siz_d);
  u3_noun lis = u3nt(u3k(c->a), u3k(c->b), u3_nul);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_rep(3, len, lis);
  _toc(c);

  u3z(lis);
  u3z(len);
  _cat_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_cut(_ctx* c, c3_y a_y, c3_d b_d, c3_d c_d)
{
  u3_atom b = u3i_chub(b_d);
  u3_atom d = u3i_chub(c_d);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_cut(a_y, b, d, c->a);
  _toc(c);

  u3z(b);
  u3z(d);
  _z_of(exp_mp, c->a);
  mpz_tdiv_q_2exp(exp_mp, exp_mp, b_d << a_y);
  mpz_tdiv_r_2exp(exp_mp, exp_mp, c_d << a_y);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_cut_byte(_ctx* c)
{
  return _c_cut(c, 3, 1, c->siz_d - 2);
}

static c3_t
_c_cut_bit(_ctx* c)
{
  return _c_cut(c, 0, 13, (c->siz_d * 8) - 64);
}

static c3_t
_c_end(_ctx* c, c3_y a_y, c3_d b_d)
{
  u3_atom b = u3i_chub(b_d);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_end(a_y, b, c->a);
  _toc(c);

  u3z(b);
  _z_of(exp_mp, c->a);
  mpz_tdiv_r_2exp(exp_mp, exp_mp, b_d << a_y);
  return _is_z(c, pro, exp_mp);
}

static c3_t _c_end_byte(_ctx* c) { return _c_end(c, 3, c->siz_d - 1); }
static c3_t _c_end_bit(_ctx* c)  { return _c_end(c, 0, (c->siz_d * 8) - 13); }

/* _c_rip_big(): rip into four blocks.
*/
static c3_t
_c_rip_big(_ctx* c)
{
  c3_d    blk_d = (c->siz_d + 3) / 4;
  u3_atom b     = u3i_chub(blk_d);
  u3_noun pro, lis;
  mpz_t   a_mp, exp_mp;
  c3_d    i_d = 0;
  c3_t    pas_t = 1;

  _tic(c);
  pro = u3qc_rip(3, b, c->a);
  _toc(c);

  u3z(b);
  _z_of(a_mp, c->a);
  mpz_init(exp_mp);

  for ( lis = pro; pas_t && (c3y == u3du(lis)); lis = u3t(lis), i_d++ ) {
    mpz_tdiv_q_2exp(exp_mp, a_mp, i_d * blk_d * 8);
    mpz_tdiv_r_2exp(exp_mp, exp_mp, blk_d * 8);
    pas_t = _same_z(c, u3h(lis), exp_mp);
  }

  if ( pas_t ) {
    c3_d exp_d = (c->siz_d + blk_d - 1) / blk_d;

    if ( (u3_nul != lis) || (i_d != exp_d) ) {
      _note(c, "%" PRIu64 " blocks, expected %" PRIu64, i_d, exp_d);
      pas_t = 0;
    }
  }

  mpz_clear(a_mp);
  mpz_clear(exp_mp);
  u3z(pro);
  return pas_t;
}

/* _is_bytes_list(): [pro] is the list of the bytes of [a]; [pro] is
**                   disposed of.
*/
static c3_t
_is_bytes_list(_ctx* c, u3_noun pro)
{
  c3_d        len_d, i_d = 0;
  const c3_y* buf_y = _buf(&c->a, &len_d);
  u3_noun     lis;
  c3_t        pas_t = 1;

  for ( lis = pro; c3y == u3du(lis); lis = u3t(lis), i_d++ ) {
    if ( (i_d >= c->siz_d) || (u3h(lis) != buf_y[i_d]) ) {
      _note(c, "element %" PRIu64 " is wrong", i_d);
      pas_t = 0;
      break;
    }
  }

  if ( pas_t && ((u3_nul != lis) || (i_d != c->siz_d)) ) {
    _note(c, "%" PRIu64 " elements, expected %" PRIu64, i_d, c->siz_d);
    pas_t = 0;
  }

  u3z(pro);
  return pas_t;
}

static c3_t
_c_rip_list(_ctx* c)
{
  u3_noun pro;

  _tic(c);
  pro = u3qc_rip(3, 1, c->a);
  _toc(c);

  return _is_bytes_list(c, pro);
}

static c3_t
_e_trip(_ctx* c)
{
  u3_noun pro;

  _tic(c);
  pro = u3qe_trip(c->a);
  _toc(c);

  return _is_bytes_list(c, pro);
}

/* _rev_z(): the oracle's byte reversal of [a] over [n] bytes.
*/
static void
_rev_z(_ctx* c, mpz_t exp_mp)
{
  c3_d        len_d;
  const c3_y* buf_y = _buf(&c->a, &len_d);

  mpz_init(exp_mp);
  mpz_import(exp_mp, c->siz_d, 1, 1, 0, 0, buf_y);
}

static c3_t
_c_rev(_ctx* c)
{
  u3_atom len = u3i_chub(c->siz_d);
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_rev(3, len, c->a);
  _toc(c);

  u3z(len);
  _rev_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_c_swp(_ctx* c)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qc_swp(3, c->a);
  _toc(c);

  _rev_z(c, exp_mp);
  return _is_z(c, pro, exp_mp);
}

/* _c_bin(): a binary operation against GMP's.
*/
static c3_t
_c_bin(_ctx* c,
       u3_noun (*fun_f)(u3_atom, u3_atom),
       void (*exp_f)(mpz_ptr, mpz_srcptr, mpz_srcptr))
{
  u3_noun pro;
  mpz_t   a_mp, exp_mp;

  _tic(c);
  pro = fun_f(c->a, c->b);
  _toc(c);

  _z_of(a_mp, c->a);
  _z_of(exp_mp, c->b);
  exp_f(exp_mp, a_mp, exp_mp);
  mpz_clear(a_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t _c_mix(_ctx* c) { return _c_bin(c, u3qc_mix, mpz_xor); }
static c3_t _c_dis(_ctx* c) { return _c_bin(c, u3qc_dis, mpz_and); }
static c3_t _c_con(_ctx* c) { return _c_bin(c, u3qc_con, mpz_ior); }

static c3_t
_c_ham(_ctx* c)
{
  u3_noun pro;
  mpz_t   a_mp;
  c3_d    exp_d;

  _tic(c);
  pro = u3qc_ham(c->a);
  _toc(c);

  _z_of(a_mp, c->a);
  exp_d = mpz_popcount(a_mp);
  mpz_clear(a_mp);
  return _is_d(c, pro, exp_d);
}

static c3_t
_c_ctz(_ctx* c)
{
  c3_d    bit_d = (c->siz_d * 8) - 1;
  mpz_t   arg_mp;
  u3_atom arg;
  u3_noun pro;

  mpz_init(arg_mp);
  mpz_setbit(arg_mp, bit_d);
  arg = u3i_mp(arg_mp);

  _tic(c);
  pro = u3qc_ctz(arg);
  _toc(c);

  u3z(arg);
  return _is_d(c, pro, bit_d);
}

static c3_t
_c_sqt(_ctx* c)
{
  u3_noun pro;
  mpz_t   a_mp, rot_mp, rem_mp;
  c3_t    pas_t;

  _tic(c);
  pro = u3qc_sqt(c->a);
  _toc(c);

  _z_of(a_mp, c->a);
  mpz_init(rot_mp);
  mpz_init(rem_mp);
  mpz_sqrtrem(rot_mp, rem_mp, a_mp);

  if ( c3n == u3du(pro) ) {
    _note(c, "product is an atom");
    pas_t = 0;
  }
  else {
    pas_t = _same_z(c, u3h(pro), rot_mp) && _same_z(c, u3t(pro), rem_mp);
  }

  mpz_clear(a_mp);
  mpz_clear(rot_mp);
  mpz_clear(rem_mp);
  u3z(pro);
  return pas_t;
}

/***  arithmetic (hoon 1a)
***/

static c3_t _a_add(_ctx* c) { return _c_bin(c, u3qa_add, mpz_add); }
static c3_t _a_mul(_ctx* c) { return _c_bin(c, u3qa_mul, mpz_mul); }

static c3_t
_a_sub(_ctx* c)
{
  mpz_t   a_mp, exp_mp;
  u3_noun pro;
  c3_t    swa_t;

  _z_of(a_mp, c->a);
  _z_of(exp_mp, c->b);
  swa_t = ( mpz_cmp(a_mp, exp_mp) < 0 );

  _tic(c);
  pro = swa_t ? u3qa_sub(c->b, c->a) : u3qa_sub(c->a, c->b);
  _toc(c);

  mpz_sub(exp_mp, a_mp, exp_mp);
  mpz_abs(exp_mp, exp_mp);
  mpz_clear(a_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_a_inc(_ctx* c)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qa_inc(c->a);
  _toc(c);

  _z_of(exp_mp, c->a);
  mpz_add_ui(exp_mp, exp_mp, 1);
  return _is_z(c, pro, exp_mp);
}

static c3_t
_a_dec(_ctx* c)
{
  u3_noun pro;
  mpz_t   exp_mp;

  _tic(c);
  pro = u3qa_dec(c->a);
  _toc(c);

  _z_of(exp_mp, c->a);
  mpz_sub_ui(exp_mp, exp_mp, 1);
  return _is_z(c, pro, exp_mp);
}

#define _small  0xdeadbeefcafeULL

/* _a_small(): an operation with a small right operand.
*/
static c3_t
_a_small(_ctx* c,
         u3_noun (*fun_f)(u3_atom, u3_atom),
         void (*exp_f)(mpz_ptr, mpz_srcptr, mpz_srcptr))
{
  u3_atom sal = u3i_chub(_small);
  u3_noun pro;
  mpz_t   sal_mp, exp_mp;

  _tic(c);
  pro = fun_f(c->a, sal);
  _toc(c);

  u3z(sal);
  _z_chub(sal_mp, _small);
  _z_of(exp_mp, c->a);
  exp_f(exp_mp, exp_mp, sal_mp);
  mpz_clear(sal_mp);
  return _is_z(c, pro, exp_mp);
}

static c3_t _a_mul_small(_ctx* c) { return _a_small(c, u3qa_mul, mpz_mul); }
static c3_t _a_div_small(_ctx* c) { return _a_small(c, u3qa_div, mpz_tdiv_q); }
static c3_t _a_mod_small(_ctx* c) { return _a_small(c, u3qa_mod, mpz_tdiv_r); }

static c3_t
_a_div(_ctx* c)
{
  u3_noun pro;
  mpz_t   h_mp, exp_mp;

  _tic(c);
  pro = u3qa_div(c->a, c->h);
  _toc(c);

  _z_of(h_mp, c->h);
  _z_of(exp_mp, c->a);
  mpz_tdiv_q(exp_mp, exp_mp, h_mp);
  mpz_clear(h_mp);
  return _is_z(c, pro, exp_mp);
}

/* _a_lth(): compare with an atom that differs in the low byte alone.
*/
static c3_t
_a_lth(_ctx* c)
{
  u3i_slab    sab_u;
  c3_d        len_d;
  const c3_y* buf_y = _buf(&c->a, &len_d);
  u3_atom     cop;
  u3_noun     pro;
  c3_o        exp_o;

  u3i_slab_init(&sab_u, 3, len_d);
  memcpy(sab_u.buf_y, buf_y, len_d);
  sab_u.buf_y[0] ^= 1;
  exp_o = __( buf_y[0] < sab_u.buf_y[0] );
  cop   = u3i_slab_mint(&sab_u);

  _tic(c);
  pro = u3qa_lth(c->a, cop);
  _toc(c);

  u3z(cop);

  if ( pro != exp_o ) {
    _note(c, "got %s", (c3y == pro) ? "yes" : (c3n == pro) ? "no" : "neither");
    return 0;
  }
  return 1;
}

/***  hashing
***/

static c3_t
_e_shax(_ctx* c)
{
  //  [battery sample context]
  //
  u3_noun     cor = u3nt(0, u3k(c->a), 0);
  u3_noun     pro;
  c3_d        len_d;
  const c3_y* buf_y = _buf(&c->a, &len_d);
  c3_y        exp_y[32];
  c3_t        pas_t;

  _tic(c);
  pro = u3we_shax(cor);
  _toc(c);

  u3z(cor);
  _sha256(buf_y, c->siz_d, exp_y);
  pas_t = _same_bytes(c, pro, exp_y, 32);
  if ( u3_none != pro ) u3z(pro);
  return pas_t;
}

/***  the scenarios
***/

#define _MiB  (1ULL << 20)

static const _scen _scen_u[] = {
  //  name              function         inputs  mem   cap
  //
  { "i/bytes",          _i_bytes,           _no_a, 2,  0 },
  { "i/mp",             _i_mp,              0,    4,   0 },
  { "r/mp",             _r_mp,              0,    3,   0 },
  { "r/met-0",          _r_met_0,           0,    1,   0 },
  { "r/met-3",          _r_met_3,           0,    1,   0 },
  { "r/bytes",          _r_bytes,           0,    2,   0 },
  { "r/mug-agree",      _r_mug_agree,       0,    2,   0 },
  { "r/sing-eq",        _r_sing_eq,         0,    2,   0 },
  { "r/sing-ne",        _r_sing_ne,         0,    2,   0 },

  { "m/take",           _m_take,            0,    3,   0 },
  { "m/free",           _m_free,            0,    2,   0 },

  { "s/jam",            _s_jam,             0,    5,   0 },
  { "s/jam-xeno",       _s_jam_xeno,        0,    5,   0 },
  { "s/cue",            _s_cue,             0,    3,   0 },
  { "s/cue-xeno",       _s_cue_xeno,        _home, 3,  0 },
  { "s/jam-pair-trip",  _s_jam_pair_trip,   _in_b, 6,  0 },
  { "s/jam-dup-trip",   _s_jam_dup_trip,    0,    4,   0 },
  { "e/mat",            _e_mat,             0,    5,   0 },

  { "c/bex",            _c_bex,             _no_a, 2,  0 },
  { "c/met-0",          _c_met_0,           0,    1,   0 },
  { "c/met-3",          _c_met_3,           0,    1,   0 },
  { "c/xeb",            _c_xeb,             0,    1,   0 },
  { "c/lsh-bit",        _c_lsh_bit,         0,    4,   0 },
  { "c/lsh-byte",       _c_lsh_byte,        0,    4,   0 },
  { "c/rsh-bit",        _c_rsh_bit,         0,    4,   0 },
  { "c/rsh-byte",       _c_rsh_byte,        0,    4,   0 },
  { "c/cat",            _c_cat,             _in_b, 7,  0 },
  { "c/can",            _c_can,             _in_b, 7,  0 },
  { "c/rap",            _c_rap,             _in_b, 7,  0 },
  { "c/rep",            _c_rep,             _in_b, 7,  0 },
  { "c/cut-byte",       _c_cut_byte,        0,    4,   0 },
  { "c/cut-bit",        _c_cut_bit,         0,    4,   0 },
  { "c/end-byte",       _c_end_byte,        0,    4,   0 },
  { "c/end-bit",        _c_end_bit,         0,    4,   0 },
  { "c/rip-big",        _c_rip_big,         0,    4,   0 },
  { "c/rip-list",       _c_rip_list,        0,   40,   64 * _MiB },
  { "c/rev",            _c_rev,             0,    4,   0 },
  { "c/swp",            _c_swp,             0,    4,   0 },
  { "c/mix",            _c_mix,             _in_b, 6,  0 },
  { "c/dis",            _c_dis,             _in_b, 6,  0 },
  { "c/con",            _c_con,             _in_b, 6,  0 },
  { "c/ham",            _c_ham,             0,    2,   0 },
  { "c/ctz",            _c_ctz,             _no_a, 2,  0 },
  { "c/sqt",            _c_sqt,             0,    6,   16 * _MiB },

  { "a/add",            _a_add,             _in_b, 7,  0 },
  { "a/sub",            _a_sub,             _in_b, 7,  0 },
  { "a/inc",            _a_inc,             0,    4,   0 },
  { "a/dec",            _a_dec,             0,    4,   0 },
  { "a/mul-small",      _a_mul_small,       0,    5,   0 },
  { "a/div-small",      _a_div_small,       0,    5,   0 },
  { "a/mod-small",      _a_mod_small,       0,    4,   0 },
  { "a/mul",            _a_mul,             _in_b, 12, 64 * _MiB },
  { "a/div",            _a_div,             _in_h, 8,  64 * _MiB },
  { "a/lth",            _a_lth,             0,    2,   0 },

  { "e/shax",           _e_shax,            0,    1,   0 },
  { "e/trip",           _e_trip,            0,   40,   64 * _MiB },
};

#define _scen_n  (sizeof(_scen_u) / sizeof(_scen_u[0]))

/***  the child
***/

static const _scen* _run_u;

/* _run(): the scenario, under u3m_soft().
*/
static u3_noun
_run(u3_noun arg)
{
  c3_t pas_t = _run_u->fun_f(&_c);

  if ( _c.tak_t ) {
    return _c.a;
  }
  return pas_t ? c3y : c3n;
}

/* _child(): run one case; write its line to [fid_i].
*/
static void
_child(const _scen* sen_u, c3_d siz_d, size_t lom_i, c3_i fid_i)
{
  c3_c    out_c[512];
  c3_c    how_c[32];
  u3_atom a;
  u3_noun pro;
  c3_d    beg_d;

  u3m_boot_lite(lom_i);

  memset(&_c, 0, sizeof(_c));
  _c.siz_d = siz_d;
  _c.a = a = (sen_u->inp_w & _no_a) ? 0 : _input(siz_d, 1);
  _c.b = (sen_u->inp_w & _in_b) ? _input(siz_d, 2) : u3_none;
  _c.h = (sen_u->inp_w & _in_h) ? _input(siz_d / 2, 3) : u3_none;
  _run_u = sen_u;

  //  the inputs are built: what goes wrong from here is the scenario's
  //
  if ( 1 != write(fid_i, "+", 1) ) {
    _exit(3);
  }

  beg_d = _now();

  if ( sen_u->inp_w & _home ) {
    pro = u3nc(0, _run(0));
  }
  else {
    pro = u3m_soft(0, _run, 0);
  }

  if ( 0 != u3h(pro) ) {
    c3_m mot_m = (c3y == u3ud(u3h(pro))) ? (c3_m)u3h(pro) : 0;
    c3_c mot_c[5] = { mot_m & 0xff, (mot_m >> 8) & 0xff,
                      (mot_m >> 16) & 0xff, (mot_m >> 24) & 0xff, 0 };

    //  a bail before the clock started was the scenario's own setup
    //  (the jam that s/cue reads, say), not the operation
    //
    if ( !_c.beg_d ) {
      snprintf(how_c, sizeof(how_c), "skip");
      _note(&_c, "building the inputs: bail:%s", mot_c[0] ? mot_c : "?");
    }
    else {
      snprintf(how_c, sizeof(how_c), "bail:%s", mot_c[0] ? mot_c : "?");
      _c.ned_d = _now() - beg_d;
    }
  }
  else if ( _c.ski_t ) {
    snprintf(how_c, sizeof(how_c), "skip");
  }
  else if ( _c.tak_t ) {
    _toc(&_c);
    snprintf(how_c, sizeof(how_c),
             _same_atom(&_c, u3t(pro), a) ? "ok" : "wrong");
  }
  else {
    snprintf(how_c, sizeof(how_c), (c3y == u3t(pro)) ? "ok" : "wrong");
  }

  {
    c3_i len_i = snprintf(out_c, sizeof(out_c),
                          "%s\t%" PRIu64 "\t%" PRIu64 "\t%s\n",
                          how_c, _c.ned_d, _c.pek_d, _c.not_c);
    if ( len_i != write(fid_i, out_c, len_i) ) {
      _exit(3);
    }
  }
  _exit(0);
}

/***  the parent
***/

/* _sig_name(): a signal's name.
*/
static const c3_c*
_sig_name(c3_i sig_i)
{
  switch ( sig_i ) {
    case SIGSEGV: return "SIGSEGV";
    case SIGBUS:  return "SIGBUS";
    case SIGABRT: return "SIGABRT";
    case SIGFPE:  return "SIGFPE";
    case SIGILL:  return "SIGILL";
    case SIGKILL: return "SIGKILL";
    case SIGALRM: return "SIGALRM";
    default:      return "signal";
  }
}

/* _size(): parse a size: digits, K/M/G, an optional -N.
*/
static c3_d
_size(const c3_c* str_c)
{
  c3_c* end_c;
  c3_d  siz_d = strtoull(str_c, &end_c, 10);

  switch ( *end_c ) {
    case 'K': case 'k': siz_d <<= 10; end_c++; break;
    case 'M': case 'm': siz_d <<= 20; end_c++; break;
    case 'G': case 'g': siz_d <<= 30; end_c++; break;
  }
  if ( '-' == *end_c ) {
    siz_d -= strtoull(end_c + 1, &end_c, 10);
  }
  if ( *end_c && (',' != *end_c) ) {
    fprintf(stderr, "atom-bench: bad size: %s\n", str_c);
    exit(2);
  }
  return siz_d;
}

/* _size_name(): print a size as it would be parsed.
*/
static const c3_c*
_size_name(c3_d siz_d, c3_c buf_c[32])
{
  static const c3_c suf_c[] = { 'G', 'M', 'K' };
  c3_w i_w;

  for ( i_w = 0; i_w < 3; i_w++ ) {
    c3_d uni_d = 1ULL << (30 - (10 * i_w));
    c3_d up_d  = (siz_d + uni_d - 1) / uni_d;
    c3_d off_d = (up_d * uni_d) - siz_d;

    if ( (siz_d >= uni_d) && (off_d < 1024) ) {
      if ( off_d ) {
        snprintf(buf_c, 32, "%" PRIu64 "%c-%" PRIu64, up_d, suf_c[i_w], off_d);
      }
      else {
        snprintf(buf_c, 32, "%" PRIu64 "%c", up_d, suf_c[i_w]);
      }
      return buf_c;
    }
  }
  snprintf(buf_c, 32, "%" PRIu64, siz_d);
  return buf_c;
}

/* _memcpy_ns(): nanoseconds per byte of a warm 64 MiB memcpy, the
**               fastest of 24.
*/
static double
_memcpy_ns(void)
{
  size_t len_i = 64 * _MiB;
  c3_y*  src_y = c3_malloc(len_i);
  c3_y*  dst_y = c3_malloc(len_i);
  c3_d   bes_d = ~0ULL;
  c3_w   i_w;

  //  through a volatile pointer, or the copy is optimized away
  //
  void* (*volatile cop_f)(void*, const void*, size_t) = memcpy;

  _fill(src_y, len_i, 9);
  memset(dst_y, 1, len_i);

  for ( i_w = 0; i_w < 24; i_w++ ) {
    c3_d beg_d = _now();
    cop_f(dst_y, src_y, len_i);
    bes_d = c3_min(bes_d, _now() - beg_d);
    src_y[i_w] ^= dst_y[len_i - 1];
  }

  c3_free(src_y);
  c3_free(dst_y);
  return (double)bes_d / (double)len_i;
}

/* _mem_budget(): most of the memory available now.
*/
static c3_d
_mem_budget(void)
{
#ifdef __linux__
  FILE* fil_u = fopen("/proc/meminfo", "r");
  c3_c  lin_c[256];
  c3_d  kb_d = 0;

  if ( fil_u ) {
    while ( fgets(lin_c, sizeof(lin_c), fil_u) ) {
      if ( 0 == strncmp(lin_c, "MemAvailable:", 13) ) {
        kb_d = strtoull(lin_c + 13, 0, 10);
        break;
      }
    }
    fclose(fil_u);
  }
  if ( kb_d ) return (kb_d << 10) / 10 * 8;
#endif
  return 8ULL << 30;
}

static const c3_c* _quick_c = "1K,64K,1M,16M";
static const c3_c* _full_c  = "1K,64K,1M,16M,128M,256M-1,256M,512M-1,512M,"
                              "1G,2G-1,2G,4G-1,4G";

int
main(int argc, char* argv[])
{
  const c3_c* siz_c = _quick_c;
  const c3_c* onl_c = 0;
  const c3_c* out_c = 0;
  c3_d        max_d = ~0ULL;
  c3_d        mem_d = _mem_budget();
  c3_w        tim_w = 300;
  c3_t        ver_t = 0, lis_t = 0, str_t = 0;
#ifdef VERE64
  //  a loom larger than physical memory may not map (see --loom)
  //
  c3_w        lom_w = 33;
#else
  c3_w        lom_w = 32;
#endif
  c3_d        siz_d[64];
  c3_w        siz_w = 0;
  FILE*       out_u = stdout;
  double      cpy_f;
  c3_w        bad_w = 0, ok_w = 0, lim_w = 0, ski_w = 0;
  c3_w        i_w, j_w;

  for ( i_w = 1; i_w < (c3_w)argc; i_w++ ) {
    const c3_c* arg_c = argv[i_w];
    const c3_c* val_c = (i_w + 1 < (c3_w)argc) ? argv[i_w + 1] : 0;

#define _opt(nam)  ( !strcmp(arg_c, nam) )
#define _val(nam)  ( !strcmp(arg_c, nam) && val_c && ++i_w )

    if      ( _opt("--full") )    siz_c = _full_c;
    else if ( _opt("--list") )    lis_t = 1;
    else if ( _opt("--strict") )  str_t = 1;
    else if ( _opt("--verbose") ) ver_t = 1;
    else if ( _val("--sizes") )   siz_c = val_c;
    else if ( _val("--max") )     max_d = _size(val_c);
    else if ( _val("--only") )    onl_c = val_c;
    else if ( _val("--out") )     out_c = val_c;
    else if ( _val("--mem") )     mem_d = _size(val_c);
    else if ( _val("--timeout") ) tim_w = atoi(val_c);
    else if ( _val("--loom") )    lom_w = atoi(val_c);
    else {
      fprintf(stderr,
        "usage: atom-bench [--full] [--sizes LIST] [--max SIZE] [--only STR]\n"
        "                  [--timeout SEC] [--mem SIZE] [--loom LOG2]\n"
        "                  [--out FILE] [--list] [--strict] [--verbose]\n");
      return 2;
    }
  }

  if ( lis_t ) {
    for ( i_w = 0; i_w < _scen_n; i_w++ ) {
      printf("%s\n", _scen_u[i_w].nam_c);
    }
    return 0;
  }

  {
    const c3_c* cur_c = siz_c;

    while ( cur_c && *cur_c && (siz_w < 64) ) {
      c3_d one_d = _size(cur_c);

      if ( (one_d >= 16) && (one_d <= max_d) ) {
        siz_d[siz_w++] = one_d;
      }
      cur_c = strchr(cur_c, ',');
      if ( cur_c ) cur_c++;
    }
  }

  if ( out_c && !(out_u = fopen(out_c, "w")) ) {
    perror(out_c);
    return 2;
  }

  cpy_f = _memcpy_ns();

  fprintf(out_u, "# atom-bench word=%u loom=2^%" PRIc3_w
                 " memcpy-ns-per-byte=%.4f mem-budget=%" PRIu64 "\n",
                 (unsigned)(8 * sizeof(c3_w)), lom_w, cpy_f, mem_d);
  fprintf(out_u, "# scenario\tbytes\toutcome\tns\tx-memcpy\tpeak-kb\tx-mem\tnote\n");
  fflush(out_u);

  for ( i_w = 0; i_w < _scen_n; i_w++ ) {
    const _scen* sen_u = &_scen_u[i_w];

    if ( onl_c && !strstr(sen_u->nam_c, onl_c) ) continue;

    for ( j_w = 0; j_w < siz_w; j_w++ ) {
      c3_d  n_d = siz_d[j_w];
      c3_c  how_c[64] = "", not_c[256] = "", nam_c[32];
      c3_d  ned_d = 0, pek_d = 0;

      if ( sen_u->max_d && (n_d > sen_u->max_d) ) {
        snprintf(how_c, sizeof(how_c), "skip");
        snprintf(not_c, sizeof(not_c), "over the scenario's cap");
      }
      else if ( (n_d * sen_u->mem_w) > mem_d ) {
        snprintf(how_c, sizeof(how_c), "skip");
        snprintf(not_c, sizeof(not_c), "needs %ux n, over the memory budget",
                 (unsigned)sen_u->mem_w);
      }
      else {
        c3_i  fid_i[2];
        pid_t pid_i;

        if ( 0 != pipe(fid_i) ) {
          perror("pipe");
          return 2;
        }

        fflush(out_u);
        fflush(stderr);
        pid_i = fork();

        if ( 0 == pid_i ) {
          //  a crash is an outcome, not a core file the size of the loom
          //
          struct rlimit lim_u = { 0, 0 };
          setrlimit(RLIMIT_CORE, &lim_u);

          close(fid_i[0]);
          if ( !ver_t ) {
            c3_i nul_i = open("/dev/null", O_WRONLY);
            dup2(nul_i, 1);
            dup2(nul_i, 2);
          }
          _child(sen_u, n_d, (size_t)1 << lom_w, fid_i[1]);
        }

        close(fid_i[1]);

        {
          struct pollfd pol_u = { .fd = fid_i[0], .events = POLLIN };
          c3_c    buf_c[512];
          ssize_t len_i = 0;
          c3_i    sat_i;
          c3_i    ret_i;
          c3_t    hun_t = 0;

          {
            //  "+" once the inputs are built, then the line
            //
            while ( (len_i < (ssize_t)sizeof(buf_c) - 1)
                 && !memchr(buf_c, '\n', len_i) )
            {
              ssize_t red_i;

              do {
                ret_i = poll(&pol_u, 1, (c3_i)tim_w * 1000);
              } while ( (ret_i < 0) && (EINTR == errno) );

              if ( 0 == ret_i ) {
                kill(pid_i, SIGKILL);
                hun_t = 1;
                break;
              }

              red_i = read(fid_i[0], buf_c + len_i,
                           sizeof(buf_c) - 1 - len_i);
              if ( red_i <= 0 ) break;
              len_i += red_i;
            }

            waitpid(pid_i, &sat_i, 0);

            if ( hun_t ) {
              snprintf(how_c, sizeof(how_c), len_i ? "hang" : "skip");
              snprintf(not_c, sizeof(not_c), "%skilled after %" PRIc3_w " s",
                       len_i ? "" : "building the inputs: ", tim_w);
            }
            else if ( !len_i ) {
              snprintf(how_c, sizeof(how_c), "skip");
              snprintf(not_c, sizeof(not_c),
                       "building the inputs: %s",
                       WIFSIGNALED(sat_i) ? _sig_name(WTERMSIG(sat_i))
                                          : "exit");
            }
            else if ( len_i > 1 ) {
              c3_c* tab_c;

              buf_c[len_i] = 0;
              if ( '\n' == buf_c[len_i - 1] ) buf_c[len_i - 1] = 0;

              tab_c = strchr(buf_c, '\t');
              *tab_c = 0;
              snprintf(how_c, sizeof(how_c), "%s", buf_c + 1);
              ned_d = strtoull(tab_c + 1, &tab_c, 10);
              pek_d = strtoull(tab_c + 1, &tab_c, 10);
              snprintf(not_c, sizeof(not_c), "%s", tab_c + 1);
            }
            else if ( WIFSIGNALED(sat_i) ) {
              snprintf(how_c, sizeof(how_c), "crash:%s",
                       _sig_name(WTERMSIG(sat_i)));
            }
            else {
              snprintf(how_c, sizeof(how_c), "crash:exit-%d",
                       WEXITSTATUS(sat_i));
            }
          }
        }
        close(fid_i[0]);
      }

      {
        double x_f = ned_d ? ((double)ned_d / (cpy_f * (double)n_d)) : 0.0;
        double m_f = ((double)pek_d * 1024.0) / (double)n_d;

        fprintf(out_u, "%s\t%" PRIu64 "\t%s\t%" PRIu64 "\t%.2f\t%" PRIu64
                       "\t%.2f\t%s\n",
                       sen_u->nam_c, n_d, how_c, ned_d, x_f, pek_d, m_f, not_c);
        fflush(out_u);

        if ( out_u != stdout ) {
          fprintf(stderr, "%-18s %-8s %-14s %8.2fx %6.2fn  %s\n",
                          sen_u->nam_c, _size_name(n_d, nam_c), how_c,
                          x_f, m_f, not_c);
        }
      }

      if      ( !strcmp(how_c, "ok") )         ok_w++;
      else if ( !strcmp(how_c, "skip") )       ski_w++;
      else if ( !strncmp(how_c, "bail:", 5) )  lim_w++;
      else                                     bad_w++;
    }
  }

  fprintf(stderr, "atom-bench: %" PRIc3_w " ok, %" PRIc3_w " bailed, %"
                  PRIc3_w " wrong/crashed/hung, %" PRIc3_w " skipped\n",
                  ok_w, lim_w, bad_w, ski_w);

  if ( out_u != stdout ) fclose(out_u);

  return (str_t && bad_w) ? 1 : 0;
}
