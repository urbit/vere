/* The pinned OpenSSL binding can consume a TLS close notification in
 * the same read as the end of an HTTP body, with no separate EOF yet. */
#include "common/socket.c"
#include "cttp.h"

int h2o_cttp_open(h2o_socket_t *sock)
{
    return sock->ssl != NULL && sock->ssl->ossl != NULL &&
           SSL_get_shutdown(sock->ssl->ossl) == 0 &&
           sock->ssl->input.encrypted->size == 0 &&
           SSL_pending(sock->ssl->ossl) == 0;
}
