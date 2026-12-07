#include "toysh/sig_handler.hpp"
#include "toysh/jobs.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>



//这里要考虑可重入问题不能用cont，cerr等

namespace toysh{
    //处理SIGINT和SIGQUIT

    volatile sig_atomic_t g_terminal_signal=0;

    void sigsegvHandler(int signal_number) {
        g_terminal_signal = signal_number;

        const char newline = '\n';
        (void)write(STDOUT_FILENO, &newline, 1);
    }

    //处理SIGCHLD
    void sigchldHandler(int){
            g_child_signal=1;
    }


}