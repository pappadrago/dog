#pragma once

#include "bn_sprite_ptr.h"
#include "bn_fixed.h"
#include "game_constants.h"

#define BAU_SPEED_R bn::fixed(2.0)
#define BAU_SPEED_L bn::fixed(-2.0)
#define BAU_TICKS_BETWEEN_BAU 30
#define BAU_RANGE bn::fixed(140)
#define BAU_DURATA 60
#define BAU_FLICK_TIME 15
#define BAU_DAMAGE 10

#define BAU_CHARGE_MAX 60   // frame di pressione per la carica massima (1 s)
#define BAU_CHARGE_MIN_RILASCIO 20   // sotto questa carica il rilascio non spara: un tap lancia solo il primo bau

#define BAU_PULSE_TICKS 6            // durata del "gonfiamento" quando il bau colpisce ma prosegue
#define BAU_IMPACT_MIN_TICKS 10      // durata dell'animazione di scomparsa con potenza 0
#define BAU_IMPACT_EXTRA_TICKS 12    // ticks in più con potenza 1
#define BAU_EXPIRE_TICKS 6           // scomparsa quando il bau finisce la corsa senza colpire nulla

class bau
{
public:

    bn::sprite_ptr sprite;
    bn::fixed chr_x = 0, chr_y = 0, chr_vx = 0;
    uint8_t charge_ticks = 0;   // 0..BAU_CHARGE_MAX
    int8_t ticks = 0;     // positivo = bau in volo; negativo = animazione di scomparsa
    int8_t impact_total = 1;     // durata totale dell'animazione di scomparsa in corso
    uint8_t pulse_ticks = 0;     // > 0: pulse di colpo (bau che prosegue)

    bau();

    void do_spawn(int charge = 0);
    void update();

    bn::fixed get_power() const { return bn::fixed(charge_ticks).division(BAU_CHARGE_MAX); }

    // Il bau ha colpito qualcosa e si ferma: avvia l'animazione di scomparsa.
    // feedback = false: scadenza naturale, niente shake/suono.
    void impact(bool feedback = true);

    // Il bau ha colpito qualcosa ma prosegue (colpo a piena carica, serpenti)
    void pulse();

private:
    void hit_feedback();
    void update_impact();
    void update_pulse();
};
