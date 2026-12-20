/// @file

#define U3_GLOBAL
#define C3_GLOBAL
#include "noun.h"
#include "events.h" // XX remove, see full replay in _cw_play()
#include "ur/ur.h"
#include "rsignal.h"
#include "ship.h"
#include "vere.h"
#include "blob.h"

#ifndef U3_OS_windows
#include "sigsegv.h"
#endif

#include "openssl/conf.h"
#include "openssl/engine.h"
#include "openssl/err.h"
#include "openssl/ssl.h"
#include "h2o.h"
#include "curl/curl.h"
#include "db/lmdb.h"
#include "getopt.h"
#include "libgen.h"
#include "pthread.h"

#include "ca_bundle.h"
#include "pace.h"
#include "version.h"
#include "whereami.h"
#include "mars.h"

static u3_moat      inn_u;             //  input stream
static u3_mojo      out_u;             //  output stream

/* Require unsigned char
 */
//STATIC_ASSERT(( 0 == CHAR_MIN && UCHAR_MAX == CHAR_MAX ),
               //"unsigned char required");

/* _main_self_path(): get binary self-path.
*/
static void
_main_self_path(void)
{
  c3_c* pat_c;
  c3_i  len_i, pat_i;

  if ( 0 < (len_i = wai_getExecutablePath(NULL, 0, &pat_i)) ) {
    pat_c = c3_malloc( 1 + len_i );
    wai_getExecutablePath(pat_c, len_i, &pat_i);
    pat_c[len_i] = 0;

    u3_Host.dem_c = pat_c;
  }
  else {
    fprintf(stderr, "unable to get binary self path\r\n");
    exit(1);

    //  XX continue?
    //
    // u3_Host.dem_c = strdup(bin_c);
  }
}

/* _main_readw(): parse a word from a string.
*/
static c3_o
_main_readw(const c3_c* str_c, c3_h max_h, c3_h* out_h)
{
  c3_c* end_c;
  c3_h  par_h = strtoul(str_c, &end_c, 0);

  if ( *str_c != '\0' && *end_c == '\0' && par_h < max_h ) {
    *out_h = par_h;
    return c3y;
  }
  else return c3n;
}

/* _main_readn(): parse a word from a string.
*/
static c3_o
_main_readn(const c3_c* str_c, c3_w max_w, c3_w* out_w)
{
  c3_c* end_c;
  c3_d  par_d = strtoull(str_c, &end_c, 0);

  if ( *str_c != '\0' && *end_c == '\0' && par_d < max_w ) {
    *out_w = par_d;
    return c3y;
  }
  else return c3n;
}

/* _main_read_loom(): parse loom pointer bit size from a string.
*/
static c3_i
_main_read_loom(const c3_c* nam_c, const c3_c* arg_c, c3_y* out_y)
{
  c3_h lom_h;
  c3_o res_o = _main_readw(arg_c, u3a_bits_max + 1, &lom_h);
  if ( res_o == c3n || (lom_h < 20) ) {
    fprintf(stderr, "error: --%s must be >= 20 and <= %"PRIc3_w"\r\n", arg_c, (c3_w)u3a_bits_max);
    return -1;
  }
  *out_y = lom_h;
  return 0;
}

/* _main_presig(): prefix optional sig.
*/
c3_c*
_main_presig(c3_c* txt_c)
{
  c3_c* new_c = c3_malloc(2 + strlen(txt_c));

  if ( '~' == *txt_c ) {
    strcpy(new_c, txt_c);
  } else {
    new_c[0] = '~';
    strcpy(new_c + 1, txt_c);
  }
  return new_c;
}

/* _main_repath(): canonicalize path, using dirname if needed.
*/
c3_c*
_main_repath(c3_c* pax_c)
{
  c3_c* rel_c;
  c3_c* fas_c;
  c3_c* dir_c;
  c3_h  len_h;
  c3_i  wit_i;

  u3_assert(pax_c);
  if ( 0 != (rel_c = realpath(pax_c, 0)) ) {
    return rel_c;
  }
  fas_c = strrchr(pax_c, '/');
  if ( !fas_c ) {
    c3_c rec_c[2048];

    wit_i = snprintf(rec_c, sizeof(rec_c), "./%s", pax_c);
    u3_assert(sizeof(rec_c) > wit_i);
    return _main_repath(rec_c);
  }
  u3_assert(u3_unix_cane(fas_c + 1));
  *fas_c = 0;
  dir_c = realpath(pax_c, 0);
  *fas_c = '/';
  if ( 0 == dir_c ) {
    return 0;
  }
  len_h = strlen(dir_c) + strlen(fas_c) + 1;
  rel_c = c3_malloc(len_h);
  wit_i = snprintf(rel_c, len_h, "%s%s", dir_c, fas_c);
  u3_assert(len_h == wit_i + 1);
  c3_free(dir_c);
  return rel_c;
}

/* _main_init(): initialize globals
*/
static void
_main_init(void)
{
  u3_Host.nex_o = c3n;
  u3_Host.pep_o = c3n;

  u3_Host.ops_u.abo = c3n;
  u3_Host.ops_u.dem = c3n;
  u3_Host.ops_u.dry = c3n;
  u3_Host.ops_u.gab = c3n;
  u3_Host.ops_u.gab_abort = c3n;
  u3_Host.ops_u.git = c3n;

  //  always disable hashboard
  //  XX temporary, remove once hashes are added
  //
  u3_Host.ops_u.has = c3y;

#if defined(U3_OS_windows) && defined(U3_SNAPSHOT_VALIDATION)
  //  validation reads the loom between patch application and remap, which
  //  on windows is a window where the image is unmapped.
  //
  u3_Host.ops_u.map = c3n;
  u3C.wag_h |= u3o_no_demand;
#else
  u3_Host.ops_u.map = c3y;
#endif

  u3_Host.ops_u.net = c3y;
  u3_Host.ops_u.lit = c3n;
  u3_Host.ops_u.nuu = c3n;
  u3_Host.ops_u.pro = c3n;
  u3_Host.ops_u.qui = c3n;
  u3_Host.ops_u.rep = c3n;
  u3_Host.ops_u.eph = c3n;
  u3_Host.ops_u.tos = c3n;
  u3_Host.ops_u.beb = c3n;
  u3_Host.ops_u.bwi_o = c3n;
  u3_Host.ops_u.tem = c3n;
  u3_Host.ops_u.tex = c3n;
  u3_Host.ops_u.tra = c3n;
  u3_Host.ops_u.veb = c3n;
  u3_Host.ops_u.puf_c = "jam";
  u3_Host.ops_u.hap_w = 50000;
  u3C.hap_w = u3_Host.ops_u.hap_w;
  u3_Host.ops_u.per_w = 50000;
  u3C.per_w = u3_Host.ops_u.per_w;
  u3_Host.ops_u.san_w = u3o_sand_default;
  u3C.san_w = u3_Host.ops_u.san_w;
  u3_Host.ops_u.kno_h = DefaultKernel;

  u3_Host.ops_u.sap_h = 120;    /* aka 2 minutes of event computation */
  u3_Host.ops_u.sad_h = 512;    /* MB dirty */
  u3_Host.ops_u.sat_h = 16384;  /* tasks between checks of dirty memory */
#ifdef VERE64
  u3_Host.ops_u.lut_y = 34;     /* aka 16G */
#else
  u3_Host.ops_u.lut_y = 31;     /* aka  2G */
#endif
  u3_Host.ops_u.lom_y = 31;
  u3_Host.ops_u.jum_y = 23;     /* aka 1MB */

  u3_Host.ops_u.siz_i =
#if defined(U3_OS_windows)
    0xf00000000;
#elif (defined(U3_CPU_aarch64) && defined(U3_OS_linux))
  // 500 GiB is as large as musl on aarch64 wants to allow
  0x7d00000000;
#else
  0x10000000000;
#endif

  u3C.eph_c = 0;
  u3C.tos_w = 0;
}

/* _main_pier_run(): get pier from binary path (argv[0]), if appropriate
*/
static c3_c*
_main_pier_run(c3_c* bin_c)
{
  c3_c* dir_c = 0;
  c3_h  bin_h = strlen(bin_c);
  c3_h  len_h = strlen(U3_BIN_ALIAS);

  //  no args, argv[0] == $pier/.run
  //
  if (  (len_h <= bin_h)
     && (0 == strcmp(bin_c + (bin_h - len_h), U3_BIN_ALIAS)) )
  {
    bin_c = strdup(bin_c); // dirname can modify
    dir_c = _main_repath(dirname(bin_c));
    c3_free(bin_c);
  }

  return dir_c;
}

/* _main_add_prop(): add a boot prop to u3_Host.ops_u.vex_u.
*/
u3_even*
_main_add_prop(c3_i kin_i, c3_c* loc_c)
{
  u3_even* nex_u = c3_calloc(sizeof(*nex_u));
  nex_u->kin_i = kin_i;
  nex_u->loc_c = loc_c;
  nex_u->pre_u = u3_Host.ops_u.vex_u;
  u3_Host.ops_u.vex_u = nex_u;
  return nex_u;
}

