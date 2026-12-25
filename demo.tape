# VHS script for the README demo. Render with:  vhs demo.tape
Output docs/demo.gif

Set Shell "bash"
Set FontSize 16
Set Width 1200
Set Height 700
Set Padding 20
Set TypingSpeed 45ms
Set Theme "Catppuccin Mocha"

Hide
Type "g++ -O2 main.cpp -o mystrace && clear"
Enter
Sleep 4s
Show

Type "# trace a command that fails"
Enter
Sleep 500ms
Type "./mystrace cat /nonexistent | tail -n 12"
Enter
Sleep 5s

Type "clear"
Enter
Type "# follow child processes"
Enter
Sleep 500ms
Type "./mystrace sh -c 'ls /tmp; echo hi' | grep -E 'clone|execve|/tmp|exited'"
Enter
Sleep 6s
