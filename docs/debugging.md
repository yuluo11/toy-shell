# toysh 调试说明

## ASan/UBSan

在项目根目录重新生成带 AddressSanitizer 和 UndefinedBehaviorSanitizer 的构建目录：

```sh
cmake -S . -B build-asan \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build build-asan
```

直接运行带 sanitizer 的程序并通过标准输入喂命令：

```sh
printf 'echo hello\nexit\n' | ./build-asan/toysh
```

项目脚本会重新构建 `build-asan` 并运行回归测试：

```sh
./scripts/run_asan.sh
```

macOS 的系统工具链不提供可用的 LeakSanitizer 运行方式，内存检查以 AddressSanitizer 和 UndefinedBehaviorSanitizer 的诊断为准。

## gdb 常用命令

启动调试：

```sh
gdb ./build/toysh
```

在命令执行和进程创建位置设置断点：

```gdb
break exec.cpp:函数所在行
break cmp
run
```

程序停下后查看调用栈：

```gdb
bt
```

调试 `waitpid` 时可以逐步执行并查看返回值：

```gdb
break exec.cpp:等待子进程的行
display result
next
```

如果本地调试器支持对表达式设置观察点，也可以使用：

```gdb
watch result
```

其中 `result` 是 `waitpid` 返回值所在的变量。实际行号会随源码变化，先用 `list exec.cpp:相关函数` 定位行号。

## macOS 上的替代方案

macOS 上通常无法直接使用 Linux 的 Valgrind。可以使用 Xcode Command Line Tools 提供的 AddressSanitizer、UndefinedBehaviorSanitizer 和 LLDB，配合 `build-asan` 构建目录运行回归输入。进程和文件描述符问题可以结合 `libproc`、`lsof` 和 `dtruss` 检查，先用最小输入复现，再逐步加入管道、重定向和后台任务。
