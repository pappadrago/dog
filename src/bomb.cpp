#include "globals.h"
#include "bomb.h"
#include "dog.h"
#include "bn_math.h"
#include "bn_sprite_items_weapons.h"
#include "bn_sprite_items_diecloud.h"
#include "collision.h"
#include <bn_sound_items.h>
#include "bn_sprite_items_small_bullets.h"

bomb::bomb(const bomb_def& def)
{
    tipoProjec = def.tipoProjec;
    chr_x = def.x;
    chr_y = def.y;
    chr_vx = def.vx;
    chr_vy = def.vy;
    max_bounces = def.max_bounces;
    ignoreGravity = def.ignoreGravity;
    ignoreWalls = def.ignoreWalls;

    // --- piccolo ---
// il FULMINE resta sempre grande: la sua animazione usa tile 32x32
    piccolo = def.piccolo && tipoProjec != BOMB_FULMINE;

    box_dim = piccolo ? bn::fixed(4) : bn::fixed(8);
    box_halfdim = piccolo ? bn::fixed(2) : bn::fixed(4);

    if (piccolo)
    {
        int n = def.tileIndex;
        sprite = bn::sprite_items::small_bullets.create_sprite(
            chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H, n);
        actionBullet = bn::create_sprite_animate_action_forever(
            *sprite, 4, bn::sprite_items::small_bullets.tiles_item(), n+0, n+1, n+2, n+3);        
        // actionExplode viene creata in explode(): serve uno sprite 16x16 nuovo,
        // perché la forma di uno sprite non si cambia con set_tiles()
    }
    else if (tipoProjec == BOMB_MINA || tipoProjec == BOMB_BOMB || tipoProjec == BOMB_FULMINE) {
        sprite = bn::sprite_items::diecloud.create_sprite(chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H, 0);
        actionExplode = bn::create_sprite_animate_action_once(
            *sprite, BOMB_EXPLOSION_FRAME_TICKS, bn::sprite_items::diecloud.tiles_item(),
            BOMB_EXPLOSION_FIRST_TILE + 0, BOMB_EXPLOSION_FIRST_TILE + 1,
            BOMB_EXPLOSION_FIRST_TILE + 2, BOMB_EXPLOSION_FIRST_TILE + 3,
            BOMB_EXPLOSION_FIRST_TILE + 4, BOMB_EXPLOSION_FIRST_TILE + 5,
            BOMB_EXPLOSION_FIRST_TILE + 6, BOMB_EXPLOSION_FIRST_TILE + 7,
            BOMB_EXPLOSION_FIRST_TILE + 8);

    }
    else {
        sprite = bn::sprite_items::weapons.create_sprite(chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H, def.tileIndex);
        actionExplode = bn::create_sprite_animate_action_once(
            *sprite, 1, bn::sprite_items::weapons.tiles_item(), 32, 33, 34, 35);
    }
    if (tipoProjec == BOMB_ORB)
    {
        // niente rotazione né flip: lo sprite è rotondo e così non si usa una matrice affine
    }
    else if (def.angle != 0)
        sprite->set_rotation_angle_safe(def.angle);
    else if (tipoProjec != BOMB_BOMB)
        sprite->set_horizontal_flip(chr_vx < 0);
    sprite->set_bg_priority(tipoProjec == BOMB_BOMB ? 1 : 0);
    sprite->set_camera(g_camera);

    if (tipoProjec == BOMB_FULMINE)
    {
        int B = 18;
        actionFulmine = bn::create_sprite_animate_action_once(
            *sprite, BOMB_EXPLOSION_FRAME_TICKS, bn::sprite_items::diecloud.tiles_item(), B + 0, B + 1, B + 2, B + 1);
        B = 36;
        actionThunder = bn::create_sprite_animate_action_once(
            *sprite, BOMB_EXPLOSION_FRAME_TICKS, bn::sprite_items::diecloud.tiles_item(), B + 0, B + 1, B + 2, B + 3, B + 4, B + 5, B + 6);
    }

    if (tipoProjec == BOMB_BULLET) {

        actionBullet = bn::create_sprite_animate_action_forever(
            *sprite, 4, bn::sprite_items::weapons.tiles_item(), 12, 13, 14, 15);

        actionStartBullet = bn::create_sprite_animate_action_once(
            *sprite, 1, bn::sprite_items::weapons.tiles_item(), 28, 29, 30, 31);

    }

    if (tipoProjec == BOMB_FULMINE)
        max_fall = bn::fixed(2.0);
}

