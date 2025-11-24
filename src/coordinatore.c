#define _POSIX_C_SOURCE 200809L
#include <semaphore.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>  // Per printf, snprintf, perror
#include <string.h> // Per strerror
#include <pthread.h> // Per pthread_*
#include <signal.h> // Per SIGUSR1, SIGUSR2, sigaction, etc.
#include <sys/mman.h> // Per munmap, shm_open
#include <sys/stat.h> // Per shm_unlink, mkfifo
#include <sys/types.h> // Per mkfifo, pid_t
#include <errno.h>
#include <time.h>   // Per srand, time, e nanosleep
#include <assert.h> // Per assert (utile per debug)

#include "include/ipc_utils.h"
#include "include/coordinatore.h"
#include "include/config.h"

static void setup_signal_masking(sigset_t *block_set, sigset_t *old_set);

// Dichiarazione per la gestione dei segnali (solo SIGUSR2 per il coordinatore)
volatile sig_atomic_t sigusr2_received_coordinator_flag = 0;
volatile sig_atomic_t sigterm_received_coordinator_flag = 0; // Per gestire SIGTERM
void coordinatore_signal_handler(int sig) {
    if (sig == SIGUSR2) {
        sigusr2_received_coordinator_flag = 1;
    } else if (sig == SIGTERM) {
        sigterm_received_coordinator_flag = 1; // Imposta il flag per SIGTERM
        printf("Coordinatore: Ricevuto segnale SIGTERM, terminazione in corso...\n");
    } else {
        fprintf(stderr, "Coordinatore: Segnale non gestito: %d\n", sig);
    }
}

void registra_gestore_segnale_coordinatore() {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = coordinatore_signal_handler;
    sa.sa_flags = 0;
    sigfillset(&sa.sa_mask);

    if (sigaction(SIGUSR2, &sa, NULL) == -1) {
        perror("Coordinatore: Errore nella registrazione del gestore del segnale SIGUSR2");
        exit(EXIT_FAILURE);
    }

    struct sigaction sa_term;
    memset(&sa_term, 0, sizeof(sa_term));
    sa_term.sa_handler = coordinatore_signal_handler;
    if (sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("Coordinatore: Errore nella registrazione del gestore del segnale SIGTERM");
        exit(EXIT_FAILURE);
    }
}

void registra_visualizzatore_log(pid_t pid, const ConfigPaths* config) {
    FILE *log_file = fopen(config->coordinatore_log, "a");
    if (log_file == NULL) {
        perror("Errore nell'apertura del file di log del visualizzatore");
        return;
    }
    fprintf(log_file, "Visualizzatore Attivato PID: %d\n", pid);
    printf("Visualizzatore inserito");
    fclose(log_file);
}

void pulisci_log(const ConfigPaths* config){
    // pulisco il file del coordinatore
    FILE *file = fopen(config->coordinatore_log, "w");
    if (file == NULL){
        perror("Errore nell'apertura del file");
        exit(EXIT_FAILURE);
    }
    fclose(file);

    // pulisco il file dei visualizzatori
    FILE *file2 = fopen(config->visualizzatore_log, "w");
    if (file2 == NULL){
        perror("Errore nell'apertura del file");
        exit(EXIT_FAILURE);
    }
    fclose(file2);
}

// Funzione per creare i visualizzatori usando execlp
static void crea_visualizzatori(int numero_visualizzatori, pid_t *visualizzatori_pid, pid_t coordinatore_pid, const ConfigPaths* config) {
    for (int i = 0; i < numero_visualizzatori; ++i) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("Coordinatore: Errore nella fork del visualizzatore");
            exit(EXIT_FAILURE);
        } else if (pid == 0) { // Codice del visualizzatore
            char shm_name_str[256];
            char pid_coord_str[32];
            snprintf(shm_name_str, sizeof(shm_name_str), "%s", config->shm_name);
            snprintf(pid_coord_str, sizeof(pid_coord_str), "%d", coordinatore_pid);

            // Esegue il programma del visualizzatore
            execlp("./visualizzatore", "visualizzatore", shm_name_str, pid_coord_str, NULL);
            perror("Visualizzatore: Errore in exec"); // Solo se exec fallisce
            exit(EXIT_FAILURE);
        } else { // Codice del coordinatore
            visualizzatori_pid[i] = pid;
            printf("Coordinatore: Avviato visualizzatore con PID %d\n", pid);
        }
    }
}

