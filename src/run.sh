#!/bin/bash

# Script per compilare e avviare l'applicazione "Visualizzazione di N numeri".
# Utilizzo: ./compile_and_run.sh <numero_visualizzatori> <limite_numeri>
# Esempio: ./compile_and_run.sh 5 100

# Verifica che siano stati forniti i parametri necessari
if [ "$#" -ne 2 ]; then
    echo "Errore: Sono richiesti due parametri."
    echo "Utilizzo: $0 <numero_visualizzatori> <limite_numeri>"
    echo "Esempio: $0 5 100"
    exit 1
fi

NUM_VISUALIZZATORI=$1
LIMITE_NUMERI=$2

echo "--- Pulizia eseguibili precedenti ---"
# Rimuove gli eseguibili precedenti per assicurare una compilazione pulita
rm -f main visualizzatore controller_fifo

echo "--- Compilazione visualizzatore.c ---"
# Compila il processo visualizzatore
# -I./include: include la directory 'include' per i file header
# -lrt: linka la libreria real-time (per shm_open, sem_open, ecc.)
# -lpthread: linka la libreria POSIX threads (anche se non usati direttamente per i processi, a volte è richiesta per alcune IPC)
gcc visualizzatore.c utils/ipc_utils.c utils/config.c -o visualizzatore -I./include -lrt -lpthread

# Controlla se la compilazione del visualizzatore è andata a buon fine
if [ $? -ne 0 ]; then
    echo "Errore durante la compilazione di visualizzatore.c. Uscita."
    exit 1
fi

echo "--- Compilazione controller_fifo.c ---"
# Compila il controller_fifo
gcc controller_fifo.c utils/config.c -o controller_fifo

# Controlla se la compilazione del controller_fifo è andata a buon fine
if [ $? -ne 0 ]; then
    echo "Errore durante la compilazione di controller_fifo.c. Uscita."
    exit 1
fi

echo "--- Compilazione main.c (coordinatore) ---"
# Compila il processo principale (coordinatore)
# Include le stesse librerie e direttive di inclusione
gcc main.c coordinatore.c utils/ipc_utils.c utils/config.c -o main -I./include -lrt -lpthread

# Controlla se la compilazione del main è andata a buon fine
if [ $? -ne 0 ]; then
    echo "Errore durante la compilazione di main.c. Uscita."
    exit 1
fi

echo "--- Compilazione completata con successo! ---"
echo "--- Avvio dell'applicazione con parametri: $NUM_VISUALIZZATORI $LIMITE_NUMERI ---"

# Avvia l'applicazione principale con i parametri forniti
./main "$NUM_VISUALIZZATORI" "$LIMITE_NUMERI"

echo "--- Esecuzione completata. ---"