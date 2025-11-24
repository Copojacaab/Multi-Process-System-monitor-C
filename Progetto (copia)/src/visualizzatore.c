#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <errno.h>
#include <string.h> // Per strerror

#include "include/ipc_utils.h"
#include "include/coordinatore.h" // Per SharedData
#include "include/config.h"


// Variabile globale per ricevere il segnale
volatile sig_atomic_t segnale_ricevuto = 0;
// variabile per sigterm
volatile sig_atomic_t sigterm_ricevuto = 0;

// Funzione per gestire il segnale SIGUSR1 e SIGTERM
void gestore_segnale_visualizzatore(int sig) {
    if (sig == SIGUSR1) {
        segnale_ricevuto = 1;
        // Non usare printf o fflush(stdout) direttamente qui (non sono async-signal-safe)
    } else if (sig == SIGTERM) {
        sigterm_ricevuto = 1;
    }
}

// Funzione per registrare il gestore del segnale
void registra_gestore_segnale_visualizzatore() {
    struct sigaction sa, sa_term;

    memset(&sa, 0, sizeof(sa)); // Pulisce la struttura
    sa.sa_handler = gestore_segnale_visualizzatore; // Imposta la funzione handler
    sa.sa_flags = 0; // Nessun flag speciale (es. SA_RESTART, SA_SIGINFO)
    sigemptyset(&sa.sa_mask); // Non blocca altri segnali durante l'handler
    if (sigaction(SIGUSR1, &sa, NULL) == -1) {
        perror("Visualizzatore: Errore nella registrazione del gestore del segnale SIGUSR1");
        exit(EXIT_FAILURE);
    }

    memset(&sa_term, 0, sizeof(sa_term)); // Pulisce la struttura
    sa_term.sa_handler = gestore_segnale_visualizzatore; // Imposta la funzione handler
    sa_term.sa_flags = 0; // Nessun flag speciale (es. SA_RESTART, SA_SIGINFO)
    sigemptyset(&sa_term.sa_mask); // Non blocca altri segnali durante l'handler
    if (sigaction(SIGTERM, &sa, NULL) == -1) { // Registra handler anche per SIGTERM
        perror("Visualizzatore: Errore nella registrazione del gestore del segnale SIGTERM");
        exit(EXIT_FAILURE);
    }
}

void registra_pid_visualizzatore(pid_t pid_visualizzatore, ConfigPaths* config) {
    FILE *file = fopen(config->visualizzatore_log, "a");
    if (file == NULL) {
        perror("Errore nell'apertura del file di log per il visualizzatore");
        exit(EXIT_FAILURE);
    }
    fprintf(file, "Visualizzatore PID terminato: %d\n", pid_visualizzatore);
    fclose(file);
}

// Funzione per accedere alla memoria condivisa
SharedData *accedi_memoria_condivisa(const char *shm_name) {
    SharedData *shared_data = (SharedData *)create_shared_memory(sizeof(SharedData), shm_name, 0); // 0 per solo aprire
    if (shared_data == NULL) {
        fprintf(stderr, "Visualizzatore PID %d: Impossibile accedere alla memoria condivisa %s\n", getpid(), shm_name);
        exit(EXIT_FAILURE);
    }
    return shared_data;
}

// Funzione per convertire stringa in PID
pid_t converti_stringa_in_pid(const char *str) {
    char *endtpr;
    errno = 0;
    long valore = strtol(str, &endtpr, 10);

    if (errno != 0 || *endtpr != '\0' || valore <= 0) {
        fprintf(stderr, "Errore nella conversione della stringa in PID\n");
        exit(EXIT_FAILURE);
    }
    return (pid_t) valore;
}

// Funzione per gestire la sezione critica (incremento del valore)
void gestisci_sezione_critica(SharedData *shared_data, ConfigPaths* config) {
    pthread_mutex_lock(&shared_data->mutex); // Acquisisci il lock
    shared_data->valore++; // Incrementa il valore
    int valore_letto = shared_data->valore;
    pthread_mutex_unlock(&shared_data->mutex); // Rilascia il lock

    registra_pid_visualizzatore(getpid(), config);
    printf("Visualizzatore PID %d: valore letto = %d\n", getpid(), valore_letto -1); // Valore prima dell'incremento
    printf("Visualizzatore PID %d: valore incrementato = %d\n", getpid(), valore_letto); // Valore dopo l'incremento
}

// Funzione per comunicare l'avvenuta stampa al coordinatore
void comunica_stampa_al_coordinatore(pid_t pid_coordinatore) {
    if (kill(pid_coordinatore, SIGUSR2) == -1) {
        perror("Visualizzatore: Errore invio SIGUSR2 al coordinatore");
    } else {
        printf("Visualizzatore PID %d: segnale SIGUSR2 inviato al coordinatore.\n", getpid());
    }
}


// Funzione principale
int main(int argc, char *argv[]) {
    signal(SIGINT, SIG_IGN); /* ignoro SIGINT*/
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <shm_name> <pid_coordinatore>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // inizializzo il config dei path
    ConfigPaths config = init_config_paths();

    const char *shm_name = argv[1];
    const char *pid_coordinatore_str = argv[2];
    pid_t pid_coordinatore = converti_stringa_in_pid(pid_coordinatore_str);
    pid_t my_pid = getpid();
    printf("Visualizzatore avviato con PID: %d\n", my_pid);

    // Registra il gestore del segnale
    registra_gestore_segnale_visualizzatore();

    // Accedi alla memoria condivisa
    SharedData *shared_data = accedi_memoria_condivisa(shm_name);

    // Ciclo principale
    while (!sigterm_ricevuto) /*loop continua finche non ricevo sigterm*/
    {
        printf("Visualizzatore PID %d: in attesa del segnale...\n", my_pid);

        // attendo sigusr1 o sigterm
        while (!segnale_ricevuto && !sigterm_ricevuto)
        {
            pause();
        }

        if (sigterm_ricevuto)
        {
            break; /*esco dal loop se ricevo sigterm*/
        }

        // se siamo qui allora abbiamo ricevuto il seegnle sigusr1
        segnale_ricevuto = 0; /*resetto il flag per il prossimo segnale*/

        gestisci_sezione_critica(shared_data, &config);
        comunica_stampa_al_coordinatore(pid_coordinatore);
    }

    //  se ricevo segnale di terminazione
    printf("Visdualizzatore PID %d: Ricevuto SIGTERM. Registrazione terminazione...\n", my_pid);
    printf("Visualizzatore PID %d: Rilascio memoria condivisa (munmap)...\n", my_pid);
    if (munmap(shared_data, sizeof(SharedData)) == -1) {
        perror("Visualizzatore: Errore in munmap");
    }

    printf("Visualizzatore PID %d: Terminazione.\n", my_pid);
    return 0;
}