sigset_t blocca_sigusr2_sigterm(){
    sigset_t set_block_signal, old_mask;
    sigemptyset(&set_block_signal);
    sigaddset(&set_block_signal, SIGUSR2);
    sigaddset(&set_block_signal, SIGTERM);

    if (pthread_sigmask(SIG_BLOCK, &set_block_signal, &old_mask) != 0)
    {
        perror("[Coordinatore] errore pthread_sigmask BLOCK");
        exit(EXIT_FAILURE);
    }

    return set_block_signal, old_mask;

}
// Funzione principale di gestione dei visualizzatori e lettura della pipe
static void gestisci_visualizzatori(int limite, pid_t *visualizzatori_pid, int numero_visualizzatori, SharedData *shared_data, int pipe_fd, const ConfigPaths* config) {

    sigset_t set_block_signal, old_mask;
    setup_signal_masking(&set_block_signal, &old_mask);

    printf("Coordinatore: Attendo brevemente (1s) che i visualizzatori siano pronti...\n");
    sleep(1);
    srand(time(NULL)); // Inizializza il generatore di numeri casuali

    char buffer[256]; // Buffer per leggere dalla pipe
    ssize_t bytes_read;
    int terminate_coordinatore = 0; // Flag per terminare il loop principale

    struct timespec ts_short; // Breve pausa per polling (es. 10ms)
    ts_short.tv_sec = 0;
    ts_short.tv_nsec = 10000000; // 10ms

    while (1) {
        // Controlla se è stato ricevuto SIGTERM
        if(sigterm_received_coordinator_flag){
            printf("[Coordinatore] Ricevuto SIGTERM, terminazione in corso...\n");
            terminate_coordinatore = 1; // Imposta il flag per terminare il loop principale
            break; // Esci dal loop principale se SIGTERM è stato ricevuto
        }
        // --- Lettura dalla Named Pipe (non bloccante) ---
        bytes_read = read(pipe_fd, buffer, sizeof(buffer) - 1);
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0'; // Null-terminate the string
            printf("[Coordinatore-Pipe] Ricevuto comando: '%s'\n", buffer);

            // Gestione dei comandi 'p', 'r', 'quit'
            if (strcmp(buffer, "p") == 0) {
                pthread_mutex_lock(&shared_data->mutex);
                shared_data->in_pausa = 1;
                pthread_mutex_unlock(&shared_data->mutex);
                printf("[Coordinatore] Modalità PAUSA attivata.\n");
            } else if (strcmp(buffer, "r") == 0) {
                pthread_mutex_lock(&shared_data->mutex);
                shared_data->in_pausa = 0;
                pthread_mutex_unlock(&shared_data->mutex);
                printf("[Coordinatore] Modalità RIPRESA attivata.\n");
            } else if (strcmp(buffer, "q") == 0) {
                printf("[Coordinatore-Pipe] Ricevuto comando 'quit'. Inizializzo terminazione.\n");
                terminate_coordinatore = 1;
            }
        } else if (bytes_read == -1 && errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("[Coordinatore-Pipe] Errore nella lettura dalla FIFO");
        }
        // --- Fine Lettura dalla Named Pipe ---

        if (terminate_coordinatore) {
            break; // Esci dal loop principale se 'quit' è stato ricevuto
        }
        // Controlla lo stato di pausa PRIMA di inviare segnali
        pthread_mutex_lock(&shared_data->mutex);
        int is_paused = shared_data->in_pausa;
        pthread_mutex_unlock(&shared_data->mutex);

        if (is_paused) {
            // Se in pausa, dormi per un breve periodo e ricontrolla la pipe
            nanosleep(&ts_short, NULL);
            continue; // Torna all'inizio del loop per rileggere la pipe
        }

        // Reset del flag prima di inviare SIGUSR1
        sigusr2_received_coordinator_flag = 0;

        // Scegli un visualizzatore casuale
        int idx = rand() % numero_visualizzatori;
        pid_t target_pid = visualizzatori_pid[idx];
        printf("Coordinatore: Invio SIGUSR1 al visualizzatore PID %d (indice %d)\n", target_pid, idx);

        if (kill(target_pid, SIGUSR1) == -1) {
            if (errno == ESRCH) { // Processo non esiste più
                fprintf(stderr, "Coordinatore: Warning - Visualizzatore PID %d non trovato (probabilmente terminato).\n", target_pid);
            } else {
                perror("Coordinatore: Errore invio SIGUSR1 al visualizzatore");
            }
            nanosleep(&ts_short, NULL); // Breve pausa prima di riprovare
            continue;
        }

        struct timespec sig_timeout;
        siginfo_t sig_info;
        int received_signal;
        int sigusr2_effectevely_received_this_turn = 0; // flag locale per questo turno

        // prepara il set di segnali da attendere con sigtimedwait
        sigset_t wait_set = set_block_signal;

        while (1) //loop interno per attender SIGUSR2 e gestire comandi/timeout
        {
            sig_timeout.tv_sec = 0;
            sig_timeout.tv_nsec = 10000000; // 10ms

            received_signal = sigtimedwait(&wait_set, &sig_info, &sig_timeout);

            if (received_signal > 0) { // un segnale è stato ricevuto
                if (received_signal == SIGUSR2) {
                 printf("[Coordinatore] Ricevuto segnale SIGUSR2 (via sigtimeout).\n");
                 sigusr2_effectevely_received_this_turn = 1;
                 break; // esco dal loop di attesa
                } else if (received_signal == SIGTERM)
                {
                    printf("[Coordinatore] Ricevuto segnale SIGTERM (via sigtimeout).\n");
                    sigterm_received_coordinator_flag = 1; // Imposta il flag per SIGTERM
                    terminate_coordinatore = 1; // Imposta il flag per terminazione
                    break; // esco dal loop di attesa
                }
            } else {
                if (errno == EAGAIN){
                    // timeout scaduto, nessun segnale
                    // controllo la pipe per i comandi
                    bytes_read = read(pipe_fd, buffer, sizeof(buffer)-1);
                    if (bytes_read > 0)
                    {
                        buffer[bytes_read] = '\0';
                        printf("[Coordinatore-Pipe] Ricevuto comando '%s' dalla FIFO.\n", buffer);
                        if (strcmp(buffer, "p") == 0) {
                            pthread_mutex_lock(&shared_data->mutex);
                            shared_data->in_pausa = 1;
                            pthread_mutex_unlock(&shared_data->mutex);
                            printf("[Coordinatore] Modalità PAUSA attivata.\n");
                            break; // la pausa deve interrompere il loop di attesa
                        } else if (strcmp(buffer, "r") == 0) {
                            pthread_mutex_lock(&shared_data->mutex);
                            shared_data->in_pausa = 0;
                            pthread_mutex_unlock(&shared_data->mutex);
                            printf("[Coordinatore] Modalità RIPRESA attivata.\n");
                        } else if (strcmp(buffer, "q") == 0) {
                            printf("[Coordinatore-Pipe] Ricevuto comando 'quit'. Inizializzo terminazione.\n");
                            terminate_coordinatore = 1;
                            break;
                        }
                    } else if (bytes_read == -1 && errno == EAGAIN && errno != EWOULDBLOCK) {
                        perror("[Coordinatore-pipe during sigtimedwait]: Errore lettura FIFO");
                    }
                } else if (errno == EINTR){
                    // interrotto da un segnale non catturato da sigtimedwait
                    continue;
                } else {
                    perror("[Coordinatore] Errore in sigtimedwait");
                    terminate_coordinatore = 1; //errore grave
                    break;
                }
            }
            // se un comando ha causato la terminazione o la pausa che interrompe l'attesa
            if(terminate_coordinatore)break;

            pthread_mutex_lock(&shared_data->mutex);
            int current_pause_status = shared_data->in_pausa;
            pthread_mutex_unlock(&shared_data->mutex);

            if (current_pause_status)
            {
                printf("[Coordinatore] Pausa attiva, interrompo attesa SIGSR2 per questo turno.\n");
                break;
            }
        }
        // a questo punto o sigusr é arrivato o é stata richiesta la terminazione,
        // oppure é partita la pausa che interrompe l'attesa del segnale

        if (terminate_coordinatore)
        {
            printf("[Coordinatore] Ricevuto segnale SIGTERM o comando 'quit'. Inizio terminazione.\n");
            break;
        }
        // controllo lo stato di pausa prima di procedere con l'invio di un altro segnale
        // importante se il break precedente per la pausa non esce dal loop principale
        pthread_mutex_lock(&shared_data->mutex);
        is_paused = shared_data->in_pausa;
        pthread_mutex_unlock(&shared_data->mutex);

        if (is_paused){
            // se in pausa dormo per poco e ricontrollo la pipe
            // il continue é per il loop principale
            printf("[Coordinatore] in pausa, salto il turno.\n");
            nanosleep(&ts_short, NULL);
            continue;
        }

        // se sigusr2 é arrivato in questo turno
        if (sigusr2_effectevely_received_this_turn)
        {
            int valore_corrente_shm;
            pthread_mutex_lock(&shared_data->mutex);
            valore_corrente_shm = shared_data->valore;
            pthread_mutex_unlock(&shared_data->mutex);

            registra_visualizzatore_log(target_pid, config);
            printf("[Coordinatore] Valore corrente in memoria condivisa = %d\n", valore_corrente_shm);

            if (valore_corrente_shm > limite)
            {
                printf("[Coordinatore] Valore corrente superiore al limite. Invio segnale SIGUSR1 al visualizzatore %d.\n", target_pid);
                break;
            }
        } else{
            // se sigusr2 non é arrivato neanche adesso vuol dire che il visualizzatore non ha risposto
            printf("[Coordinatore]: SIGUSR2 non arrivato da visualizzatore %d\n", target_pid);
        }

    }
    printf("Coordinatore: Uscito dal ciclo di gestione dei visualizzatori.\n");

    if (pthread_sigmask(SIG_SETMASK, &old_mask, NULL) != 0)
    {
        perror("[Coordinatore] errore pthread_sigmask SETMASK");
        exit(EXIT_FAILURE);
    }
}

