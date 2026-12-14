#include "globals.h"
#include "dog.h"
#include "collision.h"
#include "enemy.h"
#include "bn_sprite_items_fox1632.h"
#include "bn_log.h"
#include "cassa.h"
#include "trampolino.h"
#include "bn_sound_items.h"

bau::bau() :
    sprite(bn::sprite_items::fox1632.create_sprite(0, 0, 0))
{
    sprite.set_camera(g_camera);
    sprite.set_bg_priority(1);
    sprite.set_visible(false);
}

void bau::do_spawn(int charge)
{
    if (ticks != 0) return;

    if (charge >= BAU_CHARGE_MAX) {
        charge = BAU_CHARGE_MAX;
        bn::sound_items::bau.play();
    }
    charge_ticks = uint8_t(charge);
    pulse_ticks = 0;
    bn::fixed power = bn::fixed(charge_ticks).division(BAU_CHARGE_MAX);

    // se il cane è attaccato al muro, il bau parte in direzione opposta a quella del cane
    int bau_dir = (g_dog->muro_lato && g_dog->wall_sliding) ? -g_dog->dir : g_dog->dir;

    chr_x = g_dog->chr_x + bn::fixed(8).multiplication(bau_dir);
    chr_y = g_dog->chr_y;
    sprite.set_tiles(bn::sprite_items::fox1632.tiles_item(), charge < BAU_CHARGE_MAX / 2 ? 61 : 62);

    chr_vx = (4.0 + power.multiplication(4.0)).multiplication(bau_dir);
    ticks = 30;

    sprite.set_scale(bn::fixed(1) + power.multiplication(bn::fixed(0.75)));
    sprite.set_position(chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H);
    sprite.set_visible(true);
}

// Shake e suono solo per i colpi abbastanza potenti
void bau::hit_feedback()
{
    bn::fixed power = get_power();
    if (power < bn::fixed(0.5))
        return;

    if (g_shake_ticks == 0)   // non sovrascrive uno shake già in corso (es. ground pound)
        screen_shake(6 + power.multiplication(bn::fixed(6)).integer(), power >= bn::fixed(1) ? 2 : 1);
    bn::sound_items::thud.play();
}

void bau::impact(bool feedback)
{
    if (ticks < 0)
        return;   // animazione già in corso: più oggetti colpiti nello stesso frame non la riavviano

    pulse_ticks = 0;

    if (feedback)
    {
        impact_total = int8_t(BAU_IMPACT_MIN_TICKS +
            get_power().multiplication(bn::fixed(BAU_IMPACT_EXTRA_TICKS)).integer());
        hit_feedback();
    }
    else
        impact_total = BAU_EXPIRE_TICKS;

    ticks = -impact_total;
}

void bau::pulse()
{
    if (ticks <= 0)
        return;

    pulse_ticks = BAU_PULSE_TICKS;
    hit_feedback();
}

// Il bau resta in volo: gonfiamento che rientra verso la scala base
void bau::update_pulse()
{
    --pulse_ticks;
    bn::fixed base = bn::fixed(1) + get_power().multiplication(bn::fixed(0.75));
    bn::fixed bump = bn::fixed(pulse_ticks).division(BAU_PULSE_TICKS).multiplication(bn::fixed(0.4));
    sprite.set_scale(base.multiplication(bn::fixed(1) + bump));
}

// ticks va da -impact_total a 0: p = progresso 0..1
// Fase 1 (p < 0.3): si gonfia. Fase 2: si rimpicciolisce fino a sparire. Ruota per tutto il tempo.
void bau::update_impact()
{
    ++ticks;
    if (ticks == 0)
    {
        sprite.set_visible(false);
        sprite.remove_affine_mat();   // libera la matrice affine
        return;
    }

    const bn::fixed PHASE = bn::fixed(0.3);
    bn::fixed power = get_power();
    bn::fixed p = bn::fixed(impact_total + ticks).division(impact_total);

    bn::fixed base = bn::fixed(1) + power.multiplication(bn::fixed(0.75));
    bn::fixed pop = bn::fixed(0.3) + power.multiplication(bn::fixed(0.5));   // quanto si gonfia

    bn::fixed s;
    if (p < PHASE)
        s = base.multiplication(bn::fixed(1) + pop.multiplication(p).division(PHASE));
    else
    {
        bn::fixed q = (p - PHASE).division(bn::fixed(1) - PHASE);
        s = base.multiplication(bn::fixed(1) + pop).multiplication(bn::fixed(1) - q);
    }
    if (s < bn::fixed(0.1))
        s = bn::fixed(0.1);
    sprite.set_scale(s);

    // rotazione nel verso di marcia: da 120° (potenza 0) a 360° (potenza 1)
    bn::fixed spin = bn::fixed(120) + power.multiplication(bn::fixed(240));
    bn::fixed angle = p.multiplication(spin);
    sprite.set_rotation_angle_safe(chr_vx < 0 ? angle : -angle);

    // lampeggia solo nell'ultima parte, come una dissolvenza
    sprite.set_visible(p < bn::fixed(0.6) || (ticks & 1));
}
