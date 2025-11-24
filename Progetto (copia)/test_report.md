# Report di Test - Progetto "Visualizzazione di N numeri"
Studente: [Jacopo Palermi]
Data: [29/05/2025]

Descrizione:
Test per verificare correttezza, efficienza e gestione risorse
del progetto in C con coordinatore e processi visualizzatori.

| Test | Parametri     | real (s) | user (s) | sys (s) | Note |
|------|---------------|----------|----------|---------|------|
| T1   | 1 10          | 0.12     | 0.03     | 0.04    | OK   |
| T2   | 2 10          | 0.20     | 0.04     | 0.06    | OK   |
| T5   | 10 200        | 1.65     | 0.07     | 0.31    | OK   |
| T9   | 3 100 (pause) | 3.40     | 0.08     | 0.28    | sospensione testata |


## Test T1 - Minimo
**Parametri**: `1 10`  
**Descrizione**: Un solo processo visualizzatore, 10 numeri.

**Output time**: 
real	0m1,007s
user	0m0,000s
sys	0m0,008s

**Analisi**: ottimo risultato. Nessuna attesa passiva, IPC gestito in modo corretto, tempi contenuti. Real leggermente alto ma forse lanciato con latenza dal terminale.

## Test T2 - Minimo
**Parametri**: `2 10`  
**Descrizione**: 2 processi visualizzatori, 10 numeri

**Output time**: 
real	0m1,008s
user	0m0,003s
sys	0m0,007s

**Analisi**: buono

## Test T3 - Minimo
**Parametri**: `3 15`  
**Descrizione**: 3 processi visualizzatori, 15 numeri

**Output time**: 
real    0m1.011s
user    0m0.003s
sys     0m0.012s

**Analisi**: Esecuzione efficiente. I processi comunicano correttamente e non occupano CPU inutilmente. La latenza totale è quasi tutta dovuta alla stampa a video e all’I/O.

## Test T4 - Scalabilitá
**Parametri**: `5 100`  
**Descrizione**: 5 processi visualizzatori, 100 numeri

**Output time**: 
real	0m1,026s
user	0m0,005s
sys	0m0,023s

## Test T5 - Scalabilitá
**Parametri**: `10 200`  
**Descrizione**: 10 processi visualizzatori, 200 numeri

**Output time**: 
real	0m1,043s
user	0m0,007s
sys	    0m0,039s

## Test T6 - Scalabilitá
**Parametri**: `20 500`  
**Descrizione**: 20 processi visualizzatori, 500 numeri

**Output time**: 
real	0m1,057s
user	0m0,017s
sys	    0m0,055s

## Test T7 - Bilanciamento
**Parametri**: 20 20 

**Descrizione**: 20 processi, 20 numeri

**Output time**: 
real	0m1,015s
user	0m0,005s
sys	    0m0,044s

## Test T8 - Bilanciamento
**Parametri**: 50 20 

**Descrizione**: 50 processi, 20 numeri

**Output time**: 
real	0m1,017s
user	0m0,011s
sys	    0m0,085s

## Test T8 - Comando Utente
**Parametri**: 3 1000000

**Descrizione**: invia sospendi

**Output time**: 
real	0m32,460s
user	0m3,588s
sys	    0m16,820s


