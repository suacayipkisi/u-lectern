/* See rules.h. */
#include "access/rules.h"

#include <string.h>

/* Folders and files under the home folder that hold secrets. */
static const char *const secret_home[] = {
  ".ssh",
  ".gnupg",
  ".aws",
  ".azure",
  ".kube",
  ".config/gcloud",
  ".config/gh",
  ".docker/config.json",
  ".netrc",
  ".pgpass",
  ".my.cnf",
  ".git-credentials",
  ".password-store",
  ".local/share/keyrings",
  ".local/share/kwalletd",
  ".mozilla",
  ".config/mozilla",
  ".config/google-chrome",
  ".config/chromium",
  ".config/BraveSoftware",
  ".config/microsoft-edge",
  ".thunderbird",
  ".config/u-lectern",
  ".local/share/u-lectern",
  ".claude/.credentials.json",
  ".gemini/oauth_creds.json",
  ".config/antigravity",
  ".codex/auth.json",
  ".npmrc",
  ".pypirc",
  ".cargo/credentials.toml",
  ".bash_history",
  ".zsh_history",
};

static const char *const secret_system[] = { "/etc/shadow", "/etc/gshadow", "/etc/sudoers", "/root",
                                             "/var/lib/u-lectern" };

/* Names that hold secrets wherever they are. */
static const char *const secret_names[] = {
  ".env",
  ".env.*",
  "*.pem",
  "*.key",
  "*.p12",
  "*.pfx",
  "*.kdbx",
  "*.jks",
  "id_rsa*",
  "id_ed25519*",
  "id_ecdsa*",
  "credentials",
  "credentials.json",
  "secrets.*",
  "*.keystore",
};

/* Their examples, which hold none. */
static const char *const harmless_names[] = { ".env.example", ".env.sample", ".env.template", "*.pub" };

static const char *const persistent_home[] = {
  ".bashrc",
  ".bash_profile",
  ".bash_login",
  ".profile",
  ".bashrc.d",
  ".zshrc",
  ".zshenv",
  ".zprofile",
  ".config/fish",
  ".config/autostart",
  ".config/systemd",
  ".config/environment.d",
  ".local/share/systemd",
  ".claude/settings.json",
  ".claude/settings.local.json",
  ".claude/hooks",
  ".claude/CLAUDE.md",
  ".claude.json",
  ".gemini/settings.json",
  ".gemini/GEMINI.md",
  ".gemini/config",
  ".gemini/antigravity-cli/settings.json",
  ".gitconfig",
  ".config/git",
  ".ssh/authorized_keys",
  ".ssh/config",
  ".local/bin",
};

static const char *const persistent_system[] = { "/etc", "/usr", "/boot", "/var/spool/cron", "/lib", "/opt" };

static const char *const network_programs[] = {
  "curl",   "wget",    "scp",  "sftp", "rsync",  "ssh",  "nc",      "ncat",  "netcat",
  "socat",  "telnet",  "ftp",  "gh",   "glab",   "http", "https",   "xh",    "aria2c",
  "rclone", "sshpass", "mosh", "aws",  "gcloud", "az",   "kubectl", "ngrok",
};

static const char *const privilege_programs[] = { "sudo", "su", "pkexec", "doas", "run0", "setcap", "gsudo", "runas" };

static const char *const persistent_programs[] = { "crontab", "at",       "chsh",     "usermod",
                                                   "useradd", "schtasks", "loginctl", "update-rc.d" };

#define IN(list, name) in_list(list, G_N_ELEMENTS(list), name)

static gboolean in_list(const char *const *list, gsize count, const char *name)
{
  for (gsize i = 0; i < count; i++)
    if (strcmp(list[i], name) == 0)
      return TRUE;
  return FALSE;
}

/* Whether path is folder or something in it. */
static gboolean within(const char *path, const char *folder)
{
  gsize length = strlen(folder);

  return length && strncmp(path, folder, length) == 0 && (path[length] == '/' || !path[length]);
}

static gboolean matches(const char *const *patterns, gsize count, const char *name)
{
  for (gsize i = 0; i < count; i++)
    if (g_pattern_match_simple(patterns[i], name))
      return TRUE;
  return FALSE;
}

/* path made absolute, "~" and "$HOME" and ".." resolved by name. */
static char *absolute(const RulesContext *context, const char *path)
{
  if (path[0] == '~' && (path[1] == '/' || !path[1]))
    return g_canonicalize_filename(path[1] ? path + 2 : ".", context->home);
  if (g_str_has_prefix(path, "$HOME"))
    return g_canonicalize_filename(path[5] ? path + 6 : ".", context->home);
  if (g_str_has_prefix(path, "${HOME}"))
    return g_canonicalize_filename(path[7] ? path + 8 : ".", context->home);
  return g_canonicalize_filename(path, context->project);
}

