# What the access record protects, and what it does not

U-Lectern watches Claude Code and agy. It does not block them: use their permission rules and sandbox for that. The record
is for knowing afterwards what was run, what allowed it and what was read or sent.

## Where the record comes from

| Source | Sees | Misses |
|---|---|---|
| Claude Code's hooks | every tool call, its input, result and permission | anything Claude Code does not report |
| agy's log and transcript | every tool call, its input and result, and whether you were asked | anything agy does not write there |
| The process list, 4 times a second | programs under Claude Code, addresses they connect to | programs shorter than 0.25 s; which files were read; what a connection carries |

An entry marked *not reported* was seen running while no tool call was open. That is a reason to look, not a proof:
MCP servers and Claude Code's own helpers start programs too.

The connection to Anthropic is encrypted. U-Lectern shows that it exists and what the tools returned to Claude, not the
bytes sent. "Sent to Claude" adds up prompts, instruction files and tool results. It does not count the system
prompt, or older messages sent again with each request.

## What holds against a program running as you (Claude's commands do)

- It cannot read a saved record: only the passphrase opens it.
- It cannot change, reorder or remove entries inside a file unnoticed.
- Cutting off the end removes the end mark, which the reader reports.
- On Linux it cannot attach to the running U-Lectern or read its memory (`PR_SET_DUMPABLE`).

## What does not hold

- **Deleting or replacing a whole file.** The public key is readable, so a new file with other contents can be made.
  Only a recorder under another user can prevent this. It is planned, not built.
- **Sending made-up events** to U-Lectern's socket, whose path Claude's commands can see. They add entries; they
  cannot remove any.
- **Changing agy's transcript or log**, which are the user's own files: a line written there shows as an entry, and one
  taken out before it is read (ten times a second) is missed. agy's subagents have transcripts of their own, which are
  not read; the programs they start show in the process list. *Not asked* means that agy's log has no question about a
  call: its mode, a rule or its default allowed it.
- **Turning the hooks off** in Claude Code's settings. Then the list stays empty, which shows. The process list goes on.
- **Changing the U-Lectern program** when it is installed where you can write. Install it as root in `/usr/local`.
- **Reading the passphrase as you type it**: possible for any program on X11. Wayland prevents it.
- **Someone with root.**
- The entries of the *running* session are in memory unencrypted, as the window shows them.

## Network

U-Lectern itself opens no connection. Images on the web are not loaded: an address in an answer could carry data out.
Links open in the browser only when clicked.
