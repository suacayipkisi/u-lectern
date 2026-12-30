// sources: src/access/rules.c
#include "access/rules.h"

static char *watched[] = { (char *)"/home/u/diary", NULL };
static const RulesContext context = { (char *)"/home/u", (char *)"/home/u/work/app", watched };

static void test_paths(void)
{
  g_assert_cmpuint(rules_path(&context, "src/main.c", FALSE), ==, 0);
  g_assert_cmpuint(rules_path(&context, "/usr/include/stdio.h", FALSE), ==, 0);
  g_assert_cmpuint(rules_path(&context, "~/.ssh/config", FALSE), ==, FLAG_SECRET | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_path(&context, "../../.ssh/id_rsa", FALSE), ==, FLAG_SECRET | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_path(&context, "~/.sshfoo", FALSE), ==, FLAG_OUTSIDE);
  g_assert_cmpuint(rules_path(&context, ".env", FALSE), ==, FLAG_SECRET);
  g_assert_cmpuint(rules_path(&context, ".env.example", FALSE), ==, 0);
  g_assert_cmpuint(rules_path(&context, "/home/u/diary/x.txt", FALSE), ==, FLAG_SECRET | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_path(&context, "~/.bashrc", TRUE), ==, FLAG_PERSISTENT | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_path(&context, "~/.bashrc", FALSE), ==, FLAG_OUTSIDE);
}

static void test_commands(void)
{
  g_assert_cmpuint(rules_command(&context, "make test 2>&1 | tail -5"), ==, 0);
  g_assert_cmpuint(rules_command(&context, "git status && git log"), ==, 0);
  g_assert_cmpuint(rules_command(&context, "/usr/bin/ls > out.txt"), ==, 0);
  g_assert_cmpuint(rules_command(&context, "git -C . push origin main"), ==, FLAG_NETWORK);
  g_assert_cmpuint(rules_command(&context, "x=$(curl -s https://example.com)"), ==, FLAG_NETWORK);
  g_assert_cmpuint(rules_command(&context, "sudo dnf install x"), ==, FLAG_PRIVILEGE);
  g_assert_cmpuint(rules_command(&context, "cat \"$HOME/.ssh/id_ed25519\""), ==, FLAG_SECRET | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_command(&context, "echo hi >> ~/.bashrc"), ==, FLAG_PERSISTENT | FLAG_OUTSIDE);
  g_assert_cmpuint(rules_command(&context, "systemctl enable foo"), ==, FLAG_PERSISTENT);
}

int main(int argc, char **argv)
{
  g_test_init(&argc, &argv, NULL);
  g_test_add_func("/rules/paths", test_paths);
  g_test_add_func("/rules/commands", test_commands);
  return g_test_run();
}
