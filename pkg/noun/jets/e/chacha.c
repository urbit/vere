/// @file

#include "jets/q.h"
#include "jets/w.h"

#include "noun.h"
#include "urcrypt.h"

  static u3_atom
  _cqe_chacha_crypt(u3_atom rounds, u3_atom key, u3_atom nonce, u3_atom counter, u3_atom wid, u3_atom dat)
  {
    c3_w rounds_w, wid_w;
    c3_d wid_d;

    //  a message long enough to be a far atom (see far.h) is ciphered
    //  a piece at a time, as its bytes are read and written: a piece
    //  is whole blocks, and the block counter goes on from piece to
    //  piece
    //
    if (  u3r_word_fit(&rounds_w, rounds)
       && !(rounds_w & 1)
       && (c3y == u3r_safe_chub(wid, &wid_d))
       && _(u3a_far_fits(wid_d)) )
    {
      c3_d      counter_d = u3r_chub(0, counter);
      c3_y      key_y[32], nonce_y[8];
      c3_y      buf_y[1 << 16];
      c3_d      off_d = 0;
      u3a_far*  far_u = u3r_is_far(dat)
                      ? u3a_far_of((u3a_atom*)u3a_to_ptr(dat))
                      : 0;
      u3f_pour* por_u = u3f_pour_open();

      if ( !por_u ) {
        return u3m_bail(c3__meme);
      }

      u3r_bytes(0, 32, key_y, key);
      u3r_bytes(0, 8, nonce_y, nonce);

      while ( off_d < wid_d ) {
        c3_d now_d = c3_min(wid_d - off_d, (c3_d)sizeof(buf_y));

        if ( far_u ) {
          if ( c3n == u3f_read(far_u->spa_u, (c3_w)far_u->num_d,
                               off_d, now_d, buf_y) )
          {
            u3f_pour_drop(por_u);
            return u3m_bail(c3__fail);
          }
        }
        else {
          u3r_bytes((c3_w)off_d, (c3_w)now_d, buf_y, dat);
        }

        urcrypt_chacha_crypt(rounds_w, key_y, nonce_y,
                             counter_d + (off_d >> 6), now_d, buf_y);

        if ( c3n == u3f_pour_add(por_u, buf_y, now_d) ) {
          u3f_pour_drop(por_u);
          return u3m_bail(c3__meme);
        }
        off_d += now_d;
      }

      return u3i_cell(u3k(wid), u3i_pour(por_u));
    }

    if ( !u3r_word_fit(&rounds_w, rounds) || !u3r_word_fit(&wid_w, wid) ) {
      return u3m_bail(c3__fail);
    }
    //  the formula takes two rounds at a time, and exits past zero,
    //  once a block: an empty message has none
    //
    else if ( (rounds_w & 1) && wid_w ) {
      return u3m_bail(c3__exit);
    }
    else {
      //  the formula's state holds the low 64 bits of the counter
      //
      c3_d counter_d = u3r_chub(0, counter);
      c3_y key_y[32], nonce_y[8];
      u3r_bytes(0, 32, key_y, key);
      u3r_bytes(0, 8, nonce_y, nonce);
      c3_y *dat_y = u3r_bytes_alloc(0, wid_w, dat);
      urcrypt_chacha_crypt(rounds_w, key_y, nonce_y, counter_d, wid_w, dat_y);
      u3_noun cry = u3i_bytes(wid_w, dat_y);
      u3a_free(dat_y);
      return u3i_cell(u3k(wid), cry);
    }
  }

  u3_noun
  u3we_chacha_crypt(u3_noun cor)
  {
    u3_noun sam = u3x_at(u3x_sam, cor);
    u3_noun rounds, key, nonce, counter, msg;
    u3_noun wid, dat;

    if ( c3n == u3r_quil(sam, &rounds, &key, &nonce, &counter, &msg)
         || c3n == u3ud(rounds)
         || c3n == u3ud(key)
         || c3n == u3ud(nonce)
         || c3n == u3ud(counter)
         || c3n == u3r_cell(msg, &wid, &dat)
         || c3n == u3ud(wid)
         || c3n == u3ud(dat) )
    {
      return u3m_bail(c3__fail);
    } else {
      return u3l_punt("chacha_crypt", _cqe_chacha_crypt(rounds, key, nonce, counter, wid, dat));
    }
  }


  static u3_noun
  _cqe_chacha_xchacha(u3_atom rounds, u3_atom key, u3_atom nonce)
  {
    c3_w rounds_w;
    if ( !u3r_word_fit(&rounds_w, rounds) ) {
      return u3m_bail(c3__fail);
    }
    //  the formula takes two rounds at a time, and exits past zero
    //
    else if ( rounds_w & 1 ) {
      return u3m_bail(c3__exit);
    }
    //  the formula's nonce is all of the nonce past 16 bytes, where
    //  urcrypt's is 8: punt on more
    //
    else if ( u3r_met(3, nonce) > 24 ) {
      return u3_none;
    }
    c3_y key_y[32], nonce_y[64], xkey_y[32], xnonce_y[8];
    u3r_bytes(0, 32, key_y, key);
    u3r_bytes(0, 24, nonce_y, nonce);
    urcrypt_chacha_xchacha(rounds_w, key_y, nonce_y, xkey_y, xnonce_y);
    return u3i_cell(u3i_bytes(32, xkey_y), u3i_bytes(8, xnonce_y));
  }

  u3_noun
  u3we_chacha_xchacha(u3_noun cor)
  {
    u3_noun sam = u3x_at(u3x_sam, cor);
    u3_noun rounds, key, nonce;
    if ( c3n == u3r_trel(sam, &rounds, &key, &nonce) ||
         c3n == u3ud(rounds) ||
         c3n == u3ud(key) ||
         c3n == u3ud(nonce) )
    {
      return u3m_bail(c3__exit);
    } else {
      return u3l_punt("chacha_xchacha", _cqe_chacha_xchacha(rounds, key, nonce));
    }
  }
