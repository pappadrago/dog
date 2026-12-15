#include "globals.h"
#include "enemy.h"
#include "bomb.h"
#include "bau.h"
#include "dog.h"
#include "lampo.h"
#include "item.h"
#include "schemi.h"
#include "healthbar.h"
#include "bn_random.h"
#include "bn_sprite_items_weapons.h"
#include "bn_sprite_items_enemies.h"
#include "bn_sprite_items_enemies2.h"
#include "bn_sprite_items_diecloud.h"
#include "bn_sprite_items_zombie.h"
#include "bn_math.h"
#include "bn_log.h"
#include <bn_sound_items.h>

namespace {
    constexpr bn::fixed ENEMY_SIGHT_RANGE = bn::fixed(110);
    constexpr bn::fixed ENEMY_MELEE_RANGE = bn::fixed(24);
    constexpr bn::fixed ENEMY_CHASE_RANGE = bn::fixed(64);
    constexpr uint16_t ENEMY_JUMP_PERIOD = 90;
    constexpr uint16_t ENEMY_ATTACK_PERIOD = 120;
    constexpr uint16_t HOPPER_PAUSE = 40;
    constexpr bn::fixed KITE_NEAR = bn::fixed(56);
    constexpr bn::fixed KITE_FAR = bn::fixed(96);
    constexpr bn::fixed AMBUSH_RANGE_X = bn::fixed(48);
    constexpr bn::fixed AMBUSH_RANGE_Y = bn::fixed(32);
    constexpr bn::fixed AMBUSH_LUNGE_VX = bn::fixed(2.5);
    constexpr uint16_t AMBUSH_RECOVERY = 60;
    constexpr bn::fixed FLYER_RANGE = bn::fixed(64);
    constexpr bn::fixed FLYER_AMP = bn::fixed(10);
    constexpr bn::fixed FLYER_SWOOP_RANGE = bn::fixed(40);
    constexpr bn::fixed FLYER_SWOOP_MAX_DROP = bn::fixed(64);
    // DASHER
    constexpr bn::fixed DASHER_SPEED = bn::fixed(3.0);
    constexpr bn::fixed DASHER_ALIGN_Y = bn::fixed(16);
    constexpr uint16_t DASHER_AVVISO = 30;
    constexpr uint16_t DASHER_SCATTO_MAX = 40;
    constexpr uint16_t DASHER_RECUPERO = 45;
    // BOUNCER
    constexpr bn::fixed BOUNCER_VX = bn::fixed(0.8);
    // BLINKER
    constexpr uint16_t BLINK_HIDE = 45;
    constexpr uint16_t BLINK_COOLDOWN = 90;
    constexpr int BLINK_DIST = 40;
    // SLEEPER
    constexpr bn::fixed SLEEP_WAKE_RANGE = bn::fixed(72);
    constexpr bn::fixed SLEEP_LOSE_RANGE = bn::fixed(160);
    constexpr uint16_t SLEEP_LOSE_TICKS = 180;
}

// genera un nuovo bonus item e lo droppa nel mondo
static void spawn_drop(bn::fixed x, bn::fixed y)
{
    item* it = nullptr;

    // riusa un drop inattivo, altrimenti ne crea uno nuovo se c'è posto
    // nel vettore g_items
    for (item* i : *g_items)
        if (i->is_drop && !i->active && i->tipo == ITEM_TIPO_ENERGIA) { it = i; break; }

    if (!it)
    {
        if (g_items->full()) return;
        item_def def = { ITEM_TIPO_ENERGIA, 15, 0, 0 };
        it = new item(def);
        g_items->push_back(it);
    }
    it->drop_at(x, y);
}

static int tile_coppia(const enemy_def& def)
{
    if (def.tile != ENEMY_TILE_RANDOM)
        return def.tile;

    switch (def.tipo)
    {
    case enemy_tipo::MOVE_FLYER:     return enemy_config::FLYER_TILE;
    case enemy_tipo::MOVE_GHOST_SHY: return enemy_config::GHOST_SHY_TILE;
    default:                         return enemy_config::GHOST_TILE;
    }
}

