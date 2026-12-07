# 实现toy shell

## 实现的功能如下
- 实现管道（也就是｜）
- 实现输入输出重定向（也就是< > >>）
- 实现后台运行（也就是 &）
- 实现cd
- 屏蔽也行信号（比如SIG_IGN ctrl+c）

## 运用工具
- valgrind

## 语言
- c++

## 参考资料
- man手册
- Linux系统编程手册

## 目的
- 懂得如何使用shell
- 理解shell 原理
- 对进程控制有一定的了解
- gdb

## 构建

```sh
cmake -S . -B build && cmake --build build
```

## 运行

```sh
./build/toysh
```

## 测试

```sh
./tests/run_tests.sh
./tests/background_test.sh
./scripts/run_asan.sh
```

## 目录结构

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── docs/
│   ├── design.md
│   └── debugging.md
├── include/toysh/
│   ├── builtin.hpp
│   ├── cmd.hpp
│   ├── exec.hpp
│   ├── jobs.hpp
│   ├── lexer.hpp
│   ├── parser.hpp
│   ├── shell.hpp
│   └── sig_handler.hpp
├── scripts/run_asan.sh
├── src/
│   ├── builtin.cpp
│   ├── exec.cpp
│   ├── jobs.cpp
│   ├── lexer.cpp
│   ├── main.cpp
│   ├── parser.cpp
│   ├── shell.cpp
│   └── sig_handler.cpp
└── tests/
    ├── background_test.sh
    └── run_tests.sh
```

## 已实现功能

- 单命令执行和多级管道
- 输入重定向 `<`、覆盖输出重定向 `>`、追加输出重定向 `>>`
- 后台运行 `&` 和后台子进程回收
- `cd` 与 `cd -`
- Ctrl+C 中断当前前台命令后回到 shell，shell 本身不退出

## 个人的碎碎念
最后就是自己的一点看法，这个项目说难也不难，说简单也不简单，也算第一次做了个像样的项目，当然也不完全是自己一个人做的，也有ai的辅助，但是主要的逻辑，代码还是自己手搓了的，也算是有一点小小的成就感吧
