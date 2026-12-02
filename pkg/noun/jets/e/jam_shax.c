/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"

//  NB: the one-shot SHA256() has no state to hand a stream to, and an
//  EVP context lives on the heap, where an unwinding bail would leak it
//
#define OPENSSL_SUPPRESS_DEPRECATED
#include <openssl/sha.h>

/* _cqe_jam_shax_put(): the next bytes of the jam, into the hash.
*/
static void
_cqe_jam_shax_put(void* ptr_v, const c3_y* byt_y, c3_d len_d)
{
  SHA256_Update((SHA256_CTX*)ptr_v, byt_y, (size_t)len_d);
}

/* u3qe_jam_shax(): (shax (jam a)), without the jam.
**
**   the jam is written straight into the hash. a jam ends in a set
**   bit, so its bytes are exactly the bytes +shax would take from the
**   atom. the hash state lives on our stack: a bail or a signal that
**   unwinds us has nothing of ours to free.
*/
u3_noun
u3qe_jam_shax(u3_noun a)
{
  SHA256_CTX ctx_u;
  c3_y       out_y[32];

  SHA256_Init(&ctx_u);
  u3s_jam_sink(a, _cqe_jam_shax_put, &ctx_u);
  SHA256_Final(out_y, &ctx_u);

  return u3i_bytes(32, out_y);
}

u3_noun
u3we_jam_shax(u3_noun cor)
{
  u3_noun a;

  if ( u3_none == (a = u3r_at(u3x_sam, cor)) ) {
    return u3m_bail(c3__exit);
  }
  else {
    return u3qe_jam_shax(a);
  }
}