enemy::enemy(const enemy_def& def)
{
    tipo = def.tipo;
    attributo = def.attributo;
    bn::sprite_item spr_itm = bn::sprite_items::enemies;
    int N = def.tile;
    if (N == ENEMY_TILE_RANDOM)   // finché non specificata nella def
        N = (tipo == enemy_tipo::MOVE_RAT) ? enemy_config::RAT_TILE_A : g_rng.get_int(9) * 3;

    switch (tipo)
    {
    case enemy_tipo::MOVE_RAT:
    case enemy_tipo::MOVE_CHASE:
    case enemy_tipo::MOVE_CHASE_SHY:
    case enemy_tipo::MOVE_PATROL:
    case enemy_tipo::MOVE_STATIC:
    case enemy_tipo::MOVE_STATIC_JUMP:
        break;
    case enemy_tipo::MOVE_TURRET:
        spr_itm = bn::sprite_items::zombie;   // placeholder 32x32
        break;
    default:
        break;
    }

    sprite = spr_itm.create_sprite(chr_x, chr_y, 0);
    if (tipo == enemy_tipo::MOVE_TURRET)
    {
        actionStand = bn::create_sprite_animate_action_forever(
            *sprite, 8, spr_itm.tiles_item(),
            enemy_config::TURRET_TILE_A, enemy_config::TURRET_TILE_B,
            enemy_config::TURRET_TILE_C, enemy_config::TURRET_TILE_D);
        actionWalk = bn::create_sprite_animate_action_forever(   // usata solo finché cade al primo frame
            *sprite, 8, spr_itm.tiles_item(),
            enemy_config::TURRET_TILE_A, enemy_config::TURRET_TILE_B,
            enemy_config::TURRET_TILE_C, enemy_config::TURRET_TILE_D);
    }
    else if (tipo == enemy_tipo::MOVE_RAT)
    {
        if (N == enemy_config::RAT_TILE_A)   // variante con corsa a 6 frame
        {
            actionStand = bn::create_sprite_animate_action_forever(
                *sprite, 6, spr_itm.tiles_item(), N + 4, N + 5);
            actionWalk = bn::create_sprite_animate_action_forever(
                *sprite, 1, spr_itm.tiles_item(), N, N + 1, N + 2, N + 3, N + 4, N + 5);
        }
        else                                 // variante a 2 frame (es. 38, 40)
        {
            actionStand = actionWalk = bn::create_sprite_animate_action_forever(
                *sprite, 6, spr_itm.tiles_item(), N, N + 1);
        }        
    }
    else if (tipo == enemy_tipo::MOVE_FLYER || tipo == enemy_tipo::MOVE_GHOST || tipo == enemy_tipo::MOVE_GHOST_SHY)
    {
        int t = tile_coppia(def);
        actionWalk = actionStand = bn::create_sprite_animate_action_forever(
            *sprite, 12, spr_itm.tiles_item(), t, t + 1);
    }
    else {
        actionStand = bn::create_sprite_animate_action_forever(
            *sprite, 6, spr_itm.tiles_item(), N + 1, N + 1);
        actionWalk = bn::create_sprite_animate_action_forever(
            *sprite, 3, spr_itm.tiles_item(), N + 0, N + 1, N + 2, N + 1);
    }
    sprite->set_bg_priority(1);
    sprite->set_camera(g_camera);

    init(def);
    box_dim = bn::fixed(8);
    box_halfdim = bn::fixed(4);
    if (tipo == enemy_tipo::MOVE_TURRET)
    {
        box_dim = bn::fixed(16);       // mezza altezza: chr_y è il centro dello sprite
        box_halfdim = bn::fixed(12);
        attack_cd = def.delay;         // ritardo del primo colpo
    }
    if (tipo == enemy_tipo::MOVE_RAT)
    {
        box_halfdim = bn::fixed(6);   // più largo che alto
        max_vx = enemy_config::RAT_MAX_VX;
        life = enemy_config::RAT_LIFE;
        contact_damage = enemy_config::RAT_CONTACT_DAMAGE;
    }
}

void enemy::init(const enemy_def& def)
{
    chr_y = bn::fixed(def.y);
    chr_x = bn::fixed(def.x);
    ticks2action = def.delay;
    currentAction = ACTION_MOVE;
    if (tipo == MOVE_FLYER)
    {
        flyer_fase = g_rng.get_int(360);   // i flyer di uno stesso schema non ondeggiano in sincrono
        flyer_home_x = def.x;
        flyer_home_y = def.y;
    }
    else
    {
        jump_cd = 0;
        fase = 0;
    }
    update_graphics();
}

void enemy::update()
{
    if (is_dead())
    {
        if (sprite->visible())
            update_death();
        return;
    }
    if (vita_residua_ticks >= 0)
    {
        vita_residua_ticks--;
        if (vita_residua_ticks <= 0)
        {
            die(dir);
            return;
        }
    }

    // lontano da dog e fermo: niente fisica, IA né grafica
    bool stabile = onGround || tipo == MOVE_FLYER || tipo == MOVE_GHOST || tipo == MOVE_GHOST_SHY;
    if (stabile && currentAction != ACTION_STUN &&
        (dist_to_dog() > 280 || disty_to_dog() > 160))
        return;

    // il dog stordito/invulnerabile non cambia nulla qui; lo STUN invece blocca IA e attacco
    update_physics();

    if (currentAction != ACTION_STUN)
    {
        update_movement();
        update_attack();
    }
    else if (--ticks2action <= 0)
        currentAction = ACTION_STAND;

    update_graphics();
}

