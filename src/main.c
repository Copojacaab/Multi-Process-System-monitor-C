// Punto di ingresso per il programma, riceve gli argomenti da riga di comando e avvia il coordinatore

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h> // Necessario per strcmp, anche se la modalità interattiva è rimossa

#include "include/coordinatore.h"
#include "include/config.h"

// Funzione per validare gli argomenti passati da riga di comando
// Ora accetta solo 2 parametri per numero_visualizzatori e limite
void valida_argomenti(int argc, char *argv[], int *numero_visualizzatori, int *limite) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <numero_visualizzatori> <limite>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    *numero_visualizzatori = atoi(argv[1]);
    *limite = atoi(argv[2]);

    if (*numero_visualizzatori <= 0 || *limite <= 0) {
        fprintf(stderr, "Errore: numero_visualizzatori e limite devono essere maggiori di 0.\n");
        exit(EXIT_FAILURE);
    }
}

// Funzione principale
int main(int argc, char *argv[]) {
    int numero_visualizzatori, limite;

    const ConfigPaths config = init_config_paths(); //inizializzo config per i path
    // Valida gli argomenti
    valida_argomenti(argc, argv, &numero_visualizzatori, &limite);

    // Avvia il coordinatore con gli argomenti validati
    // Ora chiama run_coordinatore con SOLO DUE PARAMETRI
    run_coordinatore(numero_visualizzatori, limite, &config);

    return 0;
}