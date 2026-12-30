/* The fake claude for Windows (Wine): sends a few events through u-lectern-hook.exe, whose path it is given.
 *   x86_64-w64-mingw32-gcc tests/fake/claude_win.c -o claude.exe */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

static void send_event(const char *hook, const char *name, const char *fields)
{
  char command[1024];

  snprintf(command, sizeof command, "\"%s\"", hook);
  FILE *f = _popen(command, "w");
  if (!f)
    return;
  fprintf(f, "{\"hook_event_name\":\"%s\",\"session_id\":\"win\",\"cwd\":\"C:/\",\"permission_mode\":\"default\",%s}",
          name, fields);
  _pclose(f);
}

int main(int argc, char **argv)
{
  const char *hook = getenv("FAKE_HOOK");

  for (int i = 0; i < argc; i++)
    printf("%d: %s\n", i, argv[i]);
  printf("\x1b[1;32mcolors\x1b[0m socket %s\n", getenv("ULECTERN_SOCKET"));
  fflush(stdout);
  if (hook) {
    send_event(hook, "SessionStart", "\"source\":\"startup\"");
    send_event(hook, "UserPromptSubmit", "\"prompt\":\"Formula?\"");
    send_event(
        hook, "MessageDisplay",
        "\"message_id\":\"1\",\"index\":0,\"final\":true,\"delta\":\"## On Windows\\n\\n$$e^{i\\\\pi} + 1 = 0$$\\n\"");
    send_event(
        hook, "PreToolUse",
        "\"tool_name\":\"Bash\",\"tool_use_id\":\"t\",\"tool_input\":{\"command\":\"curl https://example.com\"}");
    send_event(hook, "Stop", "\"last_assistant_message\":\"x\"");
  }
  for (;;)
    Sleep(1000);
}
