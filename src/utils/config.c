#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "../include/config.h"

ConfigPaths init_config_paths(){
    static char path_dir[256];

    snprintf(path_dir, sizeof(path_dir), "../path_dir");
    static char pipe_name[128];
    static char shm_name[128];
    static char coordinatore_log[512];
    static char visualizzatore_log[512];


    snprintf(visualizzatore_log, sizeof(visualizzatore_log), "%s/visualizzatore_pid.txt", path_dir);
    snprintf(coordinatore_log, sizeof(coordinatore_log), "%s/coord_pid.txt", path_dir);
    snprintf(pipe_name, sizeof(pipe_name), "/tmp/my_simple_fifo");
    snprintf(shm_name, sizeof(shm_name), "/shared_memory_name");

    ConfigPaths config = {
        .visualizzatore_log = visualizzatore_log,
        .coordinatore_log = coordinatore_log,
        .pipe_name = pipe_name,
        .shm_name = shm_name,
        .path_dir = path_dir
    };

    return config;
}