void enemy::update_physics()
{
    apply_friction();
    chr_vx += chr_accx;
    chr_vx = cap(chr_vx, max_vx);
    chr_x += chr_vx;
    if (tipo != MOVE_GHOST && tipo != MOVE_GHOST_SHY && tipo != MOVE_FLYER) {
        apply_map();
        apply_gravity();
    }
    if (invulnerability > 0) invulnerability--;
}

// ---------------------------------------------------------------
void enemy::update_graphics()
{
    sprite->set_x(chr_x - HALF_SCREEN_W);
    sprite->set_y(chr_y - HALF_SCREEN_H);
    sprite->set_horizontal_flip(
        dir == (tipo == MOVE_TURRET ? DIR_RIGHT : DIR_LEFT));

    if (onGround && chr_vx.integer() == 0) actionStand->update();
    else                                   actionWalk->update();

    // lampeggi (invulnerabilità, stun, proiettile in scadenza)
    if (invulnerability > 0)               sprite->set_visible(invulnerability % 2);
    else if (currentAction == ACTION_STUN) sprite->set_visible(ticks2action % 2);
    else                                   sprite->set_visible(true);

}
// ---------------------------------------------------------------
void enemy::update_movement()
{
    switch (tipo)
    {
    case MOVE_STATIC:       move_static();      break;
    case MOVE_STATIC_JUMP:  move_static_jump(); break;
    case MOVE_PATROL:       move_patrol();      break;
    case MOVE_CHASE:        move_chase();       break;
    case MOVE_CHASE_SHY:    move_chase_shy();   break;
    case MOVE_GHOST:        move_ghost();       break;
    case MOVE_GHOST_SHY:    move_ghost_shy();   break;
    case MOVE_MELEE:        move_melee();       break;
    case MOVE_TURRET:       move_turret();      break;
    case MOVE_HOPPER:       move_hopper();      break;
    case MOVE_KITER:        move_kiter();       break;
    case MOVE_AMBUSH:       move_ambush();      break;
    case MOVE_FLYER:        move_flyer();       break;
    case MOVE_DASHER:       move_dasher();      break;
    case MOVE_BOUNCER:      move_bouncer();     break;
    case MOVE_BLINKER:      move_blinker();     break;
    case MOVE_SLEEPER:      move_sleeper();     break;
    case MOVE_RAT:          move_rat();         break;
    default: break;
    }
}

void enemy::move_static()
{
    chr_accx = 0;
    if (dog_in_sight()) face_dog();
}

void enemy::move_static_jump()
{
    chr_accx = 0;
    if (dog_in_sight()) face_dog();
    if (jump_cd > 0) jump_cd--;
    else if (onGround) { chr_vy = bn::fixed(-3.5); jump_cd = ENEMY_JUMP_PERIOD; }
}

void enemy::move_patrol()
{
    // inverti se sbatte contro un muro o se gradino

    const collision_map_info& mappa = get_collision_map(g_schema);
    // Punto di controllo: un po' oltre il "muso", nella direzione di marcia
    bn::fixed x_avanti = chr_x + bn::fixed(8 * dir);
    bn::fixed y_sotto = chr_y + box_halfdim + bn::fixed(4);   // poco sotto i piedi

    bool muro_o_bordo = (x_avanti <= 0) || (x_avanti >= bn::fixed(mappa.map_w))
        || is_solid_at(x_avanti, chr_y, g_schema);

    bool gradino = !is_standable_at(x_avanti, y_sotto, g_schema);

    if (muro_o_bordo || gradino) {
        dir = -dir;
    }

    walk_towards(dir, bn::fixed(0.2));
}

void enemy::move_chase()
{
    if (!dog_in_sight() || g_dog->invulnerability) { chr_accx = 0; return; }

    if (dist_to_dog() < ENEMY_CHASE_RANGE) { chr_accx = 0; return; }

    if (jump_cd > 0) {
        jump_cd--;
        if (jump_cd == 0) {
            face_dog();
            jump_cd = 30; // rendo il nemico più lento a seguire la direzione di dog, per rendere più facile la fuga
        }
    }
    walk_towards(dir, bn::fixed(0.15));
    if (muro_lato == dir && onGround)
        chr_vy = BIG_JUMP_VY;
}

void enemy::move_chase_shy()
{
    // come Boo: si ferma se dog lo sta guardando, avanza solo se gli dà le spalle
    if (!dog_in_sight() || dog_is_looking_at_me() || g_dog->invulnerability) { chr_accx = 0; chr_vx = 0; return; }
    move_chase();
}

void enemy::move_ghost()
{
    if (!dog_in_sight() || g_dog->invulnerability) { chr_accx = 0; return; }

    if (dist_to_dog() < ENEMY_CHASE_RANGE) { chr_accx = 0; return; }

    if (jump_cd > 0) {
        jump_cd--;
        if (jump_cd == 0) {
            face_dog();
            jump_cd = 30; // rendo il nemico più lento a seguire la direzione di dog, per rendere più facile la fuga
        }
    }
    face_dog();
    walk_towards(dir, bn::fixed(0.15));

    int diry = (g_dog->chr_y > chr_y) ? DIR_RIGHT : DIR_LEFT;
    chr_vy = bn::fixed(0.1) * diry;
    chr_y += chr_vy;
}

