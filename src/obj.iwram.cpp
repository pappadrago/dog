#include "obj.h"
#include "globals.h"
#include "dog.h"
#include "bau.h"
#include "enemy.h"
#include "collision.h"
#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_random.h"
#include "bn_sound_items.h"
#include "bn_log.h"
#include "schemi.h"


#define TILE_VUOTA  0
#define TILE_SOLIDA 1
#define TILE_SEMITR 2


BN_CODE_IWRAM void live_obj::apply_friction()
{
        if (chr_vx == ZERO)
        return;
    bn::fixed ground_friction = GROUND_FRICTION;
    if (onGround)
    {
        int tile_x = chr_x.integer() >> 4;
        int tile_y = (chr_y + box_dim - 1).integer() >> 4;
        if (const ground_friction_def* friction = get_ground_friction_override(g_schema, tile_x, tile_y))
            ground_friction = friction->friction;
    }

    if (chr_vx > ZERO) {
        chr_vx -= onGround ? ground_friction : AIR_FRICTION;
        if (chr_vx < ZERO) chr_vx = ZERO;
    }
    else if (chr_vx < ZERO) {
        chr_vx += onGround ? ground_friction : AIR_FRICTION;
        if (chr_vx > ZERO) chr_vx = ZERO;
    }
    if (bn::abs(chr_vx) < bn::fixed(0.01)) {
        chr_vx = ZERO;
    }
}

BN_CODE_IWRAM void live_obj::apply_gravity()
{
    const collision_map_info& map = get_collision_map(g_schema);

    chr_y_precedente = chr_y;
    atterrato_ora = false;
    testata_ora = false;
    chr_vy += GRAVITY;
    onGround = false;
    if (chr_vy > max_fall)
        chr_vy = max_fall;
    chr_y += chr_vy;

    if (chr_y > map.map_h + 64) {
        life = 0;
    }

    const int cx = chr_x.integer();
    const int bh = box_halfdim.integer();

    int tx1 = (cx + bh) >> 4;
    int tx2 = (cx - bh) >> 4;

    if (tx1 < 0) tx1 = 0;
    else if (tx1 > map.columns - 1) tx1 = map.columns - 1;
    if (tx2 < 0) tx2 = 0;
    else if (tx2 > map.columns - 1) tx2 = map.columns - 1;

    const bool falling = chr_vy > 0;

    // Vertical probe: feet while falling, head while rising.
    int ty = (chr_y + (falling ? box_dim : -box_dim)).integer() >> 4;
    if (ty < 0) ty = 0;
    else if (ty > map.rows - 1) ty = map.rows - 1;

    const int row = ty * map.columns;
    const uint8_t tile1 = map.data[row + tx1];
    const uint8_t tile2 = map.data[row + tx2];

    bool solido = (tile1 == TILE_SOLIDA || tile2 == TILE_SOLIDA);

    // One-way (2): solida solo se sto cadendo e i piedi, al frame precedente,
    // stavano sopra il bordo superiore della tile
    if (!solido && falling && (tile1 == TILE_SEMITR || tile2 == TILE_SEMITR))
    {
        bn::fixed piedi_prima = (chr_y - chr_vy) + box_dim;
        if (piedi_prima <= bn::fixed(ty << 4))
            solido = true;
    }

    if (solido)
    {
        if (falling)
        {
            chr_y = bn::fixed(ty << 4) - box_dim;
            onGround = true;
            atterrato_ora = true;
            velocita_atterraggio = chr_vy;
        }
        else
        {
            chr_y = bn::fixed((ty << 4) + 16) + box_halfdim;
            testata_ora = true;
        }

        if (chr_vy != 0)
            salto_in_corso = false;
        chr_vy = ZERO;
    }
}

