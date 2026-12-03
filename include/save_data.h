// include/save_data.h
#pragma once
#include <cstdint>

#define SAVE_MAGIC_V1 0x444F4731
#define SAVE_MAGIC_V2 0x444F4732
#define SAVE_MAGIC    0x444F4733   // v3: aggiunge i giocatori
#define NUM_MONDI     4

#define NUM_GIOCATORI    4          // Margherita, Enea, Mamma, Papà (salvati)
#define GIOCATORE_OSPITE NUM_GIOCATORI   // indice 4: non salva nulla
#define MAX_LIVELLO      16         // = NUM_SCHEMI in schemi.cpp

struct save_data_v1
{
    uint32_t magic;
    bool     mondo_sconfitto[NUM_MONDI];
};

// livello_max == 0 -> nessun salvataggio per quel giocatore
struct player_save
{
    uint8_t  livello_max;
    bool     difficile;
    uint8_t  chiavi[32];     // stessa bitmap di dog::chiavi_bitmap
    uint16_t powerups;       // stessa bitmap di dog::powerups_bitmap
};

// I primi 3 campi hanno lo stesso layout della v2: la lettura delle vecchie SRAM resta valida
struct save_data
{
    uint32_t    magic;
    bool        mondo_sconfitto[NUM_MONDI];
    bool        musica_attiva;
    player_save giocatori[NUM_GIOCATORI];
};

save_data carica_salvataggio();
void segna_mondo_sconfitto(int mondo);
void salva_musica(bool attiva);
int  primo_mondo_da_giocare();

// --- giocatori ---
player_save carica_giocatore(int idx);                       // idx 0..NUM_GIOCATORI-1
void azzera_giocatore(int idx, bool difficile);              // nuova partita: livello 1, 0 chiavi, 0 powerup
void salva_progresso_giocatore(int idx, int livello,         // chiamata a ogni cambio livello
                               const uint8_t* chiavi, uint16_t powerups);