void enemy::move_ghost_shy()
{
    // come Boo: si ferma se dog lo sta guardando, avanza solo se gli dà le spalle
    if (!dog_in_sight() || dog_is_looking_at_me() || g_dog->invulnerability) { chr_accx = 0; chr_vx = 0; return; }
    move_ghost();
}

void enemy::move_melee()
{
    if (!dog_in_sight() || g_dog->invulnerability) { chr_accx = 0; return; }
    face_dog();
    if (dist_to_dog() > ENEMY_MELEE_RANGE)
        walk_towards(dir, bn::fixed(0.2));
    else
        chr_accx = 0; // in range: si pianta e lascia fare ad update_attack()
}

void enemy::move_turret()
{
    chr_accx = 0;
    chr_vx = 0;
    if (dist_to_dog() < SCREEN_W)
        face_dog();      // l'asset deve guardare a DESTRA: update_graphics() flippa con DIR_LEFT
}

void enemy::move_hopper()
{
    chr_accx = 0;

    if (jump_cd > 0)
        jump_cd--;

    if (jump_cd == 0 && onGround && dog_in_sight())
    {
        face_dog();
        chr_vy = ENEMY_MEDIUM_JUMP_VY;
        chr_vx = max_vx * dir;          // a terra la frizione lo ferma subito all'atterraggio
        jump_cd = HOPPER_PAUSE;
    }
}

void enemy::move_kiter()
{
    chr_accx = 0;
    if (jump_cd > 0)
        jump_cd--;

    if (!dog_in_sight())
        return;

    face_dog();                         // guarda sempre dog, anche mentre arretra

    bn::fixed d = dist_to_dog();
    int verso = 0;                      // direzione in cui vuole muoversi
    if (d < KITE_NEAR)
        verso = -dir;                   // dog troppo vicino: arretra
    else if (d > KITE_FAR)
        verso = dir;                    // dog troppo lontano: si avvicina

    if (verso == 0)
        return;

    bn::fixed x_avanti = chr_x + bn::fixed(8 * verso);
    bn::fixed y_sotto = chr_y + box_halfdim + bn::fixed(4);
    bool bloccato = is_solid_at(x_avanti, chr_y, g_schema) ||
        !is_standable_at(x_avanti, y_sotto, g_schema);

    if (bloccato)
    {
        chr_vx = 0;
        // messo all'angolo mentre arretra: salta oltre dog
        if (verso != dir && onGround && jump_cd == 0)
        {
            chr_vy = ENEMY_MEDIUM_JUMP_VY;
            chr_vx = max_vx * dir;
            jump_cd = 60;
        }
        return;
    }

    chr_accx = bn::fixed(0.15).multiplication(verso);
}

// fase: 0 = dormiente, 1 = balzo, 2 = recupero (jump_cd è il timer)
void enemy::move_ambush()
{
    chr_accx = 0;

    switch (fase)
    {
    case 0:
        chr_vx = 0;
        if (dist_to_dog() < AMBUSH_RANGE_X && disty_to_dog() < AMBUSH_RANGE_Y &&
            !g_dog->invulnerability && onGround)
        {
            face_dog();
            max_vx = AMBUSH_LUNGE_VX;
            chr_vy = ENEMY_MEDIUM_JUMP_VY;
            chr_vx = AMBUSH_LUNGE_VX * dir;
            jump_cd = 0;
            fase = 1;
        }
        break;

    case 1:
        // il frame di stacco ha ancora onGround a true: aspetta qualche tick prima di controllare l'atterraggio
        if (++jump_cd > 5 && onGround)
        {
            max_vx = bn::fixed(1.0);
            jump_cd = AMBUSH_RECOVERY;
            fase = 2;
        }
        break;

    default:
        chr_vx = 0;
        if (--jump_cd == 0)
            fase = 0;
        break;
    }
}

void enemy::move_flyer()
{
    flyer_fase += 4;
    if (flyer_fase >= 360)
        flyer_fase -= 360;

    // oscilla in orizzontale attorno al punto di partenza
    if ((dir == DIR_RIGHT && chr_x >= bn::fixed(flyer_home_x) + FLYER_RANGE) ||
        (dir == DIR_LEFT && chr_x <= bn::fixed(flyer_home_x) - FLYER_RANGE))
        dir = -dir;
    chr_accx = bn::fixed(0.1).multiplication(dir);

    // in verticale: onda sinusoidale, oppure picchiata se dog è sotto
    bn::fixed target_y = bn::fixed(flyer_home_y) + bn::degrees_lut_sin_safe(bn::fixed(flyer_fase)).multiplication(FLYER_AMP);
    if (dist_to_dog() < FLYER_SWOOP_RANGE && g_dog->chr_y > chr_y)
    {
        bn::fixed limite = bn::fixed(flyer_home_x) + FLYER_SWOOP_MAX_DROP;
        target_y = g_dog->chr_y < limite ? g_dog->chr_y : limite;
    }

    chr_y += (target_y - chr_y).multiplication(bn::fixed(0.05));
    chr_vy = ZERO;
}