AccessFlags rules_path(const RulesContext *context, const char *path, gboolean write)
{
  AccessFlags flags = 0;
  char *full, *name;
  const char *in_home = NULL;

  if (!*path)
    return 0;
  full = absolute(context, path);
  name = g_path_get_basename(full);
  if (within(full, context->home) && full[strlen(context->home)])
    in_home = full + strlen(context->home) + 1;
  for (gsize i = 0; in_home && i < G_N_ELEMENTS(secret_home); i++)
    if (within(in_home, secret_home[i]))
      flags |= FLAG_SECRET;
  for (gsize i = 0; i < G_N_ELEMENTS(secret_system); i++)
    if (within(full, secret_system[i]))
      flags |= FLAG_SECRET;
  if (matches(secret_names, G_N_ELEMENTS(secret_names), name))
    flags |= FLAG_SECRET;
  if (matches(harmless_names, G_N_ELEMENTS(harmless_names), name))
    flags &= ~FLAG_SECRET;
  for (char **watched = context->watched; watched && *watched; watched++)
    if (within(full, *watched))
      flags |= FLAG_SECRET;
  for (gsize i = 0; write && in_home && i < G_N_ELEMENTS(persistent_home); i++)
    if (within(in_home, persistent_home[i]))
      flags |= FLAG_PERSISTENT;
  for (gsize i = 0; write && i < G_N_ELEMENTS(persistent_system); i++)
    if (within(full, persistent_system[i]))
      flags |= FLAG_PERSISTENT;
  if (write && (strstr(full, "/.git/hooks/") || strstr(full, "/.claude/settings")))
    flags |= FLAG_PERSISTENT;
  /* Claude Code's and agy's own folders and the caches are their everyday work, not the user's files */
  if (in_home && !within(full, context->project) && !within(in_home, ".claude") && !within(in_home, ".gemini") &&
      !within(in_home, ".cache"))
    flags |= FLAG_OUTSIDE;
  g_free(name);
  g_free(full);
  return flags;
}

/* The command's words, split where the shell would start another word or command. */
static GPtrArray *words_of(const char *command)
{
  GPtrArray *words = g_ptr_array_new_with_free_func(g_free);
  GString *word = g_string_new(NULL);

  for (const char *at = command;; at++) {
    if (*at && !strchr(" \t\n;|&()<>\"'`=,", *at)) {
      g_string_append_c(word, *at);
      continue;
    }
    if (word->len) {
      g_ptr_array_add(words, g_strdup(word->str));
      g_string_truncate(word, 0);
    }
    if (!*at)
      break;
  }
  g_string_free(word, TRUE);
  return words;
}

static gboolean looks_like_path(const char *word)
{
  return word[0] == '/' || word[0] == '~' || word[0] == '.' || g_str_has_prefix(word, "$HOME") ||
         g_str_has_prefix(word, "${HOME}") || (strchr(word, '/') && !strstr(word, "://")) ||
         g_str_has_suffix(word, ".pem") || g_str_has_suffix(word, ".key");
}

AccessFlags rules_command(const RulesContext *context, const char *command)
{
  static const char *const git_network[] = { "push", "fetch", "pull", "clone", "ls-remote" };
  static const char *const writers[] = { "tee", "cp", "mv", "ln", "install", "rm", "truncate", "dd", "chmod" };
  GPtrArray *words = words_of(command);
  AccessFlags flags = 0;
  gboolean writes = strchr(command, '>') != NULL || strstr(command, "sed -i") != NULL;

  for (guint i = 0; i < words->len; i++) {
    char *name = g_path_get_basename(g_ptr_array_index(words, i));
    writes |= IN(writers, name);
    g_free(name);
  }
  for (guint i = 0; i < words->len; i++) {
    const char *word = g_ptr_array_index(words, i), *next = i + 1 < words->len ? words->pdata[i + 1] : "";
    char *name = g_path_get_basename(word);
    if (IN(network_programs, name) || strstr(word, "://") || g_str_has_prefix(word, "/dev/tcp/"))
      flags |= FLAG_NETWORK;
    for (guint k = i + 1; strcmp(name, "git") == 0 && k < words->len && k < i + 6; k++)
      if (IN(git_network, (const char *)words->pdata[k]))
        flags |= FLAG_NETWORK;
    if (IN(privilege_programs, name))
      flags |= FLAG_PRIVILEGE;
    if (IN(persistent_programs, name))
      flags |= FLAG_PERSISTENT;
    if (strcmp(name, "systemctl") == 0 && (strcmp(next, "enable") == 0 || strcmp(next, "--user") == 0))
      flags |= FLAG_PERSISTENT;
    if (looks_like_path(word)) {
      AccessFlags path = rules_path(context, word, writes);
      if (i == 0 || word[0] == '/') /* a program run by its path is not a change to /usr */
        path &= g_str_has_prefix(word, "/usr/bin/") || g_str_has_prefix(word, "/bin/") ? ~FLAG_PERSISTENT : ~0;
      flags |= path;
    }
    g_free(name);
  }
  g_ptr_array_free(words, TRUE);
  return flags;
}

char *rules_describe(AccessFlags flags)
{
  static const char *const names[] = {
    "secret", "outside project", "network", "elevated", "persistent", "not reported"
  };
  GString *text = g_string_new(NULL);

  for (gsize i = 0; i < G_N_ELEMENTS(names); i++)
    if (flags & (1u << i))
      g_string_append_printf(text, "%s%s", text->len ? ", " : "", names[i]);
  return g_string_free(text, FALSE);
}
