# Mini Shell (C) — Process & Job Control Demo

A minimal Unix shell written in C, demonstrating core process-management concepts: forking and executing child processes, foreground/background job control, terminal (process group) control, signal handling, and command history.

## Description

This project implements a small interactive shell that reads commands from stdin, forks a child process for each one, and `exec`s the requested program. It supports running processes in the foreground (blocking until they finish) or the background (with `&`), tracks all spawned processes in a table, and lets the user list, and send arbitrary signals to, any tracked process. It also handles `SIGINT` and `SIGCHLD` in the parent to forward interrupts to the current foreground child and to reap finished children automatically, and manages terminal ownership (`tcsetpgrp`) so the correct process group receives keyboard input at any given time.

## Features

- **Command execution** via `fork` + `execvp`, with each child placed in its own process group
- **Foreground/background execution** — append `&` to a command to run it in the background; otherwise the shell blocks until it exits
- **Terminal control handoff** — foreground children are given control of the terminal (`tcsetpgrp`) and it's reclaimed by the shell when they finish
- **Process table** — tracks every spawned process's PID, name, and active/finished status
- **`ps`** — lists all currently active tracked processes
- **`kill <PID> <SIGNAL>`** — sends an arbitrary signal number to a tracked process (refuses to signal the current foreground process directly)
- **`cd <dir>`** — changes the shell's working directory
- **`current`** — prints the current working directory
- **Command history** — every entered command is recorded (up to 20); **`history`** lists them, and **`!N`** re-executes history entry `N`
- **`exit`** — kills all still-active tracked child processes and quits the shell
- **Signal handling**:
  - `SIGINT` in the parent kills the current foreground child with `SIGKILL` rather than killing the shell itself
  - `SIGCHLD` in the parent reaps all finished children non-blockingly and updates the process table
  - `SIGTTOU` is ignored so that `tcsetpgrp` calls from a background process don't stop the shell

## Requirements

- A POSIX-compliant Unix-like OS (Linux/macOS) — uses `fork`, `execvp`, `waitpid`, `signal`/`sigaction`, `tcsetpgrp`, and `termios`
- A C compiler (e.g. `gcc`)

## Build

```bash
gcc -o mini_shell mini_shell.c
```

## Usage

```bash
./mini_shell
```

The shell prints a prompt (`[roditelj] unesi naredbu: ` — "enter command:") and accepts commands, e.g.:

```
[roditelj] unesi naredbu: ls -la
[roditelj] unesi naredbu: sleep 30 &
[roditelj] unesi naredbu: ps
[roditelj] unesi naredbu: kill 12345 9
[roditelj] unesi naredbu: history
[roditelj] unesi naredbu: !2
[roditelj] unesi naredbu: cd /tmp
[roditelj] unesi naredbu: current
[roditelj] unesi naredbu: exit
```

### Built-in commands

| Command             | Description                                                          |
|----------------------|------------------------------------------------------------------------|
| `cd <dir>`            | Change the shell's current working directory                         |
| `current`             | Print the current working directory                                  |
| `ps`                  | List all active tracked processes (PID and name)                     |
| `kill <PID> <SIGNAL>` | Send a signal (by number) to a tracked process                       |
| `history`             | List all previously entered commands                                 |
| `!N`                  | Re-run history entry number `N`                                      |
| `exit`                | Kill all active tracked processes and quit                           |
| *(anything else)*     | Treated as `program arg1 arg2 ...`; append `&` to run in the background |

## Notes & Limitations

- Commands are limited to a maximum of 5 arguments (`MAXARGS`) and a 128-byte input buffer.
- Up to 20 tracked processes (`MAX_PROCESI`) and 20 history entries (`MAX_HISTORY`) are supported.
- `kill_proces` refuses to signal the process currently holding the foreground/terminal to avoid disrupting the shell's own I/O handoff.
- This is an educational/demo shell (built for an operating-systems course), not a production-ready replacement for `bash`/`zsh` — it has minimal input validation and no piping, redirection, or job-control commands like `fg`/`bg`.

## License

Feel free to use, modify, and distribute this project. Consider adding an explicit license file (e.g. MIT) if you plan to share it publicly.