// fase: 0 = pattuglia, 1 = avviso, 2 = scatto, 3 = recupero (timer = durata)
void enemy::move_dasher()
{
    switch (fase)
    {
    case 0:
    {
        move_patrol();

        bn::fixed dx = g_dog->chr_x - chr_x;
        bool davanti = dx * dir > 0;
        if (onGround && davanti && dog_in_sight() && disty_to_dog() < DASHER_ALIGN_Y)
        {
            fase = 1;
            jump_cd = DASHER_AVVISO;
            chr_accx = 0;
            chr_vx = 0;
        }
        break;
    }
    case 1:
        chr_accx = 0;
        chr_vx = 0;
        if (jump_cd > 0)
            jump_cd--;
        if (jump_cd == 0)
        {
            fase = 2;
            jump_cd = DASHER_SCATTO_MAX;
            max_vx = DASHER_SPEED;   // altrimenti update_physics() taglia la velocità a 1.0
        }
        break;

    case 2:
    {
        chr_accx = 0;
        chr_vx = DASHER_SPEED * dir;

        bn::fixed x_avanti = chr_x + bn::fixed(8 * dir);
        bn::fixed y_sotto = chr_y + box_halfdim + bn::fixed(4);

        if (jump_cd > 0)
            jump_cd--;
        bool fermati = muro_lato == dir ||
            is_solid_at(x_avanti, chr_y, g_schema) ||
            !is_standable_at(x_avanti, y_sotto, g_schema) ||
            jump_cd == 0;

        if (fermati)
        {
            max_vx = bn::fixed(1.0);
            chr_vx = 0;
            fase = 3;
            jump_cd = DASHER_RECUPERO;
        }
        break;
    }
    default:
        chr_accx = 0;
        if (jump_cd > 0) {
            jump_cd--;
            if (jump_cd == 0)
                fase = 0;
        }
        break;
    }
}

void enemy::move_bouncer()
{
    chr_accx = 0;

    if (onGround)
    {
        // a ogni rimbalzo guarda dog, se lo vede
        if (dog_in_sight())
            face_dog();
        chr_vy = ENEMY_BIG_JUMP_VY;
        onGround = false;
    }

    if (muro_lato == dir)
        dir = -dir;

    chr_vx = BOUNCER_VX * dir;
}

// fase: 0 = visibile, 1 = nascosto (timer = durata)
// Da nascosto invulnerability resta a 2: update_graphics() lo rende invisibile (2 % 2 == 0)
// e dog, bau e cassa ignorano i nemici con invulnerability > 0.
void enemy::move_blinker()
{
    chr_accx = 0;

    if (fase == 0)
    {
        if (jump_cd > 0)
            jump_cd--;
        if (dog_in_sight())
            face_dog();

        if (jump_cd == 0 && dog_in_sight() && onGround)
        {
            fase = 1;
            jump_cd = BLINK_HIDE;
            chr_vx = 0;
        }
        return;
    }

    // nascosto
    invulnerability = 2;
    chr_vx = 0;
    if (attack_cd < 2)
        attack_cd = 2;   // non deve sparare da invisibile

    if (jump_cd > 0) {
        jump_cd--;
        if (jump_cd > 0)
            return;
    }

    // riappare vicino a dog, da un lato a caso (o dall'altro se il primo è un muro)
    const collision_map_info& mappa = get_collision_map(g_schema);
    int lato = g_rng.get_int(2) ? 1 : -1;
    for (int tentativo = 0; tentativo < 2; ++tentativo)
    {
        bn::fixed x = g_dog->chr_x + bn::fixed(lato * BLINK_DIST);
        if (x > 16 && x < mappa.map_w - 16 && !is_solid_at(x, g_dog->chr_y, g_schema))
        {
            chr_x = x;
            chr_y = g_dog->chr_y;
            chr_vy = ZERO;
            break;
        }
        lato = -lato;
    }

    invulnerability = 0;
    face_dog();
    attack_cd = 20;      // spara poco dopo essere riapparso
    fase = 0;
    jump_cd = BLINK_COOLDOWN;
}

