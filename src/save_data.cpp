// src/save_data.cpp
#include "save_data.h"
#include "bn_sram.h"

static_assert(sizeof(save_data) <= 32768, "save_data troppo grande per la SRAM");

static void azzera_giocatori(save_data& dati)
{
    for (player_save& p : dati.giocatori)
        p = player_save{};
}

save_data carica_salvataggio()
{
    save_data dati{};
    bn::sram::read(dati);

    if (dati.magic == SAVE_MAGIC)
        return dati;

    // Migrazione da v1/v2: mondo_sconfitto sta agli stessi offset
    bool vecchio = dati.magic == SAVE_MAGIC_V1 || dati.magic == SAVE_MAGIC_V2;

    if (!vecchio)
        for (bool& m : dati.mondo_sconfitto)
            m = false;

    if (dati.magic != SAVE_MAGIC_V2)
        dati.musica_attiva = true;   // v1 e SRAM vuota: il campo non esisteva

    dati.magic = SAVE_MAGIC;
    azzera_giocatori(dati);          // i byte oltre la v2 sono spazzatura
    bn::sram::write(dati);
    return dati;
}

void segna_mondo_sconfitto(int mondo)
{
    save_data dati = carica_salvataggio();
    if (mondo >= 0 && mondo < NUM_MONDI)
        dati.mondo_sconfitto[mondo] = true;
    bn::sram::write(dati);
}

void salva_musica(bool attiva)
{
    save_data dati = carica_salvataggio();
    dati.musica_attiva = attiva;
    bn::sram::write(dati);
}

int primo_mondo_da_giocare()
{
    save_data dati = carica_salvataggio();
    for (int i = 0; i < NUM_MONDI; i++)
        if (!dati.mondo_sconfitto[i])
            return i;
    return NUM_MONDI - 1;
}

player_save carica_giocatore(int idx)
{
    if (idx < 0 || idx >= NUM_GIOCATORI)
        return player_save{};
    return carica_salvataggio().giocatori[idx];
}

void azzera_giocatore(int idx, bool difficile)
{
    if (idx < 0 || idx >= NUM_GIOCATORI)
        return;
    save_data dati = carica_salvataggio();
    player_save p{};
    p.livello_max = 1;
    p.difficile = difficile;
    dati.giocatori[idx] = p;
    bn::sram::write(dati);
}

void salva_progresso_giocatore(int idx, int livello, const uint8_t* chiavi, uint16_t powerups)
{
    if (idx < 0 || idx >= NUM_GIOCATORI)
        return;   // Ospite: niente salvataggio

    save_data dati = carica_salvataggio();
    player_save& p = dati.giocatori[idx];

    if (livello > MAX_LIVELLO)
        livello = MAX_LIVELLO;
    if (livello > p.livello_max)
        p.livello_max = uint8_t(livello);
    if (p.livello_max == 0)
        p.livello_max = 1;

    for (int i = 0; i < 32; ++i)
        p.chiavi[i] = chiavi[i];
    p.powerups = powerups;

    bn::sram::write(dati);
}