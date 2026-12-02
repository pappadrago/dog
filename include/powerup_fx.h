#pragma once
#include "bn_sprite_text_generator.h"
#include "bn_vector.h"
#include "onda.h"

// Congela il gioco e mostra l'animazione di power up.
// Bloccante: ritorna a fine animazione, con le palette ripristinate.
void powerup_freeze(bn::sprite_text_generator& text_generator);

// Ferma il gioco e attende la ripresa o la conferma per tornare al menu.
bool pause_game(bn::sprite_text_generator& text_generator,
                const bn::vector<oggetto_percorso_lineare*, 8>& oggetti_percorso_lineare,
                const bn::vector<onda*, 8>& onde);
