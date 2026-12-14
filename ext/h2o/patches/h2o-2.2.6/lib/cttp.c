/* A same-loop HTTP/1 handoff for Vere. Keep knowledge of the pinned
 * client's private state here, beside the library, not in the driver.
 * Reuse its parser's persistence decision and its normal write machinery.
 */
#include "common/http1client.c"
#include "cttp.h"

h2o_socket_t *h2o_cttp_take(h2o_http1client_t *client)
{
    struct st_h2o_http1client_private_t *c = (void *)client;
    if (!c->_can_keepalive || client->sock == NULL || !h2o_cttp_open(client->sock) ||
        client->sock->input->size != 0 || h2o_socket_is_writing(client->sock))
        return NULL;
    return h2o_http1client_steal_socket(client);
}

void h2o_cttp_resume(h2o_http1client_t **client, void *data, h2o_http1client_ctx_t *ctx,
                     h2o_socket_t *sock, h2o_http1client_connect_cb cb)
{
    assert(sock->ssl != NULL && h2o_socket_get_loop(sock) == ctx->loop);
    struct st_h2o_http1client_private_t *c = create_client(client, data, ctx, h2o_iovec_init(NULL, 0), cb);
    c->super.sock = sock;
    sock->data = c;
    on_connection_ready(c);
}
