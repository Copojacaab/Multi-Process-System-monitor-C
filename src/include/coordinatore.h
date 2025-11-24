#ifndef COORDINATORE_H
#define COORDINATORE_H

#include <pthread.h> // Per pthread_mutex_t
#include <unistd.h>  // Per pid_t
#include "config.h"
// Struttura della memoria condivisa
typedef struct {
    int valore;
    int limite; // Limite del valore, anche se lo usa solo il coordinatore
    pthread_mutex_t mutex;
    int in_pausa; // 1 se in pausa, 0 se in esecuzione
} SharedData;

// Dichiarazioni delle funzioni del coordinatore
void run_coordinatore(int num_visualizzatori, int limite, const ConfigPaths* config);


#endif // COORDINATORE_H