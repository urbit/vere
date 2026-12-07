/// @file

#ifndef U3_URTH_H
#define U3_URTH_H

#include "c3/c3.h"

    /**  Functions.
    **/
      /* u3u_meld(): globally deduplicate memory, returns u3a_open delta.
      */
        c3_w
        u3u_meld(void) __attribute__ ((deprecated));

      /* u3u_melt(): globally deduplicate memory and pack in-place.
      */
        c3_w
        u3u_melt(void) __attribute__ ((deprecated));

      /* u3u_cram(): globably deduplicate memory, and write a rock to disk.
      */
        c3_o
        u3u_cram(c3_c* dir_c, c3_d eve_d);
      /* u3u_uncram(): restore persistent state from a rock.
      */
        c3_o
        u3u_uncram(c3_c* dir_c, c3_d eve_d);

      /* u3u_open_read(): open the file at [pat_c] for reading, and measure it.
      **
      **    produces the descriptor, or -1.
      */
        c3_i
        u3u_open_read(c3_c* cap_c, c3_c* pat_c, c3_d* out_d);

#endif /* ifndef U3_URTH_H */