// fase: 0 = dorme, 1 = sveglio (timer = frame passati con dog lontano)
void enemy::move_sleeper()
{
    if (fase == 0)
    {
        chr_accx = 0;
        chr_vx = 0;
        if (attack_cd < 2)
            attack_cd = 2;   // addormentato non spara

        if (dist_to_dog() < SLEEP_WAKE_RANGE && disty_to_dog() < SLEEP_WAKE_RANGE)
        {
            fase = 1;
            jump_cd = 0;
            face_dog();
            chr_vy = ENEMY_SMALL_JUMP_VY;   // saltello di sorpresa
            onGround = false;
        }
        return;
    }

    face_dog();

    if (dist_to_dog() > SLEEP_LOSE_RANGE)
    {
        if (++jump_cd > SLEEP_LOSE_TICKS)
        {
            fase = 0;
            jump_cd = 0;
            chr_accx = 0;
            return;
        }
    }
    else
        jump_cd = 0;

    if (dist_to_dog() < ENEMY_CHASE_RANGE)
    {
        chr_accx = 0;
        return;
    }

    walk_towards(dir, bn::fixed(0.15));
    if (muro_lato == dir && onGround)
        chr_vy = BIG_JUMP_VY;
}

void enemy::update_attack()
{
    if (attack_cd > 0) { attack_cd--; return; }
    if (tipo == MOVE_RAT) return;   // il topo spara solo da move_rat(), quando è bloccato durante l'inseguimento
    if (!(attributo & (ATTR_PROJ_MASK | ATTR_MELEE | ATTR_BASH))) return;

    bn::fixed dist2dog = dist_to_dog();
    if (dist2dog.integer() > HALF_SCREEN_W)return;
    bn::fixed disty2dog = disty_to_dog();
    if (disty2dog.integer() > HALF_SCREEN_H)return;

    if (!dog_in_sight() && has(ATTR_BASH)) {
        max_vx = BASH_MAX_VX_REST;
        return;
    }

    // per MOVE_MELEE attacca solo quando è in range
    if (tipo == MOVE_MELEE && dist2dog > (has(ATTR_BASH) ? ENEMY_CHASE_RANGE : ENEMY_MELEE_RANGE)) return;

    currentAction = ACTION_ATTACK;
    face_dog();

    if (has(ATTR_BASH)) {
        max_vx = BASH_MAX_VX_ATTACK;
    }
    else if (has(ATTR_MELEE)) {
        melee();
    }
    else {
        fire(pick_projectile());
    }
    attack_cd = (tipo == MOVE_TURRET) ? enemy_config::TURRET_FIRE_PERIOD : ENEMY_ATTACK_PERIOD;
}

void enemy::takeDamage(int damage) {
    if (is_dead()) return;
    life -= damage;
    if (life <= 0) {
        die(-dir);
    }
    g_healthbar->show(this);
}

void enemy::beHitByBark(int _dir, bn::fixed power)
{
    const bool vulnerabile = invulnerability == 0;
    int damage = (BAU_DAMAGE + power.multiplication(BAU_DAMAGE)).integer();

    if (tipo == MOVE_TURRET)
    {
        if (vulnerabile) { takeDamage(damage); invulnerability = 30; }
        return;
    }

    chr_vy = ENEMY_MEDIUM_JUMP_VY - power.multiplication(bn::fixed(1.5));
    chr_vx = (SMALL_VX_R + power.multiplication(SMALL_VX_R)).multiplication(_dir);
    chr_accx = bn::fixed(0);
    currentAction = ACTION_STUN;
    ticks2action = 60;
    if (vulnerabile) takeDamage(damage);
}

void enemy::beHitByDog(int danno)
{
    if (tipo == MOVE_TURRET) return;
    if (invulnerability > 0) return;   // già colpito: niente nuovo impulso

    chr_vy = ENEMY_MEDIUM_JUMP_VY;
    chr_vx = (g_dog->chr_x < chr_x) ? SMALL_VX_R : SMALL_VX_L;
    chr_accx = bn::fixed(0);

    currentAction = ACTION_STUN;
    ticks2action = invulnerability = 60;

    takeDamage(danno);
    g_healthbar->show(this);
}

void enemy::beHitByShockwave(int _dir)
{
    const bool vulnerabile = invulnerability == 0;
    if (tipo == MOVE_TURRET)
    {
        if (vulnerabile) { takeDamage(5); invulnerability = ONDA_URTO_STUN_TICKS; }
        return;
    }
    chr_vy = ENEMY_MEDIUM_JUMP_VY;
    chr_vx = SMALL_VX_R.multiplication(bn::fixed(_dir));
    chr_accx = bn::fixed(0);
    currentAction = ACTION_STUN;
    ticks2action = ONDA_URTO_STUN_TICKS;
    if (vulnerabile) { invulnerability = ONDA_URTO_STUN_TICKS; takeDamage(5); }
}

void enemy::beHitByCassa(int damage)
{
    const bool vulnerabile = invulnerability == 0;
    if (tipo == MOVE_TURRET) { if (vulnerabile) takeDamage(damage); return; }
    chr_vx = ZERO; chr_accx = ZERO;
    currentAction = ACTION_STUN;
    ticks2action = 60;
    if (vulnerabile) takeDamage(damage);
}

