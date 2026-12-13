#pragma once

#include "bn_optional.h"
#include "bn_vector.h"
#include "bn_array.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_animate_actions.h"
#include "bn_fixed.h"
#include "obj.h"
#include <cstdint>

#define SNAKE_SEGMENTS       16   // testa, corpo, coda
#define SNAKE_SPACING_PX     9    // modo PERCORSO: distanza lungo il percorso tra due segmenti
#define SNAKE_RITARDO_TICKS  5    // modo TERRESTRE: frame di ritardo tra un segmento e il precedente
#define SNAKE_STORIA_SIZE    ((SNAKE_SEGMENTS - 1) * SNAKE_RITARDO_TICKS + 1)

// Selettore del comportamento di movimento (snake_def::modo)
#define SNAKE_MODO_PERCORSO   0   // segue un percorso predefinito, ignora mappa e gravità
#define SNAKE_MODO_TERRESTRE  1   // testa soggetta a mappa e gravità, il corpo ripercorre la scia

// Tipi di attacco (snake_def::attacchi): se ne possono accendere più d'uno, ne viene scelto uno a caso
#define SNAKE_ATK_MINA       (1 << 0)   // mina dritta in orizzontale (comportamento originale)
#define SNAKE_ATK_FIREBALL   (1 << 1)   // fireball mirata su dog, ignora gravità e muri
#define SNAKE_ATK_FRECCIA    (1 << 2)   // freccia mirata, si ferma sui muri
#define SNAKE_ATK_BOMBA      (1 << 3)   // bomba a parabola con rimbalzi
#define SNAKE_ATK_ANELLO     (1 << 4)   // anello di orb ondulanti
#define SNAKE_ATK_ONDE       (1 << 5)   // due onde radenti a destra e sinistra
#define SNAKE_ATK_FULMINE    (1 << 6)   // fulmine che cade sopra dog
#define SNAKE_ATK_DA_CORPO   (1 << 15)  // modificatore: spara da un segmento del corpo, non dalla testa

enum snake_percorso : uint8_t
{
    SNAKE_ELLISSE = 0,     // cerchio se semiasse_x == semiasse_y
    SNAKE_RETTANGOLO,      // giro dei 4 lati
    SNAKE_OTTO             // otto (Lissajous 1:2), si incrocia al centro
};

// Definizione statica, da mettere in <schema>_snakes.h
//
// MODO_PERCORSO: tutti i campi come prima.
// MODO_TERRESTRE: centro_x/centro_y = punto di nascita della testa (poi cade a terra),
//                 oraria = true se parte verso destra;
//                 semiasse_x/y, percorso, velocita_x10, fase_iniziale sono ignorati.
//
// I campi in coda (modo, attacchi, tileset) possono essere omessi: valgono 0.
struct snake_def
{
    int16_t  centro_x, centro_y;
    int16_t  semiasse_x, semiasse_y;
    uint8_t  percorso;          // snake_percorso
    uint8_t  velocita_x10;      // px/frame x10 (12 = 1.2 px/frame), costante lungo tutto il percorso
    bool     oraria;
    int16_t  fase_iniziale;     // gradi 0..359: punto di partenza della testa sul percorso
    uint16_t fireball_period;   // frame tra due attacchi
    int16_t  life;              // <= START_LIFE, altrimenti la healthbar non si riempie
    uint16_t delay;             // frame prima del primo attacco
    uint8_t  modo      = SNAKE_MODO_PERCORSO;   // SNAKE_MODO_*
    uint16_t attacchi  = 0;                     // maschera SNAKE_ATK_*: 0 = solo MINA
    uint8_t  tileset   = 0;                     // indice nella tabella TILESETS: 0 = default
};

struct snake_tileset;   // definita in snake.cpp

class snake : public live_obj
{
public:
    // chr_x/chr_y = posizione fisica della testa. life/invulnerability/dir vengono da live_obj.
    int  contact_damage = 5;
    bool distrutto = false;     // true a morte finita: va rimosso da g_snakes e fatto delete

    explicit snake(const snake_def& d);

    void update();

    bool is_dead() const { return _dying; }
    void be_hit_by_bark(bn::fixed power, int segment_index);

    // Indice del segmento colpibile sovrapposto, oppure -1 se nessuno.
    int overlapping_segment(bn::fixed x, bn::fixed y, bn::fixed reach) const;

private:
    snake_def def;
    bool _terrestre = false;
    const snake_tileset* _tiles = nullptr;
    uint16_t _attacchi = SNAKE_ATK_MINA;   // solo i tipi di attacco (senza modificatori)
    bool _da_corpo = false;

    bn::vector<bn::sprite_ptr, SNAKE_SEGMENTS> _segs;
    bn::array<bn::fixed, SNAKE_SEGMENTS> _x;
    bn::array<bn::fixed, SNAKE_SEGMENTS> _y;
    bn::array<int, SNAKE_SEGMENTS> _segment_life;
    bn::array<bn::optional<bn::sprite_ptr>, SNAKE_SEGMENTS> _death_sprites;
    bn::array<bn::optional<bn::sprite_animate_action<9>>, SNAKE_SEGMENTS> _death_animations;
    int  _segment_count = SNAKE_SEGMENTS;
    bool _dying = false;

    int _dir_coda = 1;
    int _anim = 0;
    int _fire_cd = 0;
    int _death_ticks = 0;
    int _attacco_ticks = 0;     // frame in cui la testa mostra la tile "attacco"
    int _angolo_anello = 0;     // rotazione dell'anello di orb, avanza a ogni lancio

    // --- modo PERCORSO ---
    bn::fixed _perimetro;
    bn::fixed _fase;     // fase della testa, gradi 0..360
    bn::fixed _step;     // sfasamento in gradi tra due segmenti consecutivi
    bn::fixed _delta;    // gradi per frame
    int       _sgn = 1;  // +1 oraria, -1 antioraria

    void punto(bn::fixed fase, bn::fixed& x, bn::fixed& y) const;
    void calcola_posizioni_percorso();
    void aggiorna_movimento_percorso();

    // --- modo TERRESTRE ---
    bn::array<int16_t, SNAKE_STORIA_SIZE> _storia_x;   // scia della testa (px interi, ondeggiamento incluso)
    bn::array<int16_t, SNAKE_STORIA_SIZE> _storia_y;
    int _storia_idx = 0;

    bool _scavalca = false;       // sta salendo in verticale accanto a un muro basso
    int  _cima_muro = 0;          // y (px) della cima del muro da scavalcare
    int  _pausa = 0;              // frame di sosta dopo un'inversione
    int  _tentativi = 0;          // salti consecutivi contro lo stesso ostacolo
    int  _libero_ticks = 0;       // frame consecutivi con via libera
    bn::fixed _ampiezza = ZERO;   // ampiezza corrente dell'ondeggiamento
    bn::fixed _fase_onda = ZERO;  // gradi

    bool aggiorna_movimento_terrestre();   // false = niente da ridisegnare (lontano o caduto)
    void muovi_testa();
    bn::fixed calcola_vicinanza() const;
    void valuta_muro();
    bool muro_davanti(int& altezza, bool& superabile) const;
    void inverti();
    bn::fixed aggiorna_ondulazione();
    void registra_posizione(bn::fixed offset_y);
    void calcola_posizioni_scia();
    void orienta_testa();

    // --- comune ---
    int  tile_segmento(int k) const;
    void take_damage(int damage, int segment_index);
    void aggiorna_sprite();
    bool attacca();
    void check_dog();
    void update_death();
    void update_segment_death_animations();
};