
#pragma once

struct signal_event {
    int sig;
    int pid;
    int tid;
    char comm[16];
};