void enemy::throw_bomb()
{
    bn::fixed dx = g_dog->chr_x - chr_x;
    if (bn::abs(dx) > SCREEN_W) return;      // cane troppo lontano

    dir = (dx > 0) ? DIR_RIGHT : DIR_LEFT;
    bn::fixed vx = cap(dx.division(70), bn::fixed(2.5));

    bomb_def def = { BOMB_BOMB, chr_x + bn::fixed(8).multiplication(dir),
        chr_y - 4, vx, bn::fixed(-4.0), false, false,
        BOMB_MAX_BOUNCES, BOMB_TILE_INDEX, ZERO };
    spawn_bomb(def);
}

void enemy::throw_shell()
{
    bn::fixed dx = g_dog->chr_x - chr_x;
    if (bn::abs(dx) > SCREEN_W) return;      // cane troppo lontano

    static constexpr int SHELL_FLIGHT_TIME = 70;   // tick stimati per l'arco

    dir = (dx > 0) ? DIR_RIGHT : DIR_LEFT;

    bn::fixed vx = dx.division(SHELL_FLIGHT_TIME);
    bn::fixed vy = -bn::fixed(0.5).multiplication(GRAVITY).multiplication(SHELL_FLIGHT_TIME);

    bomb_def def = { BOMB_BOMB, chr_x, chr_y - 4, vx, vy, false, false,
        0, BOMB_TILE_INDEX, ZERO };
    spawn_bomb(def);
}

void enemy::throw_gravity_arrow()
{
    throw_aimed_projectile(BOMB_ARROW, enemy_config::GRAVITY_ARROW_TILE_INDEX,
        /*ignoreGravity=*/false, /*ignoreWalls=*/false,
        enemy_config::ARROW_SPEED);
}

void enemy::throw_arrow()
{
    throw_aimed_projectile(BOMB_ARROW, enemy_config::ARROW_TILE_INDEX,
        /*ignoreGravity=*/true, /*ignoreWalls=*/false,
        enemy_config::ARROW_SPEED);
}

void enemy::throw_mina()
{
    throw_aimed_projectile(BOMB_MINA, enemy_config::MINA_TILE_INDEX,
        /*ignoreGravity=*/false, /*ignoreWalls=*/false,
        enemy_config::ARROW_SPEED);
}

void enemy::throw_fireball()
{
    bn::sound_items::fire_lighting.play();
    throw_aimed_projectile(BOMB_FIREBALL, enemy_config::FIREBALL_TILE_INDEX,
        /*ignoreGravity=*/true, /*ignoreWalls=*/true,
        enemy_config::FIREBALL_SPEED);
}

void enemy::throw_bullet() {
    bn::sound_items::fire_lighting.play();
    throw_aimed_projectile(BOMB_BULLET, enemy_config::BULLET_TILE_INDEX,
        /*ignoreGravity=*/true, /*ignoreWalls=*/true,
        enemy_config::BULLET_SPEED);
}


void enemy::throw_fulmine()
{

    bomb_def def;
    def.tipoProjec = BOMB_FULMINE;
    def.x = g_dog->chr_x;
    def.y = g_dog->chr_y - 100;
    def.vx = 0;
    def.vy = bn::fixed(0.0);

    def.ignoreGravity = false;
    def.ignoreWalls = false;
    def.max_bounces = 0;
    def.tileIndex = 11;
    def.angle = 0;

    spawn_bomb(def);

    lampo_start();

    chr_vy = ENEMY_SMALL_JUMP_VY;                          // saltello

}

void enemy::melee()
{
    bn::fixed dx = g_dog->chr_x - chr_x;

    bomb_def def = { BOMB_DAGGER, chr_x + ((dx > 0) ? 12 : -12), chr_y - 8, ZERO, ZERO, true, true, 0, 7, 0 };
    spawn_bomb(def, dir);
}



void enemy::die(int _dir)
{
    if (is_dead()) return;
    vita_residua_ticks = 0;
    currentAction = ACTION_DEAD;
    invulnerability = 0;
    dir = g_dog->chr_x > chr_x ? DIR_LEFT : (g_dog->chr_x < chr_x ? DIR_RIGHT : -_dir);
    chr_accx = ZERO;
    chr_vx = ZERO;
    chr_vy = ZERO;

    actionStand.reset();
    actionWalk.reset();
    sprite = bn::sprite_items::diecloud.create_sprite(
        chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H, BOMB_EXPLOSION_FIRST_TILE);
    sprite->set_bg_priority(1);
    sprite->set_camera(g_camera);
    ticks2action = 0;   // conta i frame dell'esplosione

    if (g_rng.get_int(100) < ENEMY_DROP_CHANCE)
        spawn_drop(chr_x, chr_y - 8);
}

