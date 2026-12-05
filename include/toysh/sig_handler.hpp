#pragma once

#include <csignal>

namespace toysh{

    extern volatile sig_atomic_t g_terminal_signal;
    extern volatile sig_atomic_t g_child_signal;

    void sigsegvHandler(int signal_number);
    void sigchldHandler(int signal_number);
    void reap_background_chlid();

} 