/* _main_getopt(): extract option map from command line.
*/
static u3_noun
_main_getopt(c3_i argc, c3_c** argv)
{
  c3_i ch_i, lid_i;
  c3_h arg_h;
  c3_o want_creat_o = c3n;

  static struct option lop_u[] = {
    { "arvo",                required_argument, NULL, 'A' },
    { "abort",               no_argument,       NULL, 'a' },
    { "bootstrap",           required_argument, NULL, 'B' },
    { "http-ip",             required_argument, NULL, 'b' },
    { "memo-cache-limit",    required_argument, NULL, 'C' },
    { "pier",                required_argument, NULL, 'c' },
    { "replay",              no_argument,       NULL, 'D' },
    { "daemon",              no_argument,       NULL, 'd' },
    { "ethereum",            required_argument, NULL, 'e' },
    { "fake",                required_argument, NULL, 'F' },
    { "key-string",          required_argument, NULL, 'G' },
    { "gc",                  no_argument,       NULL, 'g' },
    { "dns-root",            required_argument, NULL, 'H' },
    { "inject",              required_argument, NULL, 'I' },
    { "import",              required_argument, NULL, 'i' },
    { "ivory-pill",          required_argument, NULL, 'J' },
    { "json-trace",          no_argument,       NULL, 'j' },
    { "jumbo-bloq",          required_argument, NULL, c3__bloq },
    { "kernel-stage",        required_argument, NULL, 'K' },
    { "key-file",            required_argument, NULL, 'k' },
    { "loom",                required_argument, NULL, c3__loom },
    { "local",               no_argument,       NULL, 'L' },
    { "lite-boot",           no_argument,       NULL, 'l' },
    { "keep-cache-limit",    required_argument, NULL, 'M' },
    { "replay-to",           required_argument, NULL, 'n' },
    { "profile",             no_argument,       NULL, 'P' },
    { "ames-port",           required_argument, NULL, 'p' },
    { "http-port",           required_argument, NULL, c3__http },
    { "https-port",          required_argument, NULL, c3__htls },
    { "snap-work",           required_argument, NULL, c3__snwo },
    { "snap-time",           required_argument, NULL, c3__snap },  //  ignored
    { "snap-dirty",          required_argument, NULL, c3__sndi },
    { "snap-tasks",          required_argument, NULL, c3__snta },
    { "no-conn",             no_argument,       NULL, c3__noco },
    { "no-dock",             no_argument,       NULL, c3__nodo },
    { "quiet",               no_argument,       NULL, 'q' },
    { "versions",            no_argument,       NULL, 'R' },
    { "skip-battery-hashes", no_argument,       NULL, 'S' },
    { "autoselect-pill",     no_argument,       NULL, 's' },
    { "no-tty",              no_argument,       NULL, 't' },
    { "bootstrap-url",       required_argument, NULL, 'u' },
    { "verbose",             no_argument,       NULL, 'v' },
    { "name",                required_argument, NULL, 'w' },
    { "scry",                required_argument, NULL, 'X' },
    { "exit",                no_argument,       NULL, 'x' },
    { "yolo",                no_argument,       NULL, 'y' },
    { "scry-into",           required_argument, NULL, 'Y' },
    { "scry-format",         required_argument, NULL, 'Z' },
    //
    { "prop-file",           required_argument, NULL, 1 },
    { "prop-url",            required_argument, NULL, 2 },
    { "prop-name",           required_argument, NULL, 3 },
    //
    { "urth-loom",           required_argument, NULL,  5 },
    { "no-demand",           no_argument,       NULL,  6 },
    { "swap",                no_argument,       NULL,  7 },
    { "swap-to",             required_argument, NULL,  8 },
    { "toss",                required_argument, NULL,  9 },
    { "behn-allow-blocked",  no_argument,       NULL, 10 },
    { "serf-bin",            required_argument, NULL, 11 },
    { "lmdb-map-size",       required_argument, NULL, 12 },
    { "gc-abort",            no_argument,       NULL, 13 },
    { "no-migrate",          no_argument,       NULL, 14 },
    { "sand-zone",           required_argument, NULL, 15 },
    { "blob-wire",           no_argument,       NULL, 16 },
    //
    { NULL, 0, NULL, 0 },
  };

  while ( -1 != (ch_i=getopt_long(argc, argv,
                 "A:B:C:DF:G:H:I:J:K:LM:PRSX:Y:Z:ab:c:de:gi:jk:ln:p:q:stu:vw:xy",
                 lop_u, &lid_i)) )
  {
    switch ( ch_i ) {
      case 1: case 2: case 3: {  //  prop-*
        _main_add_prop(ch_i, strdup(optarg));
        break;
      }
      case 5: {  //  urth-loom
        if (_main_read_loom("urth-loom", optarg, &u3_Host.ops_u.lut_y)) {
          return c3n;
        }
        break;
      }
      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        break;
      }
      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        break;
      }
      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.eph_c = strdup(optarg);
        break;
      }
      case 9: {  //  toss
        u3_Host.ops_u.tos = c3y;
        if ( 1 != sscanf(optarg, "%" PRIc3_w, &u3C.tos_w) ) {
          return c3n;
        }
        break;
      }
      case 10: { //  behn-allow-blocked
        u3_Host.ops_u.beb = c3y;
        break;
      }
      case 11: {  // serf-bin
        u3_Host.wrk_c = strdup(optarg);
        break;
      }
      case 12: { //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          return c3n;
        }

        break;
      }
      case 13: {  // gc-abort
        u3_Host.ops_u.gab_abort = c3y;
        u3_Host.ops_u.gab = c3y;
        break;
      }
      case 14: {  //  no-migrate
        u3C.wag_h |= u3o_no_migrate;
        break;
      }
      case 15: {  //  sand-zone
        if ( c3n == _main_readn(optarg, 1 << 16, &u3_Host.ops_u.san_w) ) {
          return c3n;
        }
        u3C.san_w = u3_Host.ops_u.san_w;
        break;
      }
      case 16: {  //  blob-wire
        u3_Host.ops_u.bwi_o = c3y;
        break;
      }
      //  special args
      //
      case c3__bloq: {
        if (_main_readw(optarg, 30, &arg_h)) {
          return c3n;
        } else u3_Host.ops_u.jum_y = arg_h;
        if ( 13 > u3_Host.ops_u.jum_y ) {
          return c3n;
        }
        break;
      }
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          return c3n;
        }
        break;
      }
      case c3__http: {
        if ( c3n == _main_readw(optarg, 65536, &arg_h) ) {
          return c3n;
        } else u3_Host.ops_u.per_s = arg_h;
        break;
      }
      case c3__htls: {
        if ( c3n == _main_readw(optarg, 65536, &arg_h) ) {
          return c3n;
        } else u3_Host.ops_u.pes_s = arg_h;
        break;
      }
      case c3__noco: {
        u3_Host.ops_u.con = c3n;
        break;
      }
      case c3__nodo: {
        u3_Host.ops_u.doc = c3n;
        break;
      }
      //  --snap-time set a wall-clock timer, which is gone: its value
      //  says nothing about work done, so it's accepted and ignored
      //
      case c3__snap: {
        fprintf(stderr, "urbit: warning: --snap-time is ignored; snapshots "
                        "now follow work done (see --snap-work, --snap-dirty)\r\n");
        break;
      }
      case c3__snwo: {
        if ( c3n == _main_readw(optarg, 65536, &arg_h) ) {
          return c3n;
        } else {
          u3_Host.ops_u.sap_h = arg_h * 60;
          if ( 0 == u3_Host.ops_u.sap_h )
            return c3n;
        }
        break;
      }
      case c3__sndi: {
        if ( c3n == _main_readw(optarg, 1 << 30, &arg_h) ) {
          return c3n;
        }
        u3_Host.ops_u.sad_h = arg_h;
        break;
      }
      case c3__snta: {
        if (  (c3n == _main_readw(optarg, 1 << 30, &arg_h))
           || (0 == arg_h) )
        {
          return c3n;
        }
        u3_Host.ops_u.sat_h = arg_h;
        break;
      }
      //  opts with args
      //
      case 'A': {
        u3_Host.ops_u.arv_c = _main_repath(optarg);
        break;
      }
      case 'B': {
        u3_Host.ops_u.pil_c = _main_repath(optarg);
        break;
      }
      case 'b': {
        u3_Host.ops_u.bin_c = strdup(optarg);
        break;
      }
      case 'C': {
        if ( c3n == _main_readn(optarg, 1000000000, &u3_Host.ops_u.hap_w) ) {
          return c3n;
        }
        u3C.hap_w = u3_Host.ops_u.hap_w;
        break;
      }
      case 'c': {
        u3_Host.dir_c     = _main_repath(optarg);
        u3_Host.ops_u.nuu = c3y;
        break;
      }
      case 'e': {
        u3_Host.ops_u.eth_c = strdup(optarg);
        break;
      }
      case 'F': {
        u3_Host.ops_u.fak_c = _main_presig(optarg);
        u3_Host.ops_u.net   = c3n;
        u3_Host.ops_u.nuu   = c3y;
        break;
      }
      case 'G': {
        u3_Host.ops_u.gen_c = strdup(optarg);
        break;
      }
      case 'H': {
        u3_Host.ops_u.dns_c = strdup(optarg);
        break;
      }
      case 'I': {
        u3_Host.ops_u.jin_c = _main_repath(optarg);
        break;
      }
      case 'i': {
        u3_Host.ops_u.imp_c = _main_repath(optarg);
        break;
      }
      case 'J': {
        u3_Host.ops_u.lit_c = _main_repath(optarg);
        break;
      }
      case 'K': {
        if ( c3n == _main_readw(optarg, 256, &u3_Host.ops_u.kno_h) ) {
          return c3n;
        }
        break;
      }
      case 'k': {
        u3_Host.ops_u.key_c = _main_repath(optarg);
        break;
      }
      case 'M': {
        if ( c3n == _main_readn(optarg, 1000000000, &u3_Host.ops_u.per_w) ) {
          return c3n;
        }
        u3C.per_w = u3_Host.ops_u.per_w;
        break;
      }
      case 'n': {
        u3_Host.ops_u.til_c = strdup(optarg);
        break;
      }
      case 'p': {
        if ( c3n == _main_readw(optarg, 65536, &arg_h) ) {
          return c3n;
        } else u3_Host.ops_u.por_s = arg_h;
        break;
      }
      case 'R': {
        u3_Host.ops_u.rep = c3y;
        return c3y;
      }
      case 'u': {
        u3_Host.ops_u.url_c = strdup(optarg);
        break;
      }
      case 'w': {
        u3_Host.ops_u.who_c = _main_presig(optarg);
        u3_Host.ops_u.nuu = c3y;
        break;
      }
      case 'X': {
        u3_Host.ops_u.pek_c = strdup(optarg);
        break;
      }
      case 'x': {
        u3_Host.ops_u.tex = c3y;
        break;
      }
      case 'Y': {
        u3_Host.ops_u.puk_c = strdup(optarg);
        break;
      }
      case 'Z': {
        u3_Host.ops_u.puf_c = strdup(optarg);
        break;
      }
      //  opts without args
      //
      case 'a': { u3_Host.ops_u.abo = c3y; break; }
      case 'D': { u3_Host.ops_u.dry = c3y; break; }
      case 'd': { u3_Host.ops_u.dem = c3y; break; }
      case 'g': { u3_Host.ops_u.gab = c3y; break; }
      case 'j': { u3_Host.ops_u.tra = c3y; break; }
      case 'L': { u3_Host.ops_u.net = c3n; break; }
      case 'l': { u3_Host.ops_u.lit = c3y; break; }
      case 'P': { u3_Host.ops_u.pro = c3y; break; }
      case 'q': { u3_Host.ops_u.qui = c3y; break; }
      case 's': { u3_Host.ops_u.git = c3y; break; }
      case 'S': { u3_Host.ops_u.has = c3y; break; }
      case 't': { u3_Host.ops_u.tem = c3y; break; }
      case 'v': { u3_Host.ops_u.veb = c3y; break; }
      case 'y': { u3_Host.ops_u.yol = c3y; break; }
      //  unknown opt
      //
      case '?': default: {
        return c3n;
      }
    }
  }

#if !defined(U3_OS_PROF)
  if (u3_Host.ops_u.pro == c3y) {
    fprintf(stderr, "profiling isn't yet supported on your OS\r\n");
    return c3n;
  }
#endif

  if ( 0 != u3_Host.ops_u.fak_c ) {
    if ( 28 < strlen(u3_Host.ops_u.fak_c) ) {
      fprintf(stderr, "fake comets are forbidden\r\n");
      return c3n;
    }
    if ( 0 != u3_Host.ops_u.who_c ) {
      fprintf(stderr, "-F and -w cannot be used together\r\n");
      return c3n;
    }

    u3_Host.ops_u.who_c = strdup(u3_Host.ops_u.fak_c);
    u3_Host.ops_u.has = c3y;  /* no battery hashing on fake ships. */
    u3_Host.ops_u.net = c3n;  /* no networking on fake ships. */
  }

  if ( argc == optind && u3_Host.ops_u.nuu != c3y ) {
    if ( !(u3_Host.dir_c = _main_pier_run(argv[0])) ) {
      //  no trailing arg, argv[0] != $pier/.run, not making new pier: invalid command
      fprintf(stderr, "no pier provided\n");
      return c3n;
    }
  }
  else if ( argc != optind ) {
    if ( u3_Host.ops_u.nuu == c3y || argc > (optind + 1) ) {
      //  path with new pier or multiple paths: invalid command
      fprintf(stderr, "too many arguments\n");
      return c3n;
    }
    u3_Host.dir_c = _main_repath(argv[optind]);
  }

  if ( 0 == u3_Host.dir_c ) {
    u3_Host.dir_c = strdup(1 + u3_Host.ops_u.who_c);
  }

  //  daemon mode (-d) implies disabling terminal assumptions (-t)
  //
  if ( c3y == u3_Host.ops_u.dem ) {
    u3_Host.ops_u.tem = c3y;
  }

  {
    struct stat s;
    //  catch invalid boot
    if ( 0 != stat(u3_Host.dir_c, &s) ) {
      if ( u3_Host.ops_u.nuu != c3y ) {
        fprintf(stderr, "couldn't find pier %s\n", u3_Host.dir_c);
        exit(1);
      }
    }
    //  catch invalid boot of existing pier
    else {
      if ( u3_Host.ops_u.nuu == c3y ) {
        fprintf(stderr, "tried to create pier %s but it already exists\n", u3_Host.dir_c);
        fprintf(stderr, "normal usage: %s %s\n", argv[0], u3_Host.dir_c);
        exit(1);
      }
      else if ( 0 != access(u3_Host.dir_c, W_OK) ) {
        fprintf(stderr, "urbit: write permissions are required for %s\n", u3_Host.dir_c);
        exit(1);
      }
    }
  }

  if ( u3_Host.ops_u.nuu != c3y && u3_Host.ops_u.pil_c != 0 ) {
    fprintf(stderr, "-B only makes sense when creating a new ship\n");
    return c3n;
  }

  if ( u3_Host.ops_u.nuu != c3y && u3_Host.ops_u.gen_c != 0 ) {
    fprintf(stderr, "-G only makes sense when creating a new ship\n");
    return c3n;
  }

  if ( u3_Host.ops_u.nuu != c3y && u3_Host.ops_u.dns_c != 0 ) {
    fprintf(stderr, "-H only makes sense when creating a new ship\n");
    return c3n;
  }

  if ( u3_Host.ops_u.nuu != c3y && u3_Host.ops_u.key_c != 0 ) {
    fprintf(stderr, "-k only makes sense when creating a new ship\n");
    return c3n;
  }

  if ( u3_Host.ops_u.nuu != c3y && u3_Host.ops_u.url_c != 0 ) {
    fprintf(stderr, "-u only makes sense when creating a new ship\n");
    return c3n;
  }

  if ( u3_Host.ops_u.url_c != 0 && u3_Host.ops_u.pil_c != 0 ) {
    fprintf(stderr, "-B and -u cannot be used together\n");
    return c3n;
  }
  else if ( u3_Host.ops_u.nuu == c3y
           && u3_Host.ops_u.url_c == 0
           && u3_Host.ops_u.git == c3n ) {

    c3_c version_c[strlen(URBIT_VERSION) + 1];
    strcpy(version_c, URBIT_VERSION);
    c3_c* hyphen_c = strchr(version_c, '-');
    // URBIT_VERSION has the form {version}-{commit_sha} when built on
    // non-"live" channels, which means we need to strip off the trailing commit
    // SHA in those cases.
    if ( hyphen_c ) {
      *hyphen_c = '\0';
    }
    //TODO  use brass pill from b.u.org/props/etc eventually
    c3_i res_i = asprintf(&u3_Host.ops_u.url_c,
                          "https://bootstrap.urbit.org/urbit-v%s.pill",
                          version_c);
    if ( res_i < 0 ) {
      fprintf(stderr, "failed to construct pill URL\n");
      return c3n;
    }
  }
  else if ( u3_Host.ops_u.nuu == c3y
           && u3_Host.ops_u.url_c == 0
           && u3_Host.ops_u.arv_c == 0 ) {

    // implicitly: u3_Host.ops_u.git == c3y
    fprintf(stderr, "-s only makes sense with -A\n");
    return c3n;
  }

  if ( u3_Host.ops_u.pil_c != 0 ) {
    struct stat s;
    if ( stat(u3_Host.ops_u.pil_c, &s) != 0 ) {
      fprintf(stderr, "pill %s not found\n", u3_Host.ops_u.pil_c);
      return c3n;
    }
  }

  if ( u3_Host.ops_u.vex_u != 0 ) {
    struct stat s;
    u3_even* vex_u = u3_Host.ops_u.vex_u;
    while ( vex_u != 0 ) {
      if ( vex_u->kin_i == 1 && stat(vex_u->loc_c, &s) != 0 ) {
        fprintf(stderr, "events file %s not found\n", vex_u->loc_c);
        return c3n;
      }
      vex_u = vex_u->pre_u;
    }
  }

  struct sockaddr_in t;
  if ( u3_Host.ops_u.bin_c != 0 && inet_pton(AF_INET, u3_Host.ops_u.bin_c, &t.sin_addr) == 0 ) {
    fprintf(stderr, "-b invalid IP address\n");
    return c3n;
  }

  if ( u3_Host.ops_u.key_c != 0 ) {
    struct stat s;
    if ( stat(u3_Host.ops_u.key_c, &s) != 0 ) {
      fprintf(stderr, "keyfile %s not found\n", u3_Host.ops_u.key_c);
      return c3n;
    }
  }

  //TODO  split up "default distribution" packages eventually
  // //  if we're not in lite mode, include the default props
  // //
  // if ( u3_Host.ops_u.lit == c3n ) {
  //   _main_add_prop(3, "landscape");
  //   _main_add_prop(3, "webterm");
  //   _main_add_prop(3, "groups");
  // }

  return c3y;
}

