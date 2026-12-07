#pragma once

#include <csignal>

namespace toysh{

    extern volatile sig_atomic_t g_child_signal;

    void reap_background_chlid();

}