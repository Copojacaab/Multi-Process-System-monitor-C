#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    const char* pipe_name;
    const char* shm_name;
    const char* coordinatore_log;
    const char* visualizzatore_log;
    const char* path_dir;
} ConfigPaths;

ConfigPaths init_config_paths(void);

#endif