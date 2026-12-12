#pragma once

#include <cstdint>
#include "bn_sprite_text_generator.h"
#include "save_data.h"

// Esito del menù iniziale
struct game_start
{
    int      giocatore;      // 0..3 salvati, GIOCATORE_OSPITE = nessun salvataggio
    int      schema;         // livello da cui partire (1..)
    uint8_t  chiavi[32];     // da copiare in dog::chiavi_bitmap
    uint16_t powerups;       // da passare a dog::applica_powerup()
    bool nuova_partita;
};

// Imposta anche g_difficulty_hard.
game_start dog_selection_screen(bn::sprite_text_generator& text_generator);