/* _cert_store: decoded CA certificates
 */
static STACK_OF(X509_INFO)* _cert_store;

/* _setup_cert_store(): decodes embedded CA certificates
 */
static void
_setup_cert_store()
{
  BIO* cbio = BIO_new_mem_buf(include_ca_bundle_crt, include_ca_bundle_crt_len);
  if ( !cbio || !(_cert_store = PEM_X509_INFO_read_bio(cbio, NULL, NULL, NULL)) ) {
    u3l_log("boot: failed to decode embedded CA certificates");
    exit(1);
  }

  BIO_free(cbio);
}

/* _setup_ssl_x509(): adds embedded CA certificates to a X509_STORE
 */
static void
_setup_ssl_x509(void* arg)
{
  X509_STORE* cts = arg;
  int i;
  for ( i = 0; i < sk_X509_INFO_num(_cert_store); i++ ) {
    X509_INFO *itmp = sk_X509_INFO_value(_cert_store, i);
    if(itmp->x509) {
      X509_STORE_add_cert(cts, itmp->x509);
    }
    if(itmp->crl) {
      X509_STORE_add_crl(cts, itmp->crl);
    }
  }
}

/* _curl_ssl_ctx_cb(): curl SSL context callback
 */
static CURLcode
_curl_ssl_ctx_cb(CURL* curl, SSL_CTX* sslctx, void* param)
{
  X509_STORE* cts = SSL_CTX_get_cert_store(sslctx);
  if (!cts || !_cert_store)
    return CURLE_ABORTED_BY_CALLBACK;

  _setup_ssl_x509(cts);
  return CURLE_OK;
}

/* _setup_ssl_curl(): adds embedded CA certificates to a curl context
 */
static void
_setup_ssl_curl(void* arg)
{
  CURL* curl = arg;
  curl_easy_setopt(curl, CURLOPT_CAINFO, NULL);
  curl_easy_setopt(curl, CURLOPT_CAPATH, NULL);
  curl_easy_setopt(curl, CURLOPT_SSL_CTX_FUNCTION, _curl_ssl_ctx_cb);
}

/* _cw_usage(): print utility usage.
*/
static void
_cw_usage(c3_c* bin_c)
{
  c3_c *use_c[] = {
    "utilities:\n",
    "  %s eval                      evaluate hoon from stdin:\n",
    "  %s cram %.*s              jam state:\n",
    "  %s dock %.*s              copy binary:\n",
    "  %s grab %.*s              measure memory usage:\n",
    "  %s info %.*s              print pier info:\n",
    "  %s meld %.*s              deduplicate and minimize snapshot:\n",
    "  %s melt %.*s              deduplicate snapshot:\n",
    "  %s pack %.*s              defragment snapshot:\n",
    "  %s play %.*s              recompute events:\n",
    "  %s prep %.*s              prepare for upgrade:\n",
    "  %s next %.*s              request upgrade:\n",
    "  %s queu %.*s<at-event>    cue state:\n",
    "  %s chop %.*s              truncate event log:\n",
    "  %s roll %.*s              rollover to new epoch:\n",
    "  %s blob %.*s              garbage-collect blob store:\n",
    "  %s vere ARGS <output dir>    download binary:\n",
    "\nmars, ipc:\n",
    "  boot a pier:\n",
    "    %s boot <pier> <key> <flags> <cache-size>\n",
    "  run a pier:\n",
    "    %s work <pier> <key> <flags> <cache-size> <replay-to>"
    "\n",
    0
  };

  c3_c* d = _main_pier_run(bin_c);
  c3_i  i;

  for ( i=0; use_c[i]; i++ ) {
    fprintf(stderr, use_c[i], bin_c, d ? 0 : 7, "<pier> ");
  }

  c3_free(d);
}

/* u3_ve_usage(): print usage and exit.
*/
static void
u3_ve_usage(c3_i argc, c3_c** argv)
{
  c3_c *use_c[] = {
    "Urbit: a personal server operating function\n",
    "https://urbit.org\n",
    "Version " URBIT_VERSION "\n",
    "\n",
    "Usage: %s [options...] ship_name\n",
    "where ship_name is a @p phonetic representation of an urbit address\n",
    "without the leading '~', and options is some subset of the following:\n",
    "\n",
    "-A, --arvo DIR                Use dir for initial clay sync\n",
    "-a, --abort                   Abort aggressively\n",
    "-B, --bootstrap PILL          Bootstrap from this pill\n",
    "-b, --http-ip IP              Bind HTTP server to this IP address\n",
    "    --blob-wire               Enable async peer-to-peer blob wire transport\n",
    "-C, --memo-cache-limit LIMIT  Set memo cache max size; 0 means uncapped\n",
    "-c, --pier PIER               Create a new urbit in <pier>/\n",
    "-D, --replay                  Recompute from events\n",
    "-d, --daemon                  Daemon mode; implies -t\n",
    "-e, --ethereum URL            Ethereum gateway\n",
    "-F, --fake SHIP               Boot fake urbit; also disables networking\n",
    "-G, --key-string STRING       Private key string (@uw, see also -k)\n"
    "-g, --gc                      Set GC flag\n",
    "-I, --inject FILE             Inject event from jamfile\n",
    "-i, --import FILE             Import pier state from jamfile\n",
    "-J, --ivory-pill PILL         Use custom ivory pill\n",
    "-j, --json-trace              Create json trace file in .urb/put/trace\n",
    "    --jumbo-bloq BLOQ         Set Ames jumbo frame bloq size\n",
    "-K, --kernel-stage STAGE      Start at Hoon kernel version stage\n",
    "-k, --key-file KEYS           Private key file (see also -G)\n",
    "-L, --local                   Local networking only\n",
    "    --loom EXPO               Set loom to binary exponent (31 == 2GB)\n"
    "-l, --lite-boot               Most-minimal startup\n",
    "-M, --keep-cache-limit LIMIT  Set persistent memo cache max size; 0 means default\n",
    "-n, --replay-to NUMBER        Replay up to event\n",
    "-P, --profile                 Profiling\n",
    "-p, --ames-port PORT          Set the ames port to bind to\n",
    "    --http-port PORT          Set the http port to bind to\n",
    "    --https-port PORT         Set the https port to bind to\n",
    "    --snap-work TIME          Snapshot after TIME minutes of event computation (> 0)\n",
    "    --snap-dirty MB           Also snapshot once MB of the loom is dirty (0: never)\n",
    "    --snap-tasks N            Check for dirty memory every N tasks (> 0)\n",
    "-q, --quiet                   Quiet\n",
    "-R, --versions                Report urbit build info\n",
    "-S, --skip-battery-hashes     Disable battery hashing\n",
    "    --sand-zone MB            Megabytes a computation allocates before it\n"
    "                              counts references (default 4, or 8 on\n"
    "                              the 64-bit loom; 0 for none)\n",
    // XX find a way to re-enable
    // "-s, --autoselect-pill      Pill URL from arvo git hash\n",
    "-t, --no-tty                  Disable terminal/tty assumptions\n",
    "-u, --bootstrap-url URL       URL from which to download pill\n",
    "-v, --verbose                 Verbose\n",
    "-w, --name NAME               Initial boot as ~name (with ticket)\n",
    "-X, --scry PATH               Scry, write to file, then exit\n",
    "-x, --exit                    Exit immediately\n",
    "-Y, --scry-into FILE          Optional name of file (for -X)\n",
    "-Z, --scry-format FORMAT      Optional file format ('jam', or aura, for -X)\n",
    "    --no-demand               Skip demand paging\n"
    "    --no-conn                 Do not run control plane\n",
    "    --no-dock                 Skip binary \"docking\" on boot\n",
    "    --swap                    Use an explicit ephemeral (swap-like) file\n",
    "    --swap-to FILE            Specify ephemeral file location\n",
    "    --prop-file FILE          Add a prop into the boot sequence\n"
    "    --prop-url URL            Download a prop into the boot sequence\n",
    "    --prop-name NAME          Download a prop from bootstrap.urbit.org\n",
    "    --gc-abort                Abort the process on leaks, implies -g\n",
    "\n",
    "Development Usage:\n",
    "   To create a development ship, use a fakezod:\n",
    "   %s -F zod -A /path/to/arvo/folder -B /path/to/pill -c zod\n",
    "\n",
    "   For more information about developing on urbit, see:\n",
    "   https://github.com/urbit/urbit/blob/master/CONTRIBUTING.md\n",
    "\n",
    "Simple Usage: \n",
    "   %s -c <my-comet> to create a comet (anonymous urbit)\n",
    "   %s -w <my-planet> -k <my-key-file> if you own a planet\n",
    "   %s <my-planet or my-comet> to restart an existing urbit\n",
    0
  };

  c3_i i;
  for ( i=0; use_c[i]; i++ ) {
    fprintf(stderr, use_c[i], argv[0]);
  }
  _cw_usage(argv[0]);
  exit(1);
}

#if 0
/* u3_ve_panic(): panic and exit.
*/
static void
u3_ve_panic(c3_i argc, c3_c** argv)
{
  fprintf(stderr, "%s: gross system failure\n", argv[0]);
  exit(1);
}
#endif

static void
report(void)
{
  printf("urbit %s %s (%zu-bit)\n", URBIT_VERSION, U3_VERE_PACE, 8 * sizeof(c3_w));
  printf("gmp: %s\n", gmp_version);
  #ifndef U3_OS_windows
  printf("sigsegv: %d.%d\n",
         (libsigsegv_version >> 8) & 0xff,
         libsigsegv_version & 0xff);
  #endif
  printf("openssl: %s\n", SSLeay_version(SSLEAY_VERSION));
  printf("libuv: %s\n", uv_version_string());
  printf("libh2o: %d.%d.%d\n",
         H2O_LIBRARY_VERSION_MAJOR,
         H2O_LIBRARY_VERSION_MINOR,
         H2O_LIBRARY_VERSION_PATCH);
  printf("lmdb: %d.%d.%d\n",
         MDB_VERSION_MAJOR,
         MDB_VERSION_MINOR,
         MDB_VERSION_PATCH);
  printf("curl: %d.%d.%d\n",
         LIBCURL_VERSION_MAJOR,
         LIBCURL_VERSION_MINOR,
         LIBCURL_VERSION_PATCH);
}

/* _stop_exit(): exit immediately.
*/
static void
_stop_exit(c3_i int_i)
{
  //  explicit fprintf to avoid allocation in u3l_log
  //
  fprintf(stderr, "\r\n[received keyboard stop signal, exiting]\r\n");
  u3_king_bail();
}

/* _stop_on_boot_completed_cb(): exit gracefully after boot is complete
*/
static void
_stop_on_boot_completed_cb()
{
  u3_king_exit();
}

/* _cw_io_fail(): failure stub.
*/
static void
_cw_io_fail(void* ptr_v, ssize_t err_i, const c3_c* err_c)
{
  if ( UV_EOF == err_i ) {
    fprintf(stderr, "mars: urth unexpectedly shut down\r\n");
  }
  else {
    fprintf(stderr, "mars: ipc error: %s\r\n", err_c);
  }

  exit(1);
}

