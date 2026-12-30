/* The programs a window can run. */
#pragma once

typedef enum { AGENT_CLAUDE, AGENT_AGY, AGENT_COUNT } Agent;

/* The program in PATH, what it is called, and who answers in it. */
static inline const char *agent_program(Agent agent)
{
  return agent == AGENT_AGY ? "agy" : "claude";
}

static inline const char *agent_title(Agent agent)
{
  return agent == AGENT_AGY ? "Antigravity" : "Claude Code";
}

static inline const char *agent_name(Agent agent)
{
  return agent == AGENT_AGY ? "agy" : "Claude";
}
