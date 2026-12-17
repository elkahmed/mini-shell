# Mini shell in C

School project, Polytech Paris-Saclay, 2025. Written with Yanis Rabia.

A small Unix shell built on `fork`, `execvp`, `pipe` and `dup2`.

## Features

- Runs any program found in the `PATH`
- Pipes, with any number of commands: `ls | sort | head -3`
- Redirections: `sort < in.txt > out.txt`
- Background jobs with `&`
- Built-in `cd`
- Built-in `cp` that copies a file or a whole directory recursively
- `exit` or Ctrl-D to quit

## Build and run

```bash
gcc -Wall -o shell ahmed_yanis_shell.c
./shell
```

Linux or macOS.

## Example

```
Ahmed&Yanis_Shell> ls | grep .c | wc -l
1
Ahmed&Yanis_Shell> sleep 5 &
[background] pid: 4242
Ahmed&Yanis_Shell> cp src_dir backup_dir
```

## How it works

Each line is split on spaces. If it contains `|`, one process is forked per
command and connected with pipes. Redirections are applied in the child with
`dup2` before `execvp`. For `&`, the shell does not wait and collects finished
background processes before each new prompt.

## Limitations

- No quotes or escaping: arguments are split on spaces only.
- `&&`, `;` and environment variables are not supported.
