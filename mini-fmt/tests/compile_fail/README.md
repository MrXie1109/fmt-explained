# compile-fail cases

Each `.cpp` file in this directory must **fail to compile** with the command
shown in `run_tests.sh`. They exercise mini's `consteval` format-string check;
a zero exit code means the check regressed.
