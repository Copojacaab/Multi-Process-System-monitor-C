#ifndef IPC_UTILS_H
#define IPC_UTILS_H

#include <stddef.h> // Per size_t

// Funzione per creare o aprire la memoria condivisa
// create_or_not: 1 per creare/inizializzare, 0 per solo aprire
void *create_shared_memory(size_t size, const char *name, int create_or_not);

// Funzione per rilasciare la memoria condivisa
void release_shared_memory(void *ptr, size_t size, const char *name);

#endif // IPC_UTILS_H