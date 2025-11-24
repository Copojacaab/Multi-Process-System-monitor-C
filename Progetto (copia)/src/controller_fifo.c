#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>  // Per errno
#include <string.h> // Per strerror

#include "include/config.h"



int main(void)
{
    ConfigPaths config = init_config_paths();
    int fd = open(config.pipe_name, O_WRONLY);
    if (fd == -1) {
        perror("Errore nell'apertura della pipe in scrittura");
        exit(EXIT_FAILURE);
    }

    char command[256];
    ssize_t bytes_written;

    printf("Comandi: [p] pausa, [r] riprendi, [q] termina coordinatore, [exit] termina controller:\n");

    while (1) {
        printf("> ");
        if (fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }

        command[strcspn(command, "\n")] = 0; // Rimuovi il newline

        if (strcmp(command, "exit") == 0) {
            break;
        }

        bytes_written = write(fd, command, strlen(command));
        if (bytes_written == -1 && errno == EPIPE) {
            printf("Il coordinatore ha chiuso la pipe. Uscita.\n");
            break;
        }
    }

    close(fd); // Chiude il file descriptor della pipe
    return 0;
}