static void setup_signal_masking(sigset_t *block_set, sigset_t *old_set) {
    sigemptyset(block_set);
    sigaddset(block_set, SIGUSR2);
    sigaddset(block_set, SIGTERM);

    if (pthread_sigmask(SIG_BLOCK, block_set, old_set) != 0)
    {
        perror("[Coordinatore] errore pthread_sigmask BLOCK");
        exit(EXIT_FAILURE);
    }

}


// Funzione per avviare il coordinatore
void run_coordinatore(int num_visualizzatori, int limite, const ConfigPaths* config) {
    pulisci_log(config);
    pid_t coordinatore_pid = getpid();
    printf("Coordinatore avviato con PID: %d\n", coordinatore_pid);
    signal(SIGINT, SIG_IGN); /* ignoro SIGINT*/
    registra_gestore_segnale_coordinatore();

    // Creazione FIFO
    if (mkfifo(config->pipe_name, 0666) == -1 && errno != EEXIST) {
        perror("Coordinatore: Errore nella creazione della FIFO");
        exit(EXIT_FAILURE);
    }
    printf("Coordinatore: FIFO '%s' creata o già esistente.\n", config->pipe_name);

    // Apertura FIFO per la lettura (non bloccante)
    int pipe_fd = open(config->pipe_name, O_RDONLY | O_NONBLOCK);
    if (pipe_fd == -1) {
        perror("Coordinatore: Errore nell'apertura della FIFO in lettura");
        unlink(config->pipe_name); // Clean up FIFO
        exit(EXIT_FAILURE);
    }
    printf("Coordinatore: FIFO aperta in lettura (non bloccante).\n");

    // Crea e inizializza la memoria condivisa
    SharedData *shared_data = (SharedData *)create_shared_memory(sizeof(SharedData), config->shm_name, 1);
    if (shared_data == NULL) {
        fprintf(stderr, "Errore nella creazione della memoria condivisa.\n");
        close(pipe_fd);
        unlink(config->pipe_name);
        exit(EXIT_FAILURE);
    }
    pthread_mutexattr_t mattr;
    pthread_mutexattr_init(&mattr);
    pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&shared_data->mutex, &mattr);

    shared_data->valore = 1;
    shared_data->limite = limite;
    shared_data->in_pausa = 0; // Inizialmente non in pausa

    // Array per i PID dei visualizzatori
    pid_t *visualizzatori_pid = (pid_t *)malloc(sizeof(pid_t) * num_visualizzatori);
    if (visualizzatori_pid == NULL) {
        perror("Coordinatore: Errore malloc per visualizzatori_pid");
        munmap(shared_data, sizeof(SharedData));
        shm_unlink(config->shm_name);
        close(pipe_fd);
        unlink(config->pipe_name);
        exit(EXIT_FAILURE);
    }

    // Fork dei visualizzatori
    crea_visualizzatori(num_visualizzatori, visualizzatori_pid, coordinatore_pid, config);

    // Avvia la gestione dei visualizzatori e la lettura della pipe
    gestisci_visualizzatori(limite, visualizzatori_pid, num_visualizzatori, shared_data, pipe_fd, config);

    printf("Coordinatore: Invio SIGTERM ai visualizzatori...\n");
    for (int i = 0; i < num_visualizzatori; ++i) {
        if (visualizzatori_pid[i] > 0 && kill(visualizzatori_pid[i], SIGTERM) == -1) {
            perror("Coordinatore: Errore nell'invio di SIGTERM al visualizzatore");
        }
    }

    // Attendi la terminazione di tutti i visualizzatori figli
    for (int i = 0; i < num_visualizzatori; ++i) {
        if (visualizzatori_pid[i] > 0) {
            waitpid(visualizzatori_pid[i], NULL, 0);
        }
    }
    printf("Coordinatore: Tutti i visualizzatori terminati.\n");

    // Pulizia delle risorse di IPC
    close(pipe_fd);       // Chiudi il file descriptor della pipe
    unlink(config->pipe_name);    // Elimina la pipe FIFO dal filesystem
    printf("Coordinatore: FIFO '%s' rimossa.\n", config->pipe_name);

    // Distrugge il mutex PRIMA di rilasciare la memoria condivisa
    pthread_mutex_destroy(&shared_data->mutex);
    pthread_mutexattr_destroy(&mattr); // Distrugge gli attributi del mutex

    release_shared_memory(shared_data, sizeof(SharedData), config->shm_name); // Usa la nuova funzione release_shared_memory

    free(visualizzatori_pid);

    printf("Coordinatore: Terminazione completata.\n");
}