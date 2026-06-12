Name:Shyam S Suryavanshi
Project:MINISHELL
Date:10/06/2026 
# Mini Shell
## Implemented 

- Default prompt is `msh>`.
- `PS1=NEW_PROMPT` changes the prompt. Inputs with spaces around `=` are handled as normal commands.
- Empty input redisplays the prompt.
- Builtins: `cd`, `pwd`, `exit`, `echo`, and `true`.
- Special variables:
  - `echo $?` prints the previous command exit status.
  - `echo $$` prints the mini shell PID.
  - `echo $SHELL` prints the mini shell executable path.
- External commands run using `fork`, `execvp`, and `waitpid`.
- Multiple pipes are supported, for example `ls -l /dev | grep tty | wc -l`.
- Basic redirection is supported: `<`, `>`, and `>>`.
- Background execution with trailing `&` is supported.
- `Ctrl-C` and `Ctrl-Z` are forwarded to the foreground child process.