bomb* spawn_bomb(const bomb_def& def, int direction)
{
    if (!g_bombs || g_bombs->full())
        return nullptr;

    bomb* projectile = new bomb(def);
    if (direction != 0)
        projectile->dir = direction;
    g_bombs->push_back(projectile);
    return projectile;
}

namespace bomb_config {
    constexpr bn::fixed GROUND_BOUNCE_DAMPING = bn::fixed(0.75); // energia persa al rimbalzo al suolo
    constexpr bn::fixed WALL_BOUNCE_DAMPING = bn::fixed(0.5);  // energia persa al rimbalzo laterale
    constexpr int         DOG_INVULNERABILITY = 60;             // frame di i-frames dopo un colpo
    constexpr int         DOG_DAMAGE = 3;              // danno base della bomba
    constexpr int         FUSE_BLINK_TICKS = 30;             // soglia "miccia accesa"
}

void bomb::hide_and_finish()
{

    sprite->set_visible(false);
    sprite->remove_affine_mat();

    finished = true;
}

void bomb::explode()
{
    exploded = true;
    if (piccolo)
        screen_shake(GROUND_POUND_SHAKE_TICKS / 2, 1);
    else
        screen_shake(GROUND_POUND_SHAKE_TICKS, GROUND_POUND_SHAKE_AMP);
    chr_vx = chr_vy = ZERO;

    if (piccolo)
    {
        // l'animazione tiene una copia dello sprite 8x8: va azzerata prima di sostituirlo
        actionExplode.reset();
        actionBullet.reset();
        sprite->remove_affine_mat();
        sprite = bn::sprite_items::weapons.create_sprite(
            chr_x - HALF_SCREEN_W, chr_y - HALF_SCREEN_H, BOMB_SMALL_EXPLOSION_FIRST_TILE);
        sprite->set_bg_priority(0);
        sprite->set_camera(g_camera);
        const int T = BOMB_SMALL_EXPLOSION_FIRST_TILE;
        actionExplode = bn::create_sprite_animate_action_once(
            *sprite, BOMB_EXPLOSION_FRAME_TICKS, bn::sprite_items::weapons.tiles_item(),
            T + 0, T + 1, T + 2, T + 3, T + 4);
    }

    sprite->set_visible(true);
    if (actionExplode) actionExplode->reset();
    if (actionThunder) actionThunder->reset();
    if (actionFulmine) actionFulmine->reset();
    bn::sound_items::bomb.play();
}
void bomb::update_explosion()
{
    if (tipoProjec == BOMB_FULMINE)
    {
        if (!actionThunder->done()) {
            actionThunder->update();
        }

        if (actionThunder->done())
        {
            sprite->set_visible(false);
            finished = true;
            return;
        }

    }
    else {
        if (!actionExplode->done()) {
            actionExplode->update();
        }

        if (actionExplode->done())
        {
            sprite->set_visible(false);
            finished = true;
            return;
        }

    }

    // Danno al cane
    if (g_dog->invulnerability == 0)
    {
        const int raggio = piccolo ? BOMB_SMALL_EXPLOSION_RADIUS : BOMB_EXPLOSION_RADIUS;
        bn::fixed dx = g_dog->chr_x - chr_x;
        bn::fixed dy = (g_dog->chr_y + 6) - chr_y;

        if (bn::abs(dx) < raggio + 8 &&
            bn::abs(dy) < raggio + 13)
        {
            g_dog->dog_damage_and_jump(danno(15), dx < 0);
        }
    }

}
