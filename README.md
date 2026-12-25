# mystrace

A small strace clone written in C++ to learn how Linux system calls and `ptrace` work. It runs a program, stops it at every system call, and prints the call with its decoded arguments and return value. It also follows child processes.

It only supports x86-64 Linux.

![mystrace demo](docs/demo.gif)

## Example

```
$ ./mystrace cat /nonexistent
openat(AT_FDCWD, "/etc/ld.so.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, 0x7ffe347cbb90) = 0
close(3) = 0
access("/etc/ld.so.preload", 0x4) = -1 ENOENT (No such file or directory)
openat(AT_FDCWD, "/usr/lib/libc.so.6", O_RDONLY|O_CLOEXEC) = 3
...
openat(AT_FDCWD, "/nonexistent", O_RDONLY) = -1 ENOENT (No such file or directory)
write(2, "cat: ", 5) = 5
write(2, "/nonexistent", 12) = 12
write(2, ": No such file or directory", 27) = 27
write(2, "\n", 1) = 1
exit_group(0x1, ...) = ?
[pid 31445] exited with 1
```

Child processes are traced too. Here `sh` forks a child that runs `ls`:

```
$ ./mystrace sh -c 'ls /tmp; echo hi'
...
clone(0x1200011, 0x0, 0x0, 0x7fa3c9489e50, 0x0, 0x20) = 31299
execve("/usr/bin/ls", 0x55d07790dce0, 0x55d077908520) = 0
openat(AT_FDCWD, "/tmp", O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_DIRECTORY) = 3
...
[pid 31299] exited with 0
--- Child exited ---
write(1, "hi\n", 3) = 3
[pid 31298] exited with 0
```

## Build

You need g++ on x86-64 Linux.

```
g++ -Wall -Wextra -g main.cpp -o mystrace
```

## Usage

```
./mystrace <program> [args...]
```

```
./mystrace ls -l
./mystrace cat /etc/hostname
./mystrace sh -c 'ls /tmp; echo hi'
```

The trace goes to stdout, so it interleaves with the traced program's own output. To keep only the trace, pipe it through `grep`, or send the program's output elsewhere.

## Output format

- Arguments are decoded for common system calls: file descriptors in decimal, `AT_FDCWD`, path strings, `write` buffers (first 32 bytes, escaped), and `open` flags such as `O_RDONLY|O_CLOEXEC`. Other arguments print in hex.
- Failed calls show the errno name and message, for example `-1 ENOENT (No such file or directory)`.
- `exit_group` shows `= ?` because the process ends inside that call.
- Signals delivered to the traced program show as `--- User defined signal 1 ---`, and the signal is passed on to the program.
- When a process ends, mystrace prints `[pid N] exited with X` or `[pid N] killed by signal X`.

## How it works

1. `fork()` creates a child. The child calls `ptrace(PTRACE_TRACEME)` and then `execvp` on the target program. The kernel stops it right after the exec.
2. The parent sets `PTRACE_O_TRACESYSGOOD` so system call stops can be told apart from real signals, plus the fork, vfork, clone and exec options so new processes are traced automatically.
3. The main loop waits for any traced process with `waitpid(-1, &status, __WALL)`, handles the stop, and resumes that process with `PTRACE_SYSCALL`. It ends when no traced process is left.
4. At a system call stop, `PTRACE_GETREGS` copies the registers. At entry, `orig_rax` holds the call number and `rdi`, `rsi`, `rdx`, `r10`, `r8`, `r9` hold the arguments. At exit, `rax` holds the return value. Each process has its own entry/exit flag.
5. Strings and buffers live in the traced process's memory, so they are read 8 bytes at a time with `PTRACE_PEEKDATA`.
6. A real signal is printed and passed back when the process is resumed. Fork and exec event stops, and the first `SIGSTOP` of a new child, are handled without delivering anything.

## Generated tables

`syscall_names.h` and `errno_names.h` are generated from the kernel headers installed on your system:

```
python3 gen_names.py > syscall_names.h
python3 gen_errno.py > errno_names.h
```

Both files are committed, so you only need to rerun the scripts to pick up new system calls or error codes.

## Limitations

- Only the most common system calls have decoded arguments (`openat`, `access`, `newfstatat`, `close`, `read`, `write`, `fstat`, `brk`, `execve`, `mmap`). The rest print their arguments in hex.
- When two processes run at the same time, their lines can mix, and only exit lines carry a `[pid N]` prefix.
- `read` buffers are not shown, because they only hold data after the call returns.
- Open flags outside the common set are not printed.
- No `-p` (attach to a running process), `-o` (output file), `-c` (summary) or `-e` (filter) options.

## Roadmap

- [x] Run a program and report how it exited
- [x] Trace system calls with `PTRACE_SYSCALL`
- [x] Print one line per call with its return value
- [x] Show system call names
- [x] Decode arguments: integers, file descriptors, string paths (`PTRACE_PEEKDATA`), flags
- [x] Show error names, such as `-1 ENOENT (No such file or directory)`
- [x] Handle signal stops correctly (`PTRACE_O_TRACESYSGOOD`)
- [x] Follow child processes (fork, vfork, clone, exec)
- [ ] Per-process line buffering with a `[pid N]` prefix on every line
- [ ] `-p PID` to attach to a running process
- [ ] `-o file`, `-c` summary table and `-e` filters
