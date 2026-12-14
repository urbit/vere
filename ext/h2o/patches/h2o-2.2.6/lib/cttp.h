#pragma once
#include "h2o/http1client.h"

int h2o_cttp_open(h2o_socket_t *sock);

/* Only at end of body, after consuming all bytes. Returns NULL if the
 * connection cannot be reused. A socket must stay on its original loop. */
h2o_socket_t *h2o_cttp_take(h2o_http1client_t *client);
void h2o_cttp_resume(h2o_http1client_t **client, void *data, h2o_http1client_ctx_t *ctx,
                     h2o_socket_t *sock, h2o_http1client_connect_cb cb);
