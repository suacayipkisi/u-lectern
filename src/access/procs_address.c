/* procs.h's procs_address, for both systems. */
#include "access/procs.h"

#include <gio/gio.h>
#include <string.h>

char *procs_address(const guint8 *bytes, gboolean v6, guint port)
{
  static const guint8 mapped[12] = { [10] = 0xff, [11] = 0xff }; /* IPv4 in IPv6 */
  char *text = NULL;

  if (v6 && memcmp(bytes, mapped, sizeof mapped) == 0) {
    bytes += sizeof mapped;
    v6 = FALSE;
  }
  GInetAddress *address = g_inet_address_new_from_bytes(bytes, v6 ? G_SOCKET_FAMILY_IPV6 : G_SOCKET_FAMILY_IPV4);
  if (!g_inet_address_get_is_loopback(address) && !g_inet_address_get_is_any(address)) {
    char *ip = g_inet_address_to_string(address);
    text = g_strdup_printf(v6 ? "[%s]:%u" : "%s:%u", ip, port);
    g_free(ip);
  }
  g_object_unref(address);
  return text;
}
