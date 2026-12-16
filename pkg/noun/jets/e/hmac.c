/// @file

#include "jets/k.h"
#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"


  /* _hmac_pad(): [boq_w] bytes of [byt_y], as (fil 3 boq byt) does.
  */
  static u3_atom
  _hmac_pad(c3_w boq_w, c3_y byt_y)
  {
    u3i_slab sab_u;

    u3i_slab_bare(&sab_u, 3, boq_w);
    memset(sab_u.buf_y, byt_y, boq_w);
    return u3i_slab_mint(&sab_u);
  }

  u3_noun
  u3qe_hmac(u3_noun haj,
            u3_atom boq,
            u3_atom out,
            u3_atom wik,
            u3_atom key,
            u3_atom wid,
            u3_atom dat)
  {
    u3_assert(_(u3a_is_cat(boq)) && _(u3a_is_cat(out)) &&
              _(u3a_is_cat(wik)) && _(u3a_is_cat(wid)));

    // prep the hashing gate
    u3j_site sit_u;
    u3j_gate_prep(&sit_u, u3k(haj));

    // ensure key and message fit signaled lengths
    key = u3qc_end(3, wik, key);
    dat = u3qc_end(3, wid, dat);

    // keys longer than block size are shortened by hashing
    if (wik > boq) {
      key = u3j_gate_slam(&sit_u, u3nc(wik, key));
      wik = out;
    }

    // keys shorter than block size are right-padded
    if (wik < boq) {
      key = u3kc_lsh(3, (boq - wik), key);
    }

    // pad key, inner and outer
    u3_atom innkey = u3kc_mix(u3k(key), _hmac_pad(boq, 0x36));
    u3_atom outkey = u3kc_mix(    key , _hmac_pad(boq, 0x5c));

    // append inner padding to message, then hash
    u3_atom innmsg = u3ka_add(u3kc_lsh(3, wid, innkey), dat);
    u3_atom innhaj = u3j_gate_slam(&sit_u, u3nc(u3i_word(wid + boq), innmsg));

    // prepend outer padding to result, hash again
    u3_atom outmsg = u3ka_add(u3kc_lsh(3, out, outkey), innhaj);
    u3_atom outhaj = u3j_gate_slam(&sit_u, u3nc(u3i_word(out + boq), outmsg));

    u3j_gate_lose(&sit_u);
    return outhaj;
  }

  u3_noun
  u3we_hmac(u3_noun cor)
  {
    u3_noun haj, boq, out, wik, key, wid, dat;

    // sample is [[haj boq out] [wik key] [wid dat]]
    haj = u3h(u3h(u3h(u3t(cor))));
    boq = u3h(u3t(u3h(u3h(u3t(cor)))));
    out = u3t(u3t(u3h(u3h(u3t(cor)))));
    wik = u3h(u3h(u3t(u3h(u3t(cor)))));
    key = u3t(u3h(u3t(u3h(u3t(cor)))));
    wid = u3h(u3t(u3t(u3h(u3t(cor)))));
    dat = u3t(u3t(u3t(u3h(u3t(cor)))));

    if ( (c3n == u3ud(boq)) ||
         (c3n == u3ud(out)) ||
         (c3n == u3ud(wik)) ||
         (c3n == u3ud(key)) ||
         (c3n == u3ud(wid)) ||
         (c3n == u3ud(dat)) )
    {
      return u3m_bail(c3__exit);
    }
    //  the formula takes sizes of any atom, but none past a direct
    //  atom is feasible: it fails for want of memory, or hashes for as
    //  long as its gate takes
    //
    else if ( (c3n == u3a_is_cat(boq)) ||
              (c3n == u3a_is_cat(out)) ||
              (c3n == u3a_is_cat(wik)) ||
              (c3n == u3a_is_cat(wid)) )
    {
      return u3m_bail(c3__fail);
    }
    else {
      return u3qe_hmac(haj, boq, out, wik, key, wid, dat);
    }
  }
