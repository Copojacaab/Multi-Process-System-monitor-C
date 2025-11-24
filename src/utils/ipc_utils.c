// File per la gestione della memoria condivisa e della comunicazione tra processi
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>
#include <string.h> // Per strerror

#include "../include/ipc_utils.h"

// Funzione per creare o aprire la memoria condivisa
static int apri_o_crea_shared_memory(const char *name, int create_or_not) {
    int flags = O_RDWR;
    if (create_or_not) {
        flags |= O_CREAT; // Aggiunge O_CREAT se dobbiamo creare
    }

    // Permessi 0666: rw-rw-rw-
    int shm_fd = shm_open(name, flags, 0666);
    if (shm_fd == -1) {
        perror("Errore in shm_open");
    }
    return shm_fd;
}

// Funzione per impostare la dimensione della memoria condivisa
static int imposta_dimensione_shared_memory(int shm_fd, size_t size) {
    if (ftruncate(shm_fd, size) == -1) {
        perror("Errore in ftruncate");
        return -1;
    }
    return 0;
}

// Funzione per mappare la memoria condivisa
static void *mappa_shared_memory(int shm_fd, size_t size, const char *name) {
    void *shm_ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        perror("Errore in mmap");
        close(shm_fd); // Chiudi il fd se mmap fallisce
        // In caso di errore di mmap durante la creazione, prova a unlinkare
        if (name) { // Assicurati che 'name' non sia NULL
            shm_unlink(name);
        }
        return NULL;
    }
    return shm_ptr;
}

// Funzione per creare la memoria condivisa
void *create_shared_memory(size_t size, const char *name, int create_or_not) {
    int shm_fd = apri_o_crea_shared_memory(name, create_or_not);
    if (shm_fd == -1) {
        return NULL;
    }

    // Se è la creazione, imposta la dimensione
    if (create_or_not && imposta_dimensione_shared_memory(shm_fd, size) == -1) {
        close(shm_fd);
        shm_unlink(name); // Rimuovi la SHM in caso di errore
        return NULL;
    }

    void *shm_ptr = mappa_shared_memory(shm_fd, size, name);
    // Chiudi il file descriptor della memoria condivisa, non è più necessario dopo mmap
    close(shm_fd);
    return shm_ptr;
}

// Implementazione di release_shared_memory
void release_shared_memory(void *ptr, size_t size, const char *name) {
    if (ptr != NULL && munmap(ptr, size) == -1) {
        perror("Errore in munmap");
    }
    if (name != NULL && shm_unlink(name) == -1) {
        perror("Errore in shm_unlink");
    }
}