void enemy::update_death()
{
    static constexpr int DEATH_FRAMES = 9;

    int frame = ticks2action / BOMB_EXPLOSION_FRAME_TICKS;
    if (frame >= DEATH_FRAMES)
    {
        distrutto = true;
        sprite->set_visible(false);
        return;
    }

    if (ticks2action % BOMB_EXPLOSION_FRAME_TICKS == 0)   // cambia tile solo quando serve
        sprite->set_tiles(bn::sprite_items::diecloud.tiles_item(), BOMB_EXPLOSION_FIRST_TILE + frame);
    ticks2action++;
}


// Helper
bool enemy::dog_in_sight() const { return dist_to_dog() <= ENEMY_SIGHT_RANGE; }
bn::fixed enemy::dist_to_dog() const { return bn::abs(g_dog->chr_x - chr_x); }
bn::fixed enemy::disty_to_dog() const { return bn::abs(g_dog->chr_y - chr_y); }
void enemy::face_dog() { dir = (g_dog->chr_x > chr_x) ? DIR_RIGHT : DIR_LEFT; }

bool enemy::dog_is_looking_at_me() const
{
    // dog guarda a destra e io sono a destra, o viceversa
    return (g_dog->dir == DIR_RIGHT && chr_x > g_dog->chr_x) ||
        (g_dog->dir == DIR_LEFT && chr_x < g_dog->chr_x);
}

void enemy::walk_towards(int d, bn::fixed accel)
{
    dir = d;
    chr_accx = accel.multiplication(d);
}

// Scudo: chiamato da bau::update() prima di beHitByBark()
bool enemy::blocks_bark(int from_dir) const
{
    // il bau arriva da from_dir (lato dog); para se il nemico guarda verso di lui
    return has(ATTR_SHIELD) && dir == -from_dir && currentAction != ACTION_STUN;
}


// ---------------------------------------------------------------
int32_t enemy::pick_projectile() const
{
    // se più bit sono accesi, scegli a caso tra quelli disponibili
    int32_t avail[5]; int n = 0;
    if (has(ATTR_ARROW))    avail[n++] = ATTR_ARROW;
    if (has(ATTR_BOMB))     avail[n++] = ATTR_BOMB;
    if (has(ATTR_SHELL))    avail[n++] = ATTR_SHELL;
    if (has(ATTR_FIREBALL)) avail[n++] = ATTR_FIREBALL;
    if (has(ATTR_BULLET)) avail[n++] = ATTR_BULLET;
    if (has(ATTR_GRAVITY_ARROW)) avail[n++] = ATTR_GRAVITY_ARROW;
    if (has(ATTR_LIGHTNING)) avail[n++] = ATTR_LIGHTNING;
    return n ? avail[g_rng.get_int(n)] : 0;
}

void enemy::fire(int32_t type)
{
    switch (type) {
    case ATTR_BOMB:
        throw_bomb();
        return;
    case ATTR_SHELL:
        throw_shell();
        return;
    case ATTR_ARROW:
        throw_arrow();
        return;
    case ATTR_GRAVITY_ARROW:
        throw_gravity_arrow();
        return;
    case ATTR_FIREBALL:
        throw_fireball();
        return;
    case ATTR_BULLET:
        throw_bullet();
        return;
    case ATTR_LIGHTNING:
        throw_fulmine();
        return;
    default:
        break;
    }

}

void enemy::move_rat()
{
    const collision_map_info& mappa = get_collision_map(g_schema);

    // Insegue dog solo se lo vede ed è circa alla sua altezza; altrimenti pattuglia.
    // Sotto i 6 px di distanza non cambia direzione, per evitare il jitter quando gli passa sopra.
    bool is_dog_in_sight = dog_in_sight();
    bool insegue = is_dog_in_sight && disty_to_dog() < enemy_config::RAT_CHASE_DY
        && !g_dog->invulnerability;
    int d = dir;
    if (insegue && dist_to_dog() > 6)
        d = (g_dog->chr_x > chr_x) ? DIR_RIGHT : DIR_LEFT;

    bn::fixed x_avanti = chr_x + bn::fixed(10 * d);
    bn::fixed y_sotto = chr_y + box_dim + 2;

    bool muro_o_bordo = (x_avanti <= 0) || (x_avanti >= bn::fixed(mappa.map_w))
        || is_solid_at(x_avanti, chr_y, g_schema);
    bool gradino = onGround && !is_standable_at(x_avanti, y_sotto, g_schema);

    if (muro_o_bordo || gradino)
    {

        if (attack_cd == 0 && is_dog_in_sight && (attributo & ATTR_PROJ_MASK))
        {
            fire(pick_projectile());   // sceglie a caso tra i proiettili attivi
            attack_cd = enemy_config::RAT_FIRE_PERIOD;
        }

        if (insegue)             // non si butta nel vuoto e non sbatte: si ferma e spara (se può)
        {
            dir = d;
            chr_accx = 0;
            return;
        }
        d = -d;                  // in pattuglia: inverte
    }

    walk_towards(d, enemy_config::RAT_ACCEL);
}