/* _cw_king_fail(): local failure stub.
*/
static void
_cw_king_fail(void* ptr_v, ssize_t err_i, const c3_c* err_c)
{
  fprintf(stderr, "king: eval error: %s\r\n", err_c);
  exit(1);
}

/* _cw_io_over(): stand-in for output too large to send.
**
**   a slog says so in one line; a flog is cut short, with a marker.
**   none for anything else: the stream then bails.
*/
static u3_weak
_cw_io_over(u3_noun pel, c3_d len_d)
{
  u3_noun tag, dat, pri, tan;

  if ( c3n == u3r_cell(pel, &tag, &dat) ) {
    return u3_none;
  }

  if ( (c3__slog == tag) && (c3y == u3r_cell(dat, &pri, &tan)) ) {
    u3_noun gof = u3_newt_goof("slog", len_d);
    u3_noun tac = u3k(u3h(u3t(gof)));

    u3z(gof);
    return u3nt(c3__slog, u3k(pri), tac);
  }

  if ( (c3__flog == tag) && (c3y == u3ud(dat)) ) {
    c3_c  mar_c[96];
    c3_d  max_d = u3_newt_max();
    c3_w  mar_w = snprintf(mar_c, sizeof(mar_c),
                           " [cut: %" PRIc3_d " bytes, past the cap]",
                           len_d);
    //  room for the marker and the jam's own length prefix
    //
    c3_d  cut_d = ( max_d > (mar_w + 64) ) ? (max_d - mar_w - 64) : 0;
    c3_d  met_d = u3r_met(3, dat);
    c3_y* buf_y;
    u3_noun cut;

    cut_d = c3_min(cut_d, met_d);
    buf_y = c3_malloc(cut_d + mar_w);
    u3r_bytes(0, cut_d, buf_y, dat);
    memcpy(buf_y + cut_d, mar_c, mar_w);
    cut = u3i_bytes(cut_d + mar_w, buf_y);
    c3_free(buf_y);

    return u3nc(c3__flog, cut);
  }

  return u3_none;
}

/* _cw_io_send(): send plea back to daemon.
*/
static void
_cw_io_send(u3_noun pel)
{
  c3_d  len_d;
  c3_y* byt_y;

  u3s_ram_xeno(pel, &len_d, &byt_y);

  if ( c3n == u3_newt_fits(len_d) ) {
    u3_weak ovr = _cw_io_over(pel, len_d);

    if ( u3_none != ovr ) {
      c3_free(byt_y);
      u3s_ram_xeno(ovr, &len_d, &byt_y);
      u3z(ovr);
    }
  }

  u3_newt_send(&out_u, len_d, byt_y);
  u3z(pel);
}

/* _cw_io_send_slog(): send hint output (hod is [priority tank]).
*/
static void
_cw_io_send_slog(u3_noun hod)
{
  _cw_io_send(u3nc(c3__slog, hod));
}

/* _cw_io_send_stdr(): send stderr output (%flog).
*/
static void
_cw_io_send_stdr(c3_c* str_c)
{
  _cw_io_send(u3nc(c3__flog, u3i_string(str_c)));
}

/* _cw_init_io(): initialize i/o streams.
*/
static void
_cw_init_io(uv_loop_t* lup_u)
{
  //  mars is spawned with [FD 0] = events and [FD 1] = effects
  //  we dup [FD 0 & 1] so we don't accidentally use them for something else
  //  we replace [FD 0] (stdin) with a fd pointing to /dev/null
  //  we replace [FD 1] (stdout) with a dup of [FD 2] (stderr)
  //
  c3_i nul_i = c3_open(c3_dev_null, O_RDWR, 0);
  c3_i inn_i = dup(0);
  c3_i out_i = dup(1);

  dup2(nul_i, 0);
  dup2(2, 1);

  close(nul_i);

  //  set stream I/O to unbuffered because it's now a pipe not a console
  //
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);

  //  Ignore SIGPIPE signals.
  //
#ifndef U3_OS_windows
  {
    sigset_t set_s;
    sigemptyset(&set_s);
    sigaddset(&set_s, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &set_s, NULL);
  }
#endif

  //  configure pipe to daemon process
  //
  {
    c3_i err_i;
    err_i = uv_timer_init(lup_u, &inn_u.tim_u);
    u3_assert(!err_i);
    err_i = uv_pipe_init(lup_u, &inn_u.pyp_u, 0);
    u3_assert(!err_i);
    uv_pipe_open(&inn_u.pyp_u, inn_i);
    err_i = uv_pipe_init(lup_u, &out_u.pyp_u, 0);
    u3_assert(!err_i);
    uv_pipe_open(&out_u.pyp_u, out_i);

    uv_stream_set_blocking((uv_stream_t*)&out_u.pyp_u, 1);
  }
}

#ifdef U3_OS_windows
/* _cw_intr_win_cb(): invoked when urth signals ctrl-c.
 */
static void
_cw_intr_win_cb(PVOID param, BOOLEAN timedOut)
{
  rsignal_raise(SIGINT);
}

/* _cw_intr_win(): initialize ctrl-c handling.
 */
static void
_cw_intr_win(c3_c* han_c)
{
  HANDLE h;
  if ( 1 != sscanf(han_c, "%" PRIu64, (c3_d*)&h) ) {
    fprintf(stderr, "mars: ctrl-c event: bad handle %s: %s\r\n",
            han_c, strerror(errno));
  }
  else {
    if ( !RegisterWaitForSingleObject(&h, h, _cw_intr_win_cb,
                                      NULL, INFINITE, 0) )
      {
        fprintf(stderr,
                "mars: ctrl-c event: RegisterWaitForSingleObject(%llu) failed (%lu)\r\n",
                (c3_d)h, GetLastError());
      }
  }
}
#endif

/* _cw_load_pier(): open event log
*/
static u3_disk*
_cw_load_pier(c3_c* dir_c)
{
  u3_disk* log_u = u3_disk_load(dir_c, u3_dlod_last);

  if ( !log_u ) {
    fprintf(stderr, "unable to open event log\n");
    exit(1);
  }

  u3_Host.eve_d = u3A->eve_d;

  return log_u;
}

/* _cw_measure_note(): record an offline pack, meld or melt [op_c] in
**                     the pier's measurement logs, if it keeps any.
*/
static void
_cw_measure_note(u3_disk*    log_u,
                 const c3_c* op_c,
                 c3_w        opt_w,
                 c3_d        bef_d,
                 c3_w        gan_w)
{
  c3_c*   who_c = 0;
  u3_meta met_u;

  if ( !u3e_measure_dir(u3_Host.dir_c) ) {
    return;
  }

  //  @p needs the kernel, which a loaded snapshot has
  //
  if ( u3A->eve_d && (c3y == u3_disk_read_meta(log_u->mdb_u, &met_u)) ) {
    who_c = u3_ship_to_string(met_u.who_d);
  }

  u3e_measure_note(u3_Host.dir_c, URBIT_VERSION, who_c,
                   op_c, opt_w, bef_d, gan_w);
  c3_free(who_c);
}

/* _cw_dock(): copy binary into pier
*/
static void
_cw_dock(c3_i argc, c3_c* argv[])
{
  switch ( argc ) {
    case 2: {
      if ( !(u3_Host.dir_c = _main_pier_run(argv[0])) ) {
        fprintf(stderr, "unable to find pier\r\n");
        exit (1);
      }
    } break;

    case 3: {
      u3_Host.dir_c = argv[2];
    } break;

    default: {
      fprintf(stderr, "invalid command\r\n");
      exit(1);
    } break;
  }

  _main_self_path();

  u3_king_dock(U3_VERE_PACE);
}

/* _cw_eval_get_string(): read file til EOF and return a malloc'd string
*/
c3_c*
_cw_eval_get_string(FILE* fil_u, size_t siz_i)
{
  c3_i   car_i;
  size_t len_i = 0;
  c3_c*  str_c = c3_malloc(siz_i); //  size is start size

  while( EOF != (car_i = fgetc(fil_u)) ){
    str_c[len_i++] = car_i;
    if( len_i == siz_i ){
      siz_i += 16;
      str_c = c3_realloc(str_c, siz_i);
    }
  }

  str_c[len_i++]='\0';

  return c3_realloc(str_c, len_i);
}

/* _cw_eval_get_newt(): read a newt-encoded jammed noun from file and return a
**                      malloc'd byte buffer
*/
c3_y*
_cw_eval_get_newt(FILE* fil_u, c3_d* len_d)
{
  //  TODO: can't reuse u3_newt_decode; coupled to reading from pipe
  c3_d  i;
  c3_y  hed_y = sizeof(((u3_mess*)NULL)->hed_u.hed_y);
  c3_y* byt_y = c3_malloc(hed_y);

  for ( i = 0; i < hed_y; ++i ) {
    byt_y[i] = fgetc(fil_u);
  }

  if ( 0x0 != byt_y[0] ) {
    fprintf(stderr, "corrupted newt passed to cue\n");
    exit(1);
  }

  *len_d = (((c3_d)byt_y[1]) <<  0)
         | (((c3_d)byt_y[2]) <<  8)
         | (((c3_d)byt_y[3]) << 16)
         | (((c3_d)byt_y[4]) << 24);
  byt_y = c3_realloc(byt_y, *len_d);

  for ( i = 0; i < *len_d; ++i ) {
    byt_y[i] = fgetc(fil_u);
  }

  return byt_y;
}

/* _cw_eval_slog(): print hint output (hod is [priority tank]) to stderr,
**                  since stdout carries the product.
*/
static void
_cw_eval_slog(u3_noun hod)
{
  u3_noun pri, tan;
  c3_h    pri_h;

  if (  (c3y == u3r_cell(hod, &pri, &tan))
     && (c3y == u3r_safe_half(pri, &pri_h)) )
  {
    c3_o dem_o = u3_Host.ops_u.dem;

    //  u3_pier_tank() prints to stderr in daemon mode
    //
    u3_Host.ops_u.dem = c3y;
    u3_pier_tank(0, pri_h, u3k(tan));
    u3_Host.ops_u.dem = dem_o;
  }
  else {
    u3l_log("%%bad-slog");
  }

  u3z(hod);
}

