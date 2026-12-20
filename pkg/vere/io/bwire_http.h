/// @file

#ifndef U3_BWIRE_HTTP_H
#define U3_BWIRE_HTTP_H

#include "vere.h"
#include "h2o.h"

#define U3_BWIRE_HTTP_MAX_BODY 8192u

/* u3_bwire_http_is_post_path(): yes iff [nor_u] is a blob-wire JSON POST route.
*/
c3_o
u3_bwire_http_is_post_path(h2o_iovec_t nor_u);

/* u3_bwire_http_accept(): handle owner-auth blob-wire routes under /~_~/blob/.
**   returns c3y if the request was handled, c3n to fall through.
*/
c3_o
u3_bwire_http_accept(u3_pier* pir_u, h2o_req_t* rec_u);

#endif /* U3_BWIRE_HTTP_H */