BN_CODE_IWRAM void live_obj::apply_map() {
    // check se sbatto contro muro a sx o dx
    const collision_map_info& map = get_collision_map(g_schema);
    {
        int tx = (chr_x.integer() + (chr_vx > 0 ? box_halfdim.integer() : -box_halfdim.integer())) >> 4;

        if (tx < 0) tx = 0;
        if (tx > map.columns - 1) tx = map.columns - 1;

        int ty1 = ((chr_y).integer() + box_halfdim.integer()) >> 4;
        int ty2 = ((chr_y).integer() - 0) >> 4;

        if (ty1 < 0) ty1 = 0;
        if (ty1 > map.rows - 1) ty1 = map.rows - 1;
        if (ty2 < 0) ty2 = 0;
        if (ty2 > map.rows - 1) ty2 = map.rows - 1;

        uint8_t tile_side1 = map.data[ty1 * map.columns + tx];
        uint8_t tile_side2 = map.data[ty2 * map.columns + tx];
        if ((tile_side1 == TILE_SOLIDA || tile_side2 == TILE_SOLIDA))
        {
            chr_x -= chr_vx;
            chr_vx = ZERO;
        }
    }


    if (chr_x <= 0) { chr_x = chr_vx = chr_accx = ZERO; }
    if (chr_x >= bn::fixed(map.columns << 4)) { chr_x = bn::fixed(map.columns << 4);chr_vx = chr_accx = ZERO; }

    if (chr_x <= 0) { chr_x = chr_vx = chr_accx = ZERO; }
    if (chr_x >= bn::fixed(map.columns << 4)) { chr_x = bn::fixed(map.columns << 4); chr_vx = ZERO; chr_accx = ZERO; }

    // Rileva un muro adiacente indipendentemente dalla direzione di marcia: serve al wall jump,
    // che deve valere anche restando fermi contro il muro, non solo premendo verso di esso.
    muro_lato = 0;
    {
        int cx = chr_x.integer();
        int bh = box_halfdim.integer();
        int margine = bh + 2;   // tolleranza: il resting point reale non è sempre perfettamente a contatto

        int txd = (cx + margine) >> 4;
        int txs = (cx - margine) >> 4;
        if (txd < 0) txd = 0;
        if (txd > map.columns - 1) txd = map.columns - 1;
        if (txs < 0) txs = 0;
        if (txs > map.columns - 1) txs = map.columns - 1;

        int ty1 = (chr_y.integer() + bh) >> 4;
        int ty2 = (chr_y.integer() - 0) >> 4;
        if (ty1 < 0) ty1 = 0;
        if (ty1 > map.rows - 1) ty1 = map.rows - 1;
        if (ty2 < 0) ty2 = 0;
        if (ty2 > map.rows - 1) ty2 = map.rows - 1;

        bool muro_destra = map.data[ty1 * map.columns + txd] == TILE_SOLIDA || map.data[ty2 * map.columns + txd] == TILE_SOLIDA;
        bool muro_sinistra = map.data[ty1 * map.columns + txs] == TILE_SOLIDA || map.data[ty2 * map.columns + txs] == TILE_SOLIDA;

        if (muro_destra)        muro_lato = DIR_RIGHT;
        else if (muro_sinistra) muro_lato = DIR_LEFT;

    }
}



BN_CODE_IWRAM bool is_solid_at(bn::fixed x, bn::fixed y, int schema)
{
    const collision_map_info& map = get_collision_map(schema);

    if (x < 0 || y < 0)
        return true;

    int tx = x.integer() >> 4;
    int ty = y.integer() >> 4;

    if (tx >= map.columns || ty >= map.rows)
        return true;

    return map.data[ty * map.columns + tx] == 1;
}

BN_CODE_IWRAM bool is_standable_at(bn::fixed x, bn::fixed y, int schema)
{
    const collision_map_info& map = get_collision_map(schema);
    if (x < 0 || y < 0) return true;
    int tx = x.integer() >> 4;
    int ty = y.integer() >> 4;
    if (tx >= map.columns || ty >= map.rows) return true;
    return map.data[ty * map.columns + tx] != 0;
}


BN_CODE_IWRAM void live_obj::apply_wind()
{
    if(g_wind_x == ZERO || wind_factor == ZERO) return;

    bn::fixed w = g_wind_x.multiplication(wind_factor);
    if(onGround) w = w.multiplication(bn::fixed(0.5));   // a terra il vento pesa meno

    bn::fixed next = chr_x + w;
    bn::fixed edge = next + (w > 0 ? box_halfdim : -box_halfdim);

    // stessi due punti di controllo di apply_map(): metà corpo e piedi
    if(is_solid_at(edge, chr_y, g_schema) ||
       is_solid_at(edge, chr_y + box_halfdim, g_schema))
        return;   // il muro blocca il vento

    chr_x = next;
}