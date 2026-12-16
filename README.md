# mystrace

A small strace clone written in C++ to learn how Linux system calls and `ptrace` work. It runs a program, stops it at every system call, and prints the call's name and return value.

This is a learning project and it is still in progress. It only supports x86-64 Linux.

## Example

```
$ ./mystrace /bin/true
newfstatat = 0
openat = 3
fstat = 0
mmap = 139831412301824
close = 0
...
access = -2
...
exit_group = ?
exited with 0
```

A negative return value is an error code. `access = -2` means the call failed with `ENOENT` (no such file or directory). `exit_group` shows `?` because the process ends inside that call and never returns from it.

## Build

You need g++ on x86-64 Linux.

```
g++ -Wall -Wextra -g main.cpp -o mystrace
```

## Usage

```
./mystrace <program> [args...]
```

For example:

```
./mystrace ls -l
./mystrace cat /etc/hostname
```

The traced program's own output is printed alongside the trace, so the two can interleave.

## How it works

1. `fork()` creates a child process.
2. The child calls `ptrace(PTRACE_TRACEME)` so its parent can trace it, then replaces itself with the target program using `execvp`. The kernel stops the child right after the exec.
3. The parent waits for that first stop, then loops:
   - `PTRACE_SYSCALL` resumes the child until the next system call entry or exit.
   - `waitpid` waits for the child to stop.
   - `PTRACE_GETREGS` copies the child's registers. At entry, `orig_rax` holds the system call number. At exit, `rax` holds the return value.
4. The loop ends when the child exits or is killed by a signal.

Stops always alternate between entry and exit, so a boolean flag tracks which one the loop is at.

## Syscall names

`syscall_names.h` maps system call numbers to names. It is generated from the kernel headers installed on your system:

```
python3 gen_names.py > syscall_names.h
```

The generated file is committed, so you only need to rerun this to pick up new system calls.

## Limitations

- Arguments are not decoded yet, so you see `openat = -2` but not which file it tried to open.
- Child processes created by the traced program are not followed.
- Signal stops are not separated from system call stops yet.

## Roadmap

- [x] Run a program and report how it exited
- [x] Trace system calls with `PTRACE_SYSCALL`
- [x] Print one line per call with its return value
- [x] Show system call names
- [ ] Decode arguments: integers, file descriptors, string paths (`PTRACE_PEEKDATA`), flags
- [ ] Show error names, such as `-1 ENOENT (No such file or directory)`
- [ ] Handle signal stops correctly (`PTRACE_O_TRACESYSGOOD`)
- [ ] `-o file` to write the trace to a file, `-c` for a summary table
- [ ] `-f` to follow child processes, `-p PID` to attach to a running process