/* _cw_eval(): initialize and run the hoon evaluator
*/
static void
_cw_eval(c3_i argc, c3_c* argv[])
{
  u3_mojo std_u;
  c3_i    ch_i, lid_i;
  c3_h    arg_h;
  c3_o    cue_o = c3n;
  c3_o    jam_o = c3n;
  c3_o    kan_o = c3n;
  c3_o    new_o = c3n;

  static struct option lop_u[] = {
    { "loom", required_argument,  NULL, c3__loom },
    { "cue",  no_argument,        NULL, 'c'},
    { "jam",  no_argument,        NULL, 'j' },
    { "newt", no_argument,        NULL, 'n' },
    { "ivory-pill", required_argument, NULL, 'J' },
    //
    { NULL, 0, NULL, 0 }
  };

  while ( -1 != (ch_i=getopt_long(argc, argv, "cjknJ:", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 'c': {
        cue_o = c3y;
      } break;

      case 'j': {
        jam_o = c3y;
      } break;

      case 'k': {
        kan_o = c3y;
      } break;

      case 'n': {
        new_o = c3y;
      } break;

      case 'J': {
        u3_Host.ops_u.lit_c = _main_repath(optarg);
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  cannot have both jam and cue set
  //
  if ( ( c3y == cue_o ) && ( c3y == jam_o ) ) {
    fprintf(stderr, "cannot enable both jam and cue\r\n");
    exit(1);
  }
  //  newt meaningless without jam or cue set
  //
  if ( ( c3y == new_o ) && ( c3n == cue_o ) && ( c3n == jam_o) ) {
    fprintf(stderr, "newt meaningless w/o jam or cue; ignoring\r\n");
    new_o = c3n;
  }
  //  argv[optind] is always "eval"
  //
  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  //  configure stdout as u3_mojo
  //
  {
    c3_i err_i;
    err_i = uv_pipe_init(uv_default_loop(), &std_u.pyp_u, 0);
    u3_assert(!err_i);
    uv_pipe_open(&std_u.pyp_u, 1);

    std_u.ptr_v = NULL;
    std_u.bal_f = _cw_king_fail;
  }

  //  initialize the Loom and load the Ivory Pill
  //
  {
    u3C.wag_h |= u3o_hashless;

    //  claim the loom and stale loom addresses before the ivory pill, the
    //  CRT or anything else can land on one. windows only; see
    //  u3_disk_stake().
    //
    u3_disk_stake((size_t)1 << u3_Host.ops_u.lom_y);

    u3m_boot_lite((size_t)1 << u3_Host.ops_u.lom_y);
    if ( c3n == u3v_boot_lite(u3_king_ivory(u3_Host.ops_u.lit_c)) ) {
      u3l_log("lite: boot failed");
      exit(1);
    }

    u3C.slog_f = _cw_eval_slog;
  }

  fprintf(stderr, "eval (");
  if ( c3y == cue_o ) {
    fprintf(stderr, "cue");
  } else if ( c3y == jam_o ) {
    fprintf(stderr, "jam");
  } else {
    fprintf(stderr, "run");
  }
  if ( c3y == new_o ) {
    fprintf(stderr, ", newt");
  }
  fprintf(stderr,"):\n");

  //  cue input and pretty-print on stdout
  //
  if ( c3y == cue_o ) {
    c3_d    len_d;
    c3_y*   byt_y;
    u3_weak som;
    if ( c3n == new_o ) {
      fprintf(stderr, "cue only supports newt encoding (for now)\n");
      exit(1);
    }
    byt_y = _cw_eval_get_newt(stdin, &len_d);
    som = u3s_cue_xeno(len_d, byt_y);
    if ( u3_none == som ) {
      fprintf(stderr, "cue failed\n");
      exit(1);
    }
    c3_c* pre_c;
    //  if input is jammed khan output
    if ( c3y == kan_o ) {
      u3_noun cop, uid, mar, res, tan;
      u3x_qual(som, &uid, &mar, &res, &tan);
      //  and if result is a goof
      if ( c3n == res ) {
        //  pretty-print tang to stderr and output only header
        u3_Host.ops_u.dem = c3y;
        u3_pier_punt_goof("eval", u3k(tan));
        cop = som;
        som = u3i_trel(u3k(uid), u3k(mar), u3k(res));
        u3z(cop);
      }
    }
    pre_c = u3m_pretty(som);
    fprintf(stdout, "%s\n", pre_c);
    c3_free(pre_c);
    u3z(som);
    free(byt_y);
  }
  //  jam input and return on stdout
  //
  else if ( c3y == jam_o ) {
    c3_d    len_d = 0;
    c3_c*   evl_c = _cw_eval_get_string(stdin, 10);
    c3_y*   byt_y;
    u3_noun sam = u3i_string(evl_c);
    u3_noun res = u3m_soft(0, u3v_wish_w, sam);
    if ( 0 == u3h(res) ) {                //  successful execution, print output
      u3s_jam_xeno(u3t(res), &len_d, &byt_y);
      if ( c3y == new_o ) {
        u3_newt_send(&std_u, len_d, byt_y);
      } else {
        for ( size_t p=0; p < len_d; p++ ) {
          fprintf(stdout,"\\x%02x", byt_y[p]);
        }
        c3_free(byt_y);
      }
    } else {                              //  error, print stack trace
      u3_pier_punt_goof("eval", u3k(res));
    }
    u3z(res);
    free(evl_c);
  }
  //  slam eval gate with input
  //
  else {
    c3_c*   evl_c = _cw_eval_get_string(stdin, 10);
    //  +wish for an eval gate (virtualized twice for pretty-printing)
    u3_noun gat = u3v_wish("|=(a=@t (sell (slap !>(+>.$) (rain /eval a))))");
    u3_noun res;
    {
      u3_noun sam = u3i_string(evl_c);
      u3_noun cor = u3nc(u3k(u3h(gat)), u3nc(sam, u3k(u3t(u3t(gat)))));
      res = u3m_soft(0, u3n_kick_on, cor);
    }
    if ( 0 == u3h(res) ) {                //  successful execution, print output
      u3_pier_tank(0, 0, u3k(u3t(res)));
    } else {                              //  error, print stack trace
      u3_pier_punt_goof("eval", u3k(res));
    }
    u3z(res);
    u3z(gat);
    free(evl_c);
  }
}

/* _cw_info(): print pier info
*/
static void
_cw_info(c3_i argc, c3_c* argv[])
{
  c3_i lid_i, ch_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "lmdb-map-size", required_argument, NULL, 9 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "info"
  //
  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  fprintf(stderr, "\r\nurbit: %s at event %" PRIu64 "\r\n",
                  u3_Host.dir_c, u3_Host.eve_d);

  u3_disk_slog(log_u);
  printf("\n");


  {
    c3_z  len_z = u3_disk_epoc_list(log_u, 0);
    c3_d* sot_d = c3_malloc(len_z * sizeof(c3_d));
    u3_disk_epoc_list(log_u, sot_d);

    fprintf(stderr, "epocs:\r\n");

    while ( len_z-- ) {
      fprintf(stderr, "  0i%" PRIu64 "\r\n", sot_d[len_z]);
    }

    c3_free(sot_d);
    fprintf(stderr, "\r\n");
  }

  u3_lmdb_stat(log_u->mdb_u, stdout);
  u3_disk_exit(log_u);

  u3m_stop();
}

/* _cw_grab(): gc pier.
*/
static void
_cw_grab(c3_i argc, c3_c* argv[])
{
  c3_i lid_i, ch_i;
  c3_h arg_h;

  u3_Host.ops_u.gab = c3n;
  u3_Host.ops_u.gab_abort = c3n;

  static struct option lop_u[] = {
    { "gc",        no_argument,       NULL, 'g' },
    { "loom",      required_argument, NULL, c3__loom },
    { "no-demand", no_argument,       NULL, 6 },
    { "swap",      no_argument,       NULL, 7 },
    { "swap-to",   required_argument, NULL, 8 },
    { "gc-abort",  no_argument,       NULL, 9 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "g", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 'g': { u3_Host.ops_u.gab = c3y; break; }

      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  // gc-abort
        u3_Host.ops_u.gab_abort = c3y;
        u3_Host.ops_u.gab = c3y;
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "grab"
  //
  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  /*  Set GC flag.
  */
  if ( _(u3_Host.ops_u.gab) ) {
    u3C.wag_h |= u3o_debug_ram;
  }
  if ( _(u3_Host.ops_u.gab_abort) ) {
    u3C.wag_h |= u3o_leak_crash;
  }

  u3m_boot(u3_Host.dir_c, (size_t)1 << u3_Host.ops_u.lom_y);
  u3C.wag_h |= u3o_hashless;
  u3z(u3_mars_grab(c3y));
  u3m_stop();
}

/* _cw_cram(): jam persistent state (rock), and exit.
*/
static void
_cw_cram(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "lmdb-map-size", required_argument, NULL, 9 },
    { "yolo",          no_argument,       NULL, 'y' },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case 'y': {
        u3C.wag_h |= u3o_yolo;
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "cram"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  //  this reads every live page of the image: read it ahead
  //
  u3C.wag_h |= u3o_read_ahead;

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);
  c3_o     ret_o;

  fprintf(stderr, "urbit: cram: preparing\r\n");

  if ( c3n == (ret_o = u3u_cram(u3_Host.dir_c, u3_Host.eve_d)) ) {
    fprintf(stderr, "urbit: cram: unable to jam state\r\n");
  }
  else {
    fprintf(stderr, "urbit: cram: rock saved at event %" PRIu64 "\r\n", u3_Host.eve_d);
  }

  //  save even on failure, as we just did all the work of deduplication
  //
  u3m_save();
  u3_disk_exit(log_u);

  if ( c3n == ret_o ) {
    exit(1);
  }

  u3m_stop();
}

/* _cw_queu(): cue rock, save, and exit.
*/
static void
_cw_queu(c3_i argc, c3_c* argv[])
{
  c3_i  lid_i, ch_i;
  c3_h  arg_h;
  c3_c* roc_c = 0;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "lmdb-map-size", required_argument, NULL, 9 },
    { "replay-from",   required_argument, NULL, 'r' },
    { "yolo",          no_argument,       NULL, 'y' },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "r:", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case 'r': {
        roc_c = strdup(optarg);
      } break;

      case 'y': {
        u3C.wag_h |= u3o_yolo;
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  if ( !roc_c ) {
    fprintf(stderr, "invalid command, -r $EVENT required\r\n");
    exit(1);
  }

  //  argv[optind] is always "queu"
  //
  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  c3_d eve_d;

  if ( 1 != sscanf(roc_c, "%" PRIu64 "", &eve_d) ) {
    fprintf(stderr, "urbit: queu: invalid number '%s'\r\n", roc_c);
    exit(1);
  }
  else {
    u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

    fprintf(stderr, "urbit: queu: preparing\r\n");

    //  XX can spuriously fail do to corrupt memory-image checkpoint,
    //  need a u3m_half_boot equivalent
    //  workaround is to delete/move the checkpoint in case of corruption
    //
    if ( c3n == u3u_uncram(u3_Host.dir_c, eve_d) ) {
      fprintf(stderr, "urbit: queu: failed\r\n");
      exit(1);
    }

    u3m_save();
    u3_disk_exit(log_u);

    fprintf(stderr, "urbit: queu: rock loaded at event %" PRIu64 "\r\n", eve_d);
    u3m_stop();
  }
}

/* _cw_meld(): canonicalize persistent nouns and compact state.
*/
static void
_cw_meld(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "gc-early",      no_argument,       NULL, 9 },
    { "lmdb-map-size", required_argument, NULL, 10 },
    { "memo-drop",     no_argument,       NULL, 11 },
    { "ford-drop",     no_argument,       NULL, 12 },
    { "prune-cold",    no_argument,       NULL, 13 },
    { NULL, 0, NULL, 0 }
  };

  c3_w opt_w = 0;

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  gc-early
        u3C.wag_h |= u3o_check_corrupt;
        break;
      }

      case 10: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case 11: {  //  memo-drop
        opt_w |= u3_melt_memo;
        break;
      }

      case 12: {  //  ford-drop
        opt_w |= u3_melt_ford;
        break;
      }

      case 13: {  //  prune-cold
        opt_w |= u3_melt_cold;
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "meld"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3C.wag_h |= u3o_hashless;

  //  this reads every live page of the image: read it ahead
  //
  u3C.wag_h |= u3o_read_ahead;

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  {
    c3_d bef_d = u3e_measure_open();
    c3_w gan_w = u3_meld_all(stderr, opt_w);

    _cw_measure_note(log_u, "meld", opt_w, bef_d, gan_w);
    u3a_print_memory(stderr, "urbit: meld: gained", gan_w);
  }

  u3m_save();
  u3_disk_exit(log_u);
  u3m_stop();
}

/* _cw_melt(): canonicalize persistent nouns.
*/
static void
_cw_melt(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",      required_argument, NULL, c3__loom },
    { "no-demand", no_argument,       NULL, 6 },
    { "swap",      no_argument,       NULL, 7 },
    { "swap-to",   required_argument, NULL, 8 },
    { "gc-early",  no_argument,       NULL, 9 },
    { "yolo",      no_argument,       NULL, 'y' },
    { "prune-cold", no_argument,      NULL, 10 },
    { "memo-drop", no_argument,       NULL, 11 },
    { "ford-drop", no_argument,       NULL, 12 },
    { "dry",       no_argument,       NULL, 13 },
    { "at",        required_argument, NULL, 14 },
    { "no-report", no_argument,       NULL, 15 },
    { "save-report", no_argument,     NULL, 16 },
    { NULL, 0, NULL, 0 }
  };

  c3_w  opt_w = u3_melt_tell | u3_melt_mass;
  c3_t  dry_t = 0;
  c3_t  sav_t = 0;
  c3_c* pax_c[32];
  c3_w  pax_w = 0;

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  gc-early
        u3C.wag_h |= u3o_check_corrupt;
        break;
      }

      case 'y': {
        u3C.wag_h |= u3o_yolo;
      } break;

      case 10: {  //  prune-cold
        opt_w |= u3_melt_cold;
      } break;

      case 11: {  //  memo-drop
        opt_w |= u3_melt_memo;
      } break;

      case 12: {  //  ford-drop
        opt_w |= u3_melt_ford;
      } break;

      case 13: {  //  dry: report only; no snapshot, never roll the epoch
        dry_t = 1;
        u3C.wag_h |= u3o_yolo;
      } break;

      case 14: {  //  at: only the roots at or under this label path
        if ( pax_w == (sizeof(pax_c) / sizeof(*pax_c)) ) {
          fprintf(stderr, "too many --at paths\r\n");
          exit(1);
        }
        pax_c[pax_w++] = optarg;
      } break;

      case 15: {  //  no-report: melt only; measure and report nothing
        opt_w &= ~u3_melt_tell;
      } break;

      case 16: {  //  save-report: also write the report to <pier>/.urb/put
        sav_t = 1;
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "melt"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3C.wag_h |= u3o_hashless;

  if ( sav_t && !(opt_w & u3_melt_tell) ) {
    fprintf(stderr, "--save-report and --no-report can't both be given\r\n");
    exit(1);
  }

  //  the prune takes a battery for unreachable when nothing live holds
  //  that very noun, so it needs the whole state canonical
  //
  if ( pax_w && (opt_w & u3_melt_cold) ) {
    fprintf(stderr, "--at and --prune-cold can't both be given\r\n");
    exit(1);
  }

  //  without the report, the labels only matter to a partial melt
  //
  if ( !(opt_w & u3_melt_tell) && !pax_w ) {
    opt_w &= ~u3_melt_mass;
  }

  //  the startup rebuild of the home-road hashcons set canonicalizes the
  //  runtime's caches before melt sees them: have it measure what it frees
  //
  u3m_Ream_tel_t = !!(opt_w & u3_melt_tell);

  //  this reads every live page of the image: read it ahead
  //
  u3C.wag_h |= u3o_read_ahead;

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  {
    c3_d bef_d = u3e_measure_open();
    c3_w gan_w;

    u3_melt_pick(pax_c, pax_w);
    gan_w = u3_melt_all(stderr, opt_w);

    //  nothing was melted: a mistyped path, or no labels from arvo.
    //  fail, and leave the snapshot as it was
    //
    if ( pax_w && !u3_melt_hits() ) {
      fprintf(stderr, "urbit: melt: nothing melted, snapshot not saved\r\n");
      u3_disk_exit(log_u);
      u3m_stop();
      exit(1);
    }

    c3_c sum_c[256];

    snprintf(sum_c, sizeof(sum_c),
             "melt-report: vere=%s bits=%u dry=%u picked=%u event=%" PRIu64
             " ms=%" PRIu64 " gained=%" PRIu64 "\n",
             URBIT_VERSION, (c3_h)(8 * sizeof(c3_w)), (c3_h)dry_t,
             (c3_h)pax_w,
             u3A->eve_d, u3e_measure_ms() - bef_d,
             (c3_d)gan_w * sizeof(c3_w));
    if ( opt_w & u3_melt_tell ) {
      fprintf(stderr, "%.*s\r\n", (c3_i)strlen(sum_c) - 1, sum_c);
    }

    //  the report, in the pier, if asked for: named for the event and
    //  the time, since an offline melt leaves the event where it was,
    //  and never written over a report that's there
    //
    if ( sav_t ) {
      c3_c        fil_c[8193];
      c3_d        now_d = (c3_d)time(0);
      c3_w        num_w = 0;
      struct stat buf_u;
      FILE*       rep_u = 0;

      snprintf(fil_c, sizeof(fil_c), "%s/.urb/put", u3_Host.dir_c);
      c3_mkdir(fil_c, 0700);

      snprintf(fil_c, sizeof(fil_c),
               "%s/.urb/put/melt-report-%" PRIu64 "-%" PRIu64 ".txt",
               u3_Host.dir_c, u3A->eve_d, now_d);

      while ( (0 == stat(fil_c, &buf_u)) && (++num_w < 1000) ) {
        snprintf(fil_c, sizeof(fil_c),
                 "%s/.urb/put/melt-report-%" PRIu64 "-%" PRIu64
                 "-%" PRIc3_w ".txt",
                 u3_Host.dir_c, u3A->eve_d, now_d, num_w);
      }

      if ( 1000 == num_w ) {
        fprintf(stderr, "urbit: melt: report not saved: no free name\r\n");
      }
      else if ( (rep_u = c3_fopen(fil_c, "w")) ) {
        fputs(u3_melt_told(), rep_u);
        fputs(sum_c, rep_u);
        fclose(rep_u);
        fprintf(stderr, "urbit: melt: report saved to %s\r\n", fil_c);
      }
      else {
        fprintf(stderr, "urbit: melt: report not saved: %s\r\n",
                        strerror(errno));
      }
    }

    if ( dry_t ) {
      u3a_print_memory(stderr, "urbit: melt: would gain", gan_w);
      fprintf(stderr, "urbit: melt: dry run, snapshot not saved\r\n");
      u3_disk_exit(log_u);
      u3m_stop();
      return;
    }

    //  the measure log notes what the melt dropped, as before
    //
    _cw_measure_note(log_u, "melt",
                     opt_w & (u3_melt_memo | u3_melt_ford | u3_melt_cold),
                     bef_d, gan_w);
    u3a_print_memory(stderr, "urbit: melt: gained", gan_w);
  }

  u3m_save();
  u3_disk_exit(log_u);
  u3m_stop();
}

/* _cw_next(): request upgrade
*/
static void
_cw_next(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "arch",      required_argument, NULL, 'a' },
    { "loom",      required_argument, NULL, c3__loom },
    { "no-demand", no_argument,       NULL, 6 },
    { "swap",      no_argument,       NULL, 7 },
    { "swap-to",   required_argument, NULL, 8 },
    { "urth-loom", required_argument, NULL, 9 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "a:", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 'a': {
        if ( 0 != strcmp(optarg, "32") && 0 != strcmp(optarg, "64") ) {
          fprintf(stderr, "invalid --arch, must be 32 or 64\r\n");
          exit(1);
        }
        u3_Host.bit_c = strdup(optarg);
      } break;

      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  urth-loom
        if (_main_read_loom("urth-loom", optarg, &u3_Host.ops_u.lut_y)) {
          exit(1);
        }
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "next"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  if ( !u3_Host.bit_c ) {
#ifdef VERE64
    u3_Host.bit_c = "64";
#else
    u3_Host.bit_c = "32";
#endif
  }

  u3_Host.pep_o = c3y;
  u3_Host.nex_o = c3y;
  u3_Host.ops_u.tem = c3y;
}

/* _cw_pack(): compact memory, save, and exit.
*/
static void
_cw_pack(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "gc-early",      no_argument,       NULL, 9 },
    { "lmdb-map-size", required_argument, NULL, 10 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  gc-early
        u3C.wag_h |= u3o_check_corrupt;
        break;
      }

      case 10: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "pack"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  //  this reads every live page of the image: read it ahead
  //
  u3C.wag_h |= u3o_read_ahead;

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  {
    c3_d bef_d = u3e_measure_open();
    c3_w gan_w = u3m_pack();

    _cw_measure_note(log_u, "pack", 0, bef_d, gan_w);
    u3a_print_memory(stderr, "urbit: pack: gained", gan_w);
  }

  u3m_save();
  u3_disk_exit(log_u);
  u3m_stop();
}

/* _cw_play_slog(): print during replay.
*/
static void
_cw_play_slog(u3_noun hod)
{
  //  XX always 80 columns
  //
  u3_pier_tank(0, 0, u3k(u3t(hod)));
  u3z(hod);
}

/* _cw_play_slog_text(): C text after a caption, kept off the loom.
*/
static void
_cw_play_slog_text(c3_h pri_h, u3_weak cap, const c3_c* str_c)
{
  //  XX always 80 columns
  //
  u3_pier_tank_text(0, 0, cap, str_c);
}

/* _cw_play_exit(): exit immediately.
*/
static void
_cw_play_exit(c3_i int_i)
{
  kill(getpid(), SIGINT);
}

/* _cw_play(): replay events, but better.
*/
static void
_cw_play(c3_i argc, c3_c* argv[])
{
  c3_i lid_i, ch_i;
  c3_h arg_h;
  c3_d eve_d = 0;
  c3_d sap_d = 0;
  u3_disk_load_e lod_e = u3_dlod_last;

  u3_Host.ops_u.gab = c3n;
  u3_Host.ops_u.gab_abort = c3n;

  static struct option lop_u[] = {
    { "gc",                no_argument,       NULL, 'g' },
    { "loom",              required_argument, NULL, c3__loom },
    { "no-demand",         no_argument,       NULL, 6 },
    { "auto-meld",         no_argument,       NULL, 7 },
    { "soft-mugs",         no_argument,       NULL, 8 },
    { "gc-abort",          no_argument,       NULL, 9 },
    { "full",              no_argument,       NULL, 'f' },
    { "replay-to",         required_argument, NULL, 'n' },
    { "snap-at",           required_argument, NULL, 's' },
    { "yolo",              no_argument,       NULL, 'y' },
    { "no-migrate",        no_argument,       NULL, 10 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "fgn:s:y", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 'g': { u3_Host.ops_u.gab = c3y; break; }

      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  auto-meld
        u3C.wag_h |= u3o_auto_meld;
      } break;

      case 8: {  //  soft-mugs
        u3C.wag_h |= u3o_soft_mugs;
      } break;

      case 9: { // gc-abort
        u3_Host.ops_u.gab_abort = c3y;
        u3_Host.ops_u.gab = c3y;
        break;
      }

      case 'f': {
        lod_e = u3_dlod_epoc;
      } break;

      case 'n': {
        if ( 1 != sscanf(optarg, "%" PRIu64 "", &eve_d) ) {
          fprintf(stderr, "mars: replay-to invalid: '%s'\r\n", optarg);
          exit(1);
        }
      } break;

      case 's': {
        if ( 1 != sscanf(optarg, "%" PRIu64 "", &sap_d) ) {
          fprintf(stderr, "mars: snap-at invalid: '%s'\r\n", optarg);
          exit(1);
        }
      } break;

      case 'y': {
        u3C.wag_h |= u3o_yolo;
      } break;

      case 10: {  //  no-migrate
        u3C.wag_h |= u3o_no_migrate;
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "play"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  /*  Set GC flag.
  */
  if ( _(u3_Host.ops_u.gab) ) {
    u3C.wag_h |= u3o_debug_ram;
  }
  if ( _(u3_Host.ops_u.gab_abort) ) {
    u3C.wag_h |= u3o_leak_crash;
  }

  u3C.wag_h |= u3o_hashless;

  //  Handle SIGTSTP as if it was SIGINT.
  //
  //    Configured here using signal() so as to be immediately available.
  //
#ifndef U3_OS_windows
  signal(SIGTSTP, _cw_play_exit);
#endif

  //  claim the loom and stale loom addresses before u3_disk_load() opens
  //  the 60GB lmdb map, which windows is free to place on top of them.
  //  windows only; see u3_disk_stake().
  //
  u3_disk_stake((size_t)1 << u3_Host.ops_u.lom_y);

  //  setup mars
  //
  {
    u3_mars mar_u = { .dir_c = u3_Host.dir_c };
    u3_mars_load(&mar_u, lod_e);

    u3C.slog_f = _cw_play_slog;
    u3C.slog_text_f = _cw_play_slog_text;

    u3_mars_play(&mar_u, eve_d, sap_d);

    u3_disk_exit(mar_u.log_u);
  }

  u3m_stop();
}

/* _cw_prep(): prepare for upgrade
*/
static void
_cw_prep(c3_i argc, c3_c* argv[])
{
  //  XX roll with old binary
  //     check that new epoch is empty, migrate snapshot in-place
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",      required_argument, NULL, c3__loom },
    { "no-demand", no_argument,       NULL, 6 },
    { "swap",      no_argument,       NULL, 7 },
    { "swap-to",   required_argument, NULL, 8 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "prep"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3_Host.pep_o = c3y;
  u3_Host.ops_u.tem = c3y;
}

/* _cw_chop(): truncate event log
*/
static void
_cw_chop(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "lmdb-map-size", required_argument, NULL, 9 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case 9: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "chop"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  u3_disk_chop(log_u, u3_Host.eve_d);

  u3_disk_exit(log_u);
  u3m_stop();
}

/* _cw_roll(): rollover to new epoch
 */
static void
_cw_roll(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",          required_argument, NULL, c3__loom },
    { "lmdb-map-size", required_argument, NULL, 6 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 6: {  //  lmdb-map-size
        if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
          exit(1);
        }
        break;
      }

      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "roll"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);

  u3_disk_roll(log_u, u3_Host.eve_d);

  u3_disk_exit(log_u);
  u3m_stop();
}

/* _cw_blob(): garbage-collect unreferenced blobs across epochs and loom.
*/
static void
_cw_blob(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_o dry_o   = c3n;
  c3_d grace_d = U3_BLOB_GC_GRACE;

  static struct option lop_u[] = {
    { "dry-run",       no_argument,       NULL, 1 },
    { "grace",         required_argument, NULL, 2 },
    { "loom",          required_argument, NULL, c3__loom },
    { "no-demand",     no_argument,       NULL, 6 },
    { "swap",          no_argument,       NULL, 7 },
    { "swap-to",       required_argument, NULL, 8 },
    { "lmdb-map-size", required_argument, NULL, 9 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 1: {
        dry_o = c3y;
        u3C.wag_h |= u3o_yolo | u3o_no_migrate;
      } break;

      case 2: {
        c3_c* end_c = 0;
        errno = 0;
        grace_d = (c3_d)strtoull(optarg, &end_c, 10);
        if ( (optarg[0] < '0') || (optarg[0] > '9') ||
             *end_c || (ERANGE == errno) )
        {
          fprintf(stderr, "blob: invalid --grace seconds: %s\r\n", optarg);
          exit(1);
        }
      } break;

      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
      } break;

      case 9: {  //  lmdb-map-size
        uintmax_t siz_d = 0;
        if ( (1 != sscanf(optarg, "%" SCNuMAX, &siz_d)) ||
             (siz_d > (uintmax_t)SIZE_MAX) )
        {
          exit(1);
        }
        u3_Host.ops_u.siz_i = (c3_z)siz_d;
      } break;

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "blob"
  //
  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }
    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  u3_disk_stake((size_t)1 << u3_Host.ops_u.lom_y);
  u3_disk* log_u = _cw_load_pier(u3_Host.dir_c);
  c3_i     gc_i  = u3_disk_blob_gc(log_u, dry_o, grace_d);

  u3_disk_exit(log_u);
  u3m_stop();
  if ( gc_i <= 0 ) {
    exit(1);
  }
}

/* _cw_vere(): download vere
*/
static void
_cw_vere(c3_i argc, c3_c* argv[])
{
  c3_c* pac_c = "live";
  c3_c* arc_c = 0;
  c3_c* ver_c = 0;
  c3_c* dir_c;

  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "arch",    required_argument, NULL, 'a' },
    { "pace",    required_argument, NULL, 'p' },
    { "version", required_argument, NULL, 'v' },
    { NULL, 0, NULL, 0 }
  };

  while ( -1 != (ch_i=getopt_long(argc, argv, "a:p:v:", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case 'a': {
        arc_c = strdup(optarg);
      } break;

      case 'p': {
        pac_c = strdup(optarg);
      } break;

      case 'v': {
        ver_c = strdup(optarg);
      } break;

      case '?': {
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "vere"/"fetch-vere"
  //

  if ( optind + 1 < argc ) {
    dir_c = argv[optind + 1];
    optind++;
  }
  else {
    fprintf(stderr, "invalid command, output directory required\r\n");
    exit(1);
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  if ( !arc_c ) {
#ifdef U3_OS_ARCH
    arc_c = U3_OS_ARCH;
#else
    fprintf(stderr, "unknown architecture, --arch required\r\n");
    exit(1);
#endif
  }

  //  Initialize OpenSSL for client and server
  //
  {
    SSL_library_init();
    SSL_load_error_strings();
  }

  //  initialize curl
  //
  if ( 0 != curl_global_init(CURL_GLOBAL_DEFAULT) ) {
    u3l_log("boot: curl initialization failed");
    exit(1);
  }

  _setup_cert_store();
  u3K.ssl_curl_f = _setup_ssl_curl;
  u3K.ssl_x509_f = _setup_ssl_x509;

  if ( !ver_c ) {
    switch ( u3_king_next(pac_c, &ver_c) ) {
      case -2: {
        fprintf(stderr, "vere: unable to check for next version\n");
        exit(1);
      } break;

      case -1: {
        fprintf(stderr, "you're already running it!\n");
        exit(0);
      } break;

      case 0: {
        fprintf(stderr, "vere: next (%%%s): %s\n", pac_c, ver_c);
      } break;

      default: u3_assert(0);
    }
  }


  {
    c3_c* bit_c;
#ifdef VERE64
    bit_c = "64";
#else
    bit_c = "32";
#endif

    if ( u3_king_vere(pac_c, ver_c, bit_c, arc_c, dir_c, 0) ) {
      u3l_log("vere: download failed");
      exit(1);
    }
  }

  u3l_log("vere: download succeeded");
}

/* _cw_vile(): generate/print keyfile
*/
static void
_cw_vile(c3_i argc, c3_c* argv[])
{
  c3_i ch_i, lid_i;
  c3_h arg_h;

  static struct option lop_u[] = {
    { "loom",      required_argument, NULL, c3__loom },
    { "no-demand", no_argument,       NULL, 6 },
    { "swap",      no_argument,       NULL, 7 },
    { "swap-to",   required_argument, NULL, 8 },
    { NULL, 0, NULL, 0 }
  };

  u3_Host.dir_c = _main_pier_run(argv[0]);

  while ( -1 != (ch_i=getopt_long(argc, argv, "", lop_u, &lid_i)) ) {
    switch ( ch_i ) {
      case c3__loom: {
        if (_main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y)) {
          exit(1);
        }
      } break;

      case 6: {  //  no-demand
        u3_Host.ops_u.map = c3n;
        u3C.wag_h |= u3o_no_demand;
      } break;

      case 7: {  //  swap
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
      } break;

      case 8: {  //  swap-to
        u3_Host.ops_u.eph = c3y;
        u3C.wag_h |= u3o_swap;
        u3C.eph_c = strdup(optarg);
        break;
      }

      case '?': {
        fprintf(stderr, "invalid argument\r\n");
        exit(1);
      } break;
    }
  }

  //  argv[optind] is always "vile"
  //

  if ( !u3_Host.dir_c ) {
    if ( optind + 1 < argc ) {
      u3_Host.dir_c = argv[optind + 1];
    }
    else {
      fprintf(stderr, "invalid command, pier required\r\n");
      exit(1);
    }

    optind++;
  }

  if ( optind + 1 != argc ) {
    fprintf(stderr, "invalid command\r\n");
    exit(1);
  }

  //  NB: readonly
  //
  //  XX load log and check if snapshot is stale?
  //
  c3_d  eve_d = u3m_boot(u3_Host.dir_c, (size_t)1 << u3_Host.ops_u.lom_y);
  u3_noun sam = u3nc(u3nc(u3_nul, u3_nul),
                     u3nc(c3n, u3nq(c3__once, 'j', c3__vile, u3_nul)));
  u3_noun res = u3v_soft_peek(0, sam);


  switch ( u3h(res) ) {
    default: u3_assert(0);

    case c3n: {
      fprintf(stderr, "vile: unable to retrieve key file\r\n");
      u3_pier_punt_goof("foo", u3k(u3t(res)));
    } break;
    case c3y: {
      u3_noun dat, vil, out;
      c3_c* out_c;

      if (  (u3_nul != u3h(u3t(res)))
         || (c3n == u3r_pq(u3t(u3t(res)), c3__omen, 0, &dat))
         || (c3n == u3r_p(dat, c3__atom, &vil))
         || (c3n == u3a_is_atom(vil)) )
      {
        fprintf(stderr, "vile: unable to extract key file\r\n");
        u3m_p("vil", res);
      }
      else {
        out = u3dc("scot", c3__uw, u3k(vil));
        out_c = u3r_string(out);
        puts(out_c);
        c3_free(out_c);
        u3z(out);
      }
    }
  }

  u3z(res);
}

/* _cw_boot(): initialize, await boot msg.
*/
static void
_cw_boot(c3_i argc, c3_c* argv[])
{
  c3_c* dir_c = 0;

  //  extract option map and load runtime config
  {
    c3_i ch_i, lid_i;

    static struct option lop_u[] = {
      { "sand-zone-size",        required_argument, NULL, 'a' },
      { "temporary-cache-size",  required_argument, NULL, 'c' },
      { "ephemeral-file",        required_argument, NULL, 'e' },
      { "loom",                  required_argument, NULL, 'l' },
      { "persistent-cache-size", required_argument, NULL, 'p' },
      { "runtime-config",        required_argument, NULL, 'r' },
      { "snap-dir",              required_argument, NULL, 's' },
      { "toss",                  required_argument, NULL, 't' },
      { "lmdb-map-size",         required_argument, NULL, 'z' },
      //
      { NULL, 0, NULL, 0 },
    };

    while ( -1 != (ch_i=getopt_long(argc, argv,
                   "a:c:e:l:p:r:s:t:z:",
                   lop_u, &lid_i) ))
    {
      switch ( ch_i ) {
        case 'a': {  //  sand-zone-size
          sscanf(optarg, "%" SCNc3_w, &u3C.san_w);
          break;
        }
        case 'c': {  //  temporary-cache-size
          sscanf(optarg, "%" SCNc3_w, &u3C.hap_w);
          break;
        }
        case 'e': {  //  ephemeral-file
          u3C.eph_c = (strcmp(optarg, "0") == 0 ? 0 : strdup(optarg));
          break;
        }
        case 'l': {  //  loom
          if ( _main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y) ) {
            exit(1);
          }
          break;
        }
        case 'p': {  //  persistent-cache-size
          sscanf(optarg, "%" SCNc3_w, &u3C.per_w);
          break;
        }
        case 'r': {  //  runtime-config
          sscanf(optarg, "%" SCNu32, &u3C.wag_h);
          break;
        }
        case 's': {  //  snap-dir
          dir_c = strdup(optarg);
          break;
        }
        case 't': {  //  toss
          if ( 1 != sscanf(optarg, "%" SCNc3_w, &u3C.tos_w) ) {
            fprintf(stderr, "boot: toss: invalid number '%s'\r\n", optarg);
          }
          break;
        }
        case 'z': {  //  lmdb-map-size
          if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
            fprintf(stderr, "boot: invalid lmdb-map-size: %s\r\n", optarg);
            exit(1);
          }
          break;
        }
        //  unknown opt
        //
        case '?': default: {
          fprintf(stderr, "boot: unknown option: -%c %s\r\n", ch_i, optarg);
          exit(1);
          break;
        }
      }
    }
  }
  uv_loop_t* lup_u = u3_Host.lup_u = uv_default_loop();

  //  XX use _cw_intr_win(han_c);

  _cw_init_io(lup_u);

  //  claim the loom and stale loom addresses before u3_disk_load() opens
  //  the 60GB lmdb map, which windows is free to place on top of them.
  //  windows only; see u3_disk_stake().
  //
  u3_disk_stake((size_t)1 << u3_Host.ops_u.lom_y);

  //  make pier, configure i/o
  //
  u3_mars mar_u = { .dir_c = dir_c };
  {
    u3_mars_make(&mar_u);

    //  set up logging
    //
    u3C.stderr_log_f = _cw_io_send_stdr;
    u3C.slog_f = _cw_io_send_slog;

    //  set up stdio read/write callbacks
    //
    inn_u.ptr_v = &mar_u;
    inn_u.pok_f = (u3_moor_poke)u3_mars_boot;
    inn_u.bal_f = _cw_io_fail;
    out_u.ptr_v = &mar_u;
    out_u.bal_f = _cw_io_fail;
  }

  //  XX setup signals, ctrl-c and ctrl-z are busted

  //  start reading
  //
  u3_newt_read(&inn_u);
  // does not return because _mars_flush does not return
  //
  uv_run(lup_u, UV_RUN_DEFAULT);
}

/* _cw_work(): resume and run; replay and start event processing
*/
static void
_cw_work(c3_i argc, c3_c* argv[])
{
  uv_loop_t* lup_u = u3_Host.lup_u = uv_default_loop();
  c3_c*      dir_c = 0;
  c3_d       eve_d = 0;

  _cw_init_io(lup_u);

  //  extract option map and load runtime config
  {
    c3_i ch_i, lid_i;

    static struct option lop_u[] = {
      { "sand-zone-size",        required_argument, NULL, 'a' },
      { "temporary-cache-size",  required_argument, NULL, 'c' },
      { "ephemeral-file",        required_argument, NULL, 'e' },
      { "loom",                  required_argument, NULL, 'l' },
      { "snap-work",             required_argument, NULL, 'n' },
      { "snap-dirty",            required_argument, NULL, 'd' },
      { "snap-tasks",            required_argument, NULL, 'i' },
      { "persistent-cache-size", required_argument, NULL, 'p' },
      { "runtime-config",        required_argument, NULL, 'r' },
      { "snap-dir",              required_argument, NULL, 's' },
      { "toss",                  required_argument, NULL, 't' },
      { "play-until",            required_argument, NULL, 'u' },
      { "win-intr-handle",       required_argument, NULL, 'w' },
      { "lmdb-map-size",         required_argument, NULL, 'z' },
      //
      { NULL, 0, NULL, 0 },
    };

    while ( -1 != (ch_i=getopt_long(argc, argv,
                   "a:c:d:e:i:l:n:p:r:s:t:u:w:z:",
                   lop_u, &lid_i) ))
    {
      switch ( ch_i ) {
        case 'a': {  //  sand-zone-size
          sscanf(optarg, "%" SCNc3_w, &u3C.san_w);
          break;
        }
        case 'i': {  //  snap-tasks
          sscanf(optarg, "%" SCNu32, &u3_Host.ops_u.sat_h);
          break;
        }
        case 'd': {  //  snap-dirty
          sscanf(optarg, "%" SCNu32, &u3_Host.ops_u.sad_h);
          break;
        }
        case 'c': {  //  temporary-cache-size
          sscanf(optarg, "%" SCNc3_w, &u3C.hap_w);
          break;
        }
        case 'e': {  //  ephemeral-file
          u3C.eph_c = (strcmp(optarg, "0") == 0 ? 0 : strdup(optarg));
          break;
        }
        case 'l': {  //  loom
          if ( _main_read_loom("loom", optarg, &u3_Host.ops_u.lom_y) ) {
            exit(1);
          }
          break;
        }
        case 'n': {  //  snap-work
          sscanf(optarg, "%" SCNu32, &u3_Host.ops_u.sap_h);
          break;
        }
        case 'p': {  //  persistent-cache-size
          sscanf(optarg, "%" SCNc3_w, &u3C.per_w);
          break;
        }
        case 'r': {  //  runtime-config
          sscanf(optarg, "%" SCNu32, &u3C.wag_h);
          break;
        }
        case 's': {  //  snap-dir
          dir_c = strdup(optarg);
          break;
        }
        case 't': {  //  toss
          if ( 1 != sscanf(optarg, "%" SCNc3_w, &u3C.tos_w) ) {
            fprintf(stderr, "mars: toss: invalid number '%s'\r\n", optarg);
          }
          break;
        }
        case 'u': {  //  play-until
          if ( 1 != sscanf(optarg, "%" SCNu64, &eve_d) ) {
            fprintf(stderr, "mars: -n (--replay-to) invalid number '%s'\r\n", optarg);
          }
          break;
        }
        case 'w': {  //  win-intr-handle
#ifdef U3_OS_windows
          _cw_intr_win(optarg);
#else
          fprintf(stderr, "boot: -%c is for windows only\r\n", ch_i);
          exit(1);
#endif
          break;
        }
        case 'z': {  //  lmdb-map-size
          if ( 1 != sscanf(optarg, "%" SCNuMAX, &u3_Host.ops_u.siz_i) ) {
            fprintf(stderr, "boot: invalid lmdb-map-size: %s\r\n", optarg);
            exit(1);
          }
          break;
        }
        //  unknown opt
        //
        case '?': default: {
          fprintf(stderr, "boot: unknown option: -%c %s\r\n", ch_i, optarg);
          exit(1);
          break;
        }
      }
    }
  }
  
  //  claim the loom and stale loom addresses before u3_disk_load() opens
  //  the 60GB lmdb map, which windows is free to place on top of them.
  //  windows only; see u3_disk_stake().
  //
  u3_disk_stake((size_t)1 << u3_Host.ops_u.lom_y);

  //  setup mars
  //
  u3_mars mar_u = { .dir_c = dir_c, .inn_u = &inn_u, .out_u = &out_u };
  {
    u3_mars_load(&mar_u, u3_dlod_last);

    //  set up logging
    //
    u3C.stderr_log_f = _cw_io_send_stdr;
    u3C.slog_f = _cw_io_send_slog;

    //  replay if necessary
    //
    if ( !(u3C.wag_h & u3o_dryrun) ) {
      u3_mars_play(&mar_u, eve_d, 0); // XX sap_d from args?
    }
    u3_mars_work(&mar_u);

    //  set up stdio read/write callbacks
    //
    inn_u.ptr_v = &mar_u;
    inn_u.pok_f = (u3_moor_poke)u3_mars_kick;
    inn_u.bal_f = _cw_io_fail; // XX cleanup
    out_u.ptr_v = &mar_u;
    out_u.bal_f = _cw_io_fail; // XX cleanup
  }

  //  start reading
  //
  u3_newt_read(&inn_u);
  // does not return becase _mars_flush does not return
  uv_run(lup_u, UV_RUN_DEFAULT);
}


/* _cw_utils(): "worker" utilities and mars-process entrypoints.
*/
static c3_i
_cw_utils(c3_i argc, c3_c* argv[])
{
  //  utility commands and positional arguments, by analogy
  //
  //    $@  ~                                             ::  usage
  //    $%  [%cram dir=@t]                                ::  jam state
  //        [%dock dir=@t]                                ::  copy binary
  //        [?(%grab %mass) dir=@t]                       ::  gc
  //        [%info dir=@t]                                ::  print
  //        [%meld dir=@t]                                ::  deduplicate
  //        [?(%next %upgrade) dir=@t]                    ::  upgrade
  //        [%pack dir=@t]                                ::  defragment
  //        [%play dir=@t]                                ::  recompute
  //        [%prep dir=@t]                                ::  prep upgrade
  //        [%queu dir=@t eve=@ud]                        ::  cue state
  //        [?(%vere %fetch-vere) dir=@t]                 ::  download vere
  //        [%vile dir=@t]                                ::  extract keys
  //    ::                                                ::    ipc:
  //    XX  update with missing subcommand arguments
  //        [%boot dir=@t key=@t wag=@t hap=@ud]          ::  boot
  //        [%work dir=@t key=@t wag=@t hap=@ud eve=@ud]  ::  run
  //    ==                                                ::
  //
  //    NB: don't print to anything other than stderr;
  //    other streams may be used for ipc.
  //
  c3_m mot_m = 0;

  if ( 2 <= argc ) {
    if ( 4 == strlen(argv[1]) ) {
      c3_c* s = argv[1];
      mot_m = c3_s4(s[0], s[1], s[2], s[3]);
    }
    else if ( 0 == strcmp(argv[1], "upgrade") ) {
      mot_m = c3__next;
    }
    else if ( 0 == strcmp(argv[1], "fetch-vere") ) {
      mot_m = c3__vere;
    }
  }

  switch ( mot_m ) {
    case c3__blob: _cw_blob(argc, argv); return 1;
    case c3__cram: _cw_cram(argc, argv); return 1;
    case c3__dock: _cw_dock(argc, argv); return 1;
    case c3__eval: _cw_eval(argc, argv); return 1;

    case c3__mass:
    case c3__grab: _cw_grab(argc, argv); return 1;

    case c3__info: _cw_info(argc, argv); return 1;
    case c3__meld: _cw_meld(argc, argv); return 1;
    case c3__melt: _cw_melt(argc, argv); return 1;
    case c3__next: _cw_next(argc, argv); return 2; // continue on
    case c3__pack: _cw_pack(argc, argv); return 1;
    case c3__play: _cw_play(argc, argv); return 1;
    case c3__prep: _cw_prep(argc, argv); return 2; // continue on
    case c3__queu: _cw_queu(argc, argv); return 1;
    case c3__chop: _cw_chop(argc, argv); return 1;
    case c3__roll: _cw_roll(argc, argv); return 1;
    case c3__vere: _cw_vere(argc, argv); return 1;
    case c3__vile: _cw_vile(argc, argv); return 1;
    case c3__work: _cw_work(argc, argv); return 1;
    case c3__boot: _cw_boot(argc, argv); return 1;
  }

  return 0;
}

c3_i
main(c3_i   argc,
     c3_c** argv)
{
  if ( argc <= 0 ) {
    fprintf(stderr, "nice try, fbi\r\n");
    exit(1);
  }

  _main_init();

#if defined(U3_OS_osx)
  darwin_register_mach_exception_handler();
#endif

  c3_c* bin_c = strdup(argv[0]);

  //  parse for subcommands
  //
  switch ( _cw_utils(argc, argv) ) {
    default: u3_assert(0);

    //  no matching subcommand, parse arguments
    //
    case 0: {
      if ( c3n == _main_getopt(argc, argv) ) {
        u3_ve_usage(argc, argv);
        return 1;
      }
    } break;

    //  ran subcommand
    case 1: {
      return 0;
    }

    //  found subcommand, continue
    //
    case 2: break;
  }

  _main_self_path();

  if ( !u3_Host.wrk_c ) {
    u3_Host.wrk_c = bin_c;
  }
  else {
    c3_free(bin_c);
  }

  if ( c3y == u3_Host.ops_u.dem ) {
    //  In daemon mode, run the urbit as a background process, but don't
    //  exit from the parent process until the ship is finished booting.
    //
    u3_daemon_init();
  }

  if ( c3y == u3_Host.ops_u.rep ) {
    report();
    return 0;
  }

  if ( c3y == u3_Host.ops_u.tex ) {
    u3_Host.bot_f = _stop_on_boot_completed_cb;
  }

#if 0
  if ( 0 == getuid() ) {
    chroot(u3_Host.dir_c);
    u3_Host.dir_c = "/";
  }
#endif

  //  Block profiling signal, which should be delivered to exactly one thread.
  //
  //    XX review, may be unnecessary due to similar in u3m_init()
  //
#ifndef U3_OS_windows
#if defined(U3_OS_PROF)
  if ( _(u3_Host.ops_u.pro) ) {
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGPROF);
    if ( 0 != pthread_sigmask(SIG_BLOCK, &set, NULL) ) {
      u3l_log("boot: thread mask SIGPROF: %s", strerror(errno));
      exit(1);
    }
  }
#endif
#endif
  //  Handle SIGTSTP as if it was SIGTERM.
  //
  //    Configured here using signal() so as to be immediately available.
  //
#ifndef U3_OS_windows
  signal(SIGTSTP, _stop_exit);
#endif

  printf("~\n");
  //  printf("welcome.\n");
  printf("urbit %s (%zu-bit)\n", URBIT_VERSION, 8 * sizeof(c3_w));
  printf("boot: home is %s\n", u3_Host.dir_c);
  // printf("vere: hostname is %s\n", u3_Host.ops_u.nam_c);

  if ( c3y == u3_Host.ops_u.dem ) {
    printf("boot: running as daemon\n");
  }

  //  Instantiate process globals.
  {
    /*  Boot the image and checkpoint.  Set flags.
    */
    {
      /*  Set pier directory.
      */
      u3C.dir_c = u3_Host.dir_c;

      /*  Logging that doesn't interfere with console output.
      */
      u3C.stderr_log_f = u3_term_io_log;

      /*  Set GC flag.
      */
      if ( _(u3_Host.ops_u.gab) ) {
        u3C.wag_h |= u3o_debug_ram;
      }
      if ( _(u3_Host.ops_u.gab_abort) ) {
        u3C.wag_h |= u3o_leak_crash;
      }

      /*  Set no-demand flag.
      */
      if ( !_(u3_Host.ops_u.map) ) {
        u3C.wag_h |= u3o_no_demand;
      }

      /*  Set profile flag.
      */
      if ( _(u3_Host.ops_u.pro) ) {
        u3C.wag_h |= u3o_debug_cpu;
      }

      /*  Set verbose flag.
      */
      if ( _(u3_Host.ops_u.veb) ) {
        u3C.wag_h |= u3o_verbose;
      }

      /*  Set quiet flag.
      */
      if ( _(u3_Host.ops_u.qui) ) {
        u3C.wag_h |= u3o_quiet;
      }

      /*  Set dry-run flag.
      **
      **    XX also exit immediately?
      */
      if ( _(u3_Host.ops_u.dry) ) {
        u3C.wag_h |= u3o_dryrun;
      }

      /*  Set hashboard flag
      */
      if ( _(u3_Host.ops_u.has) ) {
        u3C.wag_h |= u3o_hashless;
      }

      /*  Set tracing flag
      */
      if ( _(u3_Host.ops_u.tra) ) {
        u3C.wag_h |= u3o_trace;
      }

      /*  Set swap flag
      */
      if ( _(u3_Host.ops_u.eph) ) {
        u3C.wag_h |= u3o_swap;
      }

      /*  Set toss flog
      */
      if ( _(u3_Host.ops_u.tos) ) {
        u3C.wag_h |= u3o_toss;

        //  the toss after each event keeps [tos_w] words at each end of
        //  the home road's free memory. an event's road puts its sand
        //  zone at one end: if the zone is larger, its pages are
        //  discarded after every event, and fault back in on the next
        //
        //    no zone when debugging memory (see u3a_sand_open())
        //
        if ( !(u3C.wag_h & u3o_debug_ram) ) {
          c3_d san_d = (c3_d)u3C.san_w << (20 - u3a_word_bytes_shift);

          if ( san_d > u3C.tos_w ) {
            fprintf(stderr, "boot: --toss %" PRIc3_w " is less than the sand "
                            "zone (%" PRIc3_w " MB, %" PRIu64 " words): "
                            "each event will fault the zone back in\r\n",
                            u3C.tos_w, u3C.san_w, san_d);
          }
        }
      }

      /*  Set yolo flog
      */
      if ( _(u3_Host.ops_u.yol) ) {
        u3C.wag_h |= u3o_yolo;
      }
    }

#ifdef U3_OS_windows
    //  Initialize event used to transmit Ctrl-C to worker process
    //
    {
      SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
      if ( NULL == (u3_Host.cev_u = CreateEvent(&sa, FALSE, FALSE, NULL)) ) {
        u3l_log("boot: failed to create Ctrl-C event: %lu", GetLastError());
        exit(1);
      }
    }
#endif

    //  starting u3m configures OpenSSL memory functions, so we must do it
    //  before any OpenSSL allocations
    //
    u3_disk_stake((size_t)1 << u3_Host.ops_u.lut_y);
    u3m_boot_lite((size_t)1 << u3_Host.ops_u.lut_y);

    //  Initialize OpenSSL for client and server
    //
    {
      SSL_library_init();
      SSL_load_error_strings();
    }

    //  initialize curl
    //
    if ( 0 != curl_global_init(CURL_GLOBAL_DEFAULT) ) {
      u3l_log("boot: curl initialization failed");
      exit(1);
    }

    _setup_cert_store();
    u3K.ssl_curl_f = _setup_ssl_curl;
    u3K.ssl_x509_f = _setup_ssl_x509;

    u3_king_commence();

    //  uninitialize curl
    //
    curl_global_cleanup();

    //  uninitialize OpenSSL
    //
    //    see https://wiki.openssl.org/index.php/Library_Initialization
    //
    {
      ENGINE_cleanup();
      CONF_modules_unload(1);
      EVP_cleanup();
      CRYPTO_cleanup_all_ex_data();
      SSL_COMP_free_compression_methods();
      ERR_free_strings();
    }
  }

  return 0;
}
