/* u-lectern --access-export file.ulog: a saved session on the terminal, for whoever audits it. */
#pragma once

/* Asks for the passphrase, prints an entry a line (JSON) and whether the file is whole (to stderr). The exit
 * status: 0 whole and unchanged, 1 changed, cut or never closed, 2 not read. */
int access_export(const char *path);
