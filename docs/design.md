# toysh 设计说明

## 模块职责

| 模块 | 职责 |
| --- | --- |
| `src/main.cpp`、`include/toysh/shell.hpp` | 创建 `Shell`，启动 shell 主循环，保存上一次目录和上一条命令状态。 |
| `src/shell.cpp` | 安装信号处理器，显示提示符，读取输入，并按阶段调用词法、语法、内置命令和外部命令处理逻辑。 |
| `src/lexer.cpp`、`include/toysh/lexer.hpp` | 将输入行拆分成参数和 `<`、`>`、`>>`、`|`、`&` 操作符。 |
| `src/parser.cpp`、`include/toysh/parser.hpp`、`include/toysh/cmd.hpp` | 校验操作符位置，将 token 组织为 `Command`，记录管道、重定向和后台标志。 |
| `src/builtin.cpp`、`include/toysh/builtin.hpp` | 处理 `exit`、`cd` 和 `cd -`，维护上一工作目录和退出状态。 |
| `src/exec.cpp`、`include/toysh/exec.hpp` | 创建子进程，执行单命令或多级管道，设置输入输出重定向并等待前台任务。 |
| `src/jobs.cpp`、`include/toysh/jobs.hpp` | 在 `SIGCHLD` 到达后用 `waitpid(..., WNOHANG)` 回收后台子进程。 |
| `src/sig_handler.cpp`、`include/toysh/sig_handler.hpp` | 保存终端信号和子进程信号状态，信号处理函数只执行异步信号安全的操作。 |

## 一次命令的调用链

每次循环先 `read` 读取一整行，然后按下面的顺序处理：

```text
read → tokenize → parse_tokens → handle_builtin → exec_single_cmd/exec_pipeline
```

`read` 在 `Shell::run` 中由 `getline` 完成。空行直接回到下一次循环。`tokenize` 把操作符周围补上分隔，再生成 token。`parse_tokens` 检查重定向、管道和后台操作符的语法，并填充 `Command` 向量。只有单命令输入才会先交给 `handle_builtin`。内置命令没有交给外部进程时，剩余命令根据数量进入 `exec_single_cmd` 或 `exec_pipeline`。

## 为什么 `cd` 必须在父进程执行

工作目录属于进程状态。若 shell 为 `cd` fork 子进程，子进程中的 `chdir` 只会改变子进程，子进程退出后父 shell 的工作目录仍然不变。因此 `handle_builtin` 在创建外部子进程前处理 `cd` 和 `cd -`，让后续提示符和命令继承新的目录。

## 为什么管道要关闭不用的文件描述符

每个管道都有读端和写端。子进程完成 `dup2` 后要关闭继承来的全部管道端，父进程也要关闭自己的管道端。这样下游命令在所有写端关闭后才能收到 EOF，等待管道输入的命令才会正常结束，同时可以避免无用的文件描述符持续占用和泄漏。

## 信号策略

- shell 捕获 `SIGINT` 和 `SIGQUIT`，处理函数设置终端信号标志并写入换行。主循环据此清理 `getline` 的状态，让 Ctrl+C 回到提示符而不是退出 shell。
- 外部命令的子进程把 `SIGINT` 和 `SIGQUIT` 恢复为 `SIG_DFL`，因此前台命令可以按默认规则被终止。
- shell 捕获 `SIGCHLD`，只设置子进程信号标志。主循环检查该标志后调用 `reap_background_chlid`，循环使用 `waitpid(-1, ..., WNOHANG)` 回收已经结束的后台子进程。
- `sigaction` 没有设置 `SA_RESTART`。这样 `SIGINT` 或 `SIGCHLD` 到达时，阻塞中的 `getline` 可以返回，让主循环及时处理标志、回收子进程或重新显示提示符。代码会在信号导致读取中断时清除 `iostream` 状态后继续运行。
