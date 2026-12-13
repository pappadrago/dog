#include "snake.h"
#include "bomb.h"
#include "enemy.h"
#include "globals.h"
#include "dog.h"
#include "collision.h"
#include "healthbar.h"
#include "obj.h"
#include "schemi.h"
#include "lampo.h"
#include "bn_math.h"
#include "bn_sound_items.h"
#include "bn_sprite_item.h"
#include "bn_sprite_items_enemies2.h"
#include "bn_sprite_items_diecloud.h"

// ---------------------------------------------------------------
// TILESET: aggiungi qui una riga per ogni aspetto nuovo, poi usane l'indice
// in snake_def::tileset. Gli sprite devono essere 16x16.
// testa_attacco: tile della testa mostrata per un attimo dopo ogni attacco
//                (SNAKE_TILE_NESSUNO = non usata)
// ---------------------------------------------------------------
#define SNAKE_TILE_NESSUNO 255

struct snake_tileset
{
    const bn::sprite_item* sheet;
    uint8_t testa, corpo_a, corpo_b, coda;
    uint8_t testa_attacco;
};

static const snake_tileset TILESETS[] =
{
    // 0 = default (comportamento originale)
    { &bn::sprite_items::enemies2, 12, 13, 14, 15, SNAKE_TILE_NESSUNO },
    { &bn::sprite_items::enemies2, 16, 17, 18, 17, SNAKE_TILE_NESSUNO },
    // 1 = esempio: sostituisci con gli indici reali che prepari nel file grafico
    // { &bn::sprite_items::enemies2, 16, 17, 18, 19, 20 },
};
static constexpr int NUM_TILESETS = sizeof(TILESETS) / sizeof(TILESETS[0]);

static constexpr int ATTACCO_TESTA_TICKS = 12;   // durata della tile "testa_attacco"

// Valori per i proiettili (come enemy_config / boss)
static constexpr bn::fixed MINA_SPEED     = bn::fixed(1.5);
static constexpr int       MINA_TILE      = 23;
static constexpr bn::fixed ONDE_SPEED     = bn::fixed(2);
static constexpr int       ANELLO_ORB     = 6;
static constexpr int       ANELLO_ROTAZ   = 20;   // gradi di rotazione tra un anello e il successivo
static constexpr int       FULMINE_ALTEZZA = 100;

static constexpr bn::fixed SOGLIA_DIR     = bn::fixed(0.05);
static constexpr int       SEGMENT_DEATH_FRAME_TICKS = 3;
static constexpr int       SEGMENT_DEATH_FIRST_TILE = 9;

// --- Modo TERRESTRE: movimento (da tarare) ---
static constexpr bn::fixed ACCEL_MIN         = bn::fixed(0.02);   // dog lontano
static constexpr bn::fixed ACCEL_MAX         = bn::fixed(0.08);   // dog addosso
static constexpr bn::fixed VMAX_MIN          = bn::fixed(1.0);
static constexpr bn::fixed VMAX_MAX          = bn::fixed(2.0);
static constexpr bn::fixed VELOCITA_PARTENZA = bn::fixed(0.3);    // dopo inversione o salto
static constexpr bn::fixed VICINO_RAGGIO     = bn::fixed(96);     // px orizzontali oltre cui dog è "lontano"
static constexpr bn::fixed VICINO_DY         = bn::fixed(48);     // px verticali oltre cui dog è "lontano"

static constexpr int SNAKE_ANTICIPO_PX      = 4;    // sonda il muro a box_halfdim + 4 px davanti
static constexpr int SNAKE_MURO_BASSO_MAX   = 2;    // fino a 2 tile (32 px) salta, oltre inverte
static constexpr int SNAKE_MAX_TENTATIVI    = 3;
static constexpr int SNAKE_PAUSA_INVERSIONE = 12;
static constexpr int SNAKE_DISTANZA_SLEEP   = 280;  // lontano da dog e fermo a terra: niente aggiornamento

// --- Modo TERRESTRE: ondeggiamento (solo visivo) ---
static constexpr bn::fixed ONDA_AMPIEZZA     = bn::fixed(4);    // px verso l'alto
static constexpr bn::fixed ONDA_GRADI_PER_PX = bn::fixed(12);   // lunghezza d'onda = 30 px
static constexpr bn::fixed ONDA_SMORZAMENTO  = bn::fixed(0.5);  // px/frame con cui l'ampiezza insegue il target

static bn::fixed wrap360(bn::fixed a)
{
    while (a >= 360) a -= 360;
    while (a < 0)    a += 360;
    return a;
}

static void orient_segment(bn::sprite_ptr& sprite, bn::fixed dx, bn::fixed dy)
{
    int dx_scaled = (dx * 16).integer();
    int dy_scaled = (dy * 16).integer();
    if (!dx_scaled && !dy_scaled)
        return;

    bool flip = dx_scaled < 0;
    int angle_y = flip ? dy_scaled : -dy_scaled;
    int angle_x = flip ? -dx_scaled : dx_scaled;
    bn::fixed angle = bn::degrees_atan2(angle_y, angle_x);

    sprite.set_horizontal_flip(flip);
    sprite.set_rotation_angle_safe(angle);
}

// Lunghezza approssimata del percorso: serve a tradurre px in gradi di fase
static bn::fixed calcola_perimetro(const snake_def& d)
{
    bn::fixed a(d.semiasse_x), b(d.semiasse_y);
    switch (d.percorso)
    {
    case SNAKE_RETTANGOLO:
    case SNAKE_OTTO:
        return (a + b) * 4;
    default:   // ellisse: pi * (a + b), esatta per il cerchio
        return (a + b).multiplication(bn::fixed(3.14159));
    }
}

// ===============================================================
// ATTACCHI: funzioni di lancio (ox, oy = punto di partenza)
// ===============================================================
namespace
{
    // Mina dritta in orizzontale, nel verso indicato
    bool atk_mina(bn::fixed ox, bn::fixed oy, int verso)
    {
        bomb_def d;
        d.tipoProjec    = BOMB_MINA;
        d.x             = ox + bn::fixed(8 * verso);
        d.y             = oy;
        d.vx            = MINA_SPEED * verso;
        d.vy            = ZERO;
        d.ignoreGravity = false;
        d.ignoreWalls   = false;
        d.max_bounces   = 0;
        d.tileIndex     = MINA_TILE;
        d.angle         = ZERO;   // 0 = niente rotazione, il flip segue il segno di vx
        if (!spawn_bomb(d))
            return false;
        bn::sound_items::fire_lighting.play();
        return true;
    }

    // Proiettile che punta a dog (fireball, freccia)
    bool atk_mirato(uint8_t tipo, uint8_t tile, bool ignora_muri, bn::fixed speed,
                    bn::fixed ox, bn::fixed oy)
    {
        bn::fixed dx = g_dog->chr_x - ox;
        bn::fixed dy = g_dog->chr_y - oy;
        bn::fixed angle = bn::degrees_atan2(dy.integer(), dx.integer());

        bomb_def d;
        d.tipoProjec    = tipo;
        d.x             = ox;
        d.y             = oy;
        d.vx            = bn::degrees_lut_cos_safe(angle).multiplication(speed);
        d.vy            = bn::degrees_lut_sin_safe(angle).multiplication(speed);
        d.ignoreGravity = true;
        d.ignoreWalls   = ignora_muri;
        d.max_bounces   = 0;
        d.tileIndex     = tile;
        d.angle         = -angle;
        if (!spawn_bomb(d))
            return false;
        bn::sound_items::fire_lighting.play();
        return true;
    }

    // Bomba a parabola verso dog, con rimbalzi
    bool atk_bomba(bn::fixed ox, bn::fixed oy, int verso)
    {
        bn::fixed dx = g_dog->chr_x - ox;
        bomb_def d;
        d.tipoProjec    = BOMB_BOMB;
        d.x             = ox + bn::fixed(8 * verso);
        d.y             = oy - 4;
        d.vx            = cap(dx.division(70), bn::fixed(2.5));
        d.vy            = bn::fixed(-4.0);
        d.ignoreGravity = false;
        d.ignoreWalls   = false;
        d.max_bounces   = BOMB_MAX_BOUNCES;
        d.tileIndex     = BOMB_TILE_INDEX;
        d.angle         = ZERO;
        return spawn_bomb(d) != nullptr;
    }

    // Anello di orb ondulanti: gli indici dispari hanno l'onda invertita
    bool atk_anello(bn::fixed ox, bn::fixed oy, int& angolo_base)
    {
        bool almeno_uno = false;
        for (int i = 0; i < ANELLO_ORB; ++i)
        {
            bn::fixed a = bn::fixed((angolo_base + i * 360 / ANELLO_ORB) % 360);

            bomb_def d;
            d.tipoProjec    = BOMB_ORB;
            d.x             = ox;
            d.y             = oy + enemy_config::SPAWN_Y_OFFSET;
            d.vx            = bn::degrees_lut_cos_safe(a).multiplication(enemy_config::FIREBALL_SPEED);
            d.vy            = bn::degrees_lut_sin_safe(a).multiplication(enemy_config::FIREBALL_SPEED);
            d.ignoreGravity = true;
            d.ignoreWalls   = true;
            d.max_bounces   = i & 1;   // 1 = onda invertita
            d.tileIndex     = enemy_config::ORB_TILE_INDEX;
            d.angle         = ZERO;
            if (spawn_bomb(d))
                almeno_uno = true;     // se il pool è pieno, il colpo salta
        }
        angolo_base = (angolo_base + ANELLO_ROTAZ) % 360;
        if (almeno_uno)
            bn::sound_items::fire_lighting.play();
        return almeno_uno;
    }

    // Due onde radenti a destra e a sinistra: dog le schiva saltando
    bool atk_onde(bn::fixed ox, bn::fixed oy)
    {
        bool almeno_uno = false;
        for (int s = -1; s <= 1; s += 2)
        {
            bomb_def d;
            d.tipoProjec    = BOMB_FIREBALL;
            d.x             = ox + bn::fixed(s * 10);
            d.y             = oy + 2;
            d.vx            = ONDE_SPEED * s;
            d.vy            = ZERO;
            d.ignoreGravity = true;
            d.ignoreWalls   = true;
            d.max_bounces   = 0;
            d.tileIndex     = enemy_config::FIREBALL_TILE_INDEX;
            d.angle         = ZERO;
            if (spawn_bomb(d))
                almeno_uno = true;
        }
        if (almeno_uno)
            bn::sound_items::fire_lighting.play();
        return almeno_uno;
    }

    // Fulmine che cade sopra dog
    bool atk_fulmine()
    {
        bomb_def d;
        d.tipoProjec    = BOMB_FULMINE;
        d.x             = g_dog->chr_x;
        d.y             = g_dog->chr_y - FULMINE_ALTEZZA;
        d.vx            = ZERO;
        d.vy            = ZERO;
        d.ignoreGravity = false;
        d.ignoreWalls   = false;
        d.max_bounces   = 0;
        d.tileIndex     = 11;
        d.angle         = ZERO;
        if (!spawn_bomb(d))
            return false;
        lampo_start();
        bn::sound_items::fire_lighting.play();
        return true;
    }
}

// ---------------------------------------------------------------
// Costruzione
// ---------------------------------------------------------------
snake::snake(const snake_def& d) : def(d)
{
    _terrestre = d.modo == SNAKE_MODO_TERRESTRE;
    life = d.life;
    _dying = life <= 0;
    _fire_cd = d.delay;

    _tiles = &TILESETS[d.tileset < NUM_TILESETS ? d.tileset : 0];

    _da_corpo = (d.attacchi & SNAKE_ATK_DA_CORPO) != 0;
    _attacchi = d.attacchi & ~SNAKE_ATK_DA_CORPO;
    if (!_attacchi)
        _attacchi = SNAKE_ATK_MINA;   // default: comportamento originale

    if (_terrestre)
    {
        chr_x = bn::fixed(d.centro_x);
        chr_y = bn::fixed(d.centro_y);
        box_dim = bn::fixed(8);
        box_halfdim = bn::fixed(6);      // < 8: apply_map() lo usa anche in verticale
        dir = d.oraria ? DIR_RIGHT : DIR_LEFT;
        wind_factor = ZERO;

        // scia iniziale: tutti i segmenti impilati sul punto di nascita
        for (int i = 0; i < SNAKE_STORIA_SIZE; ++i)
        {
            _storia_x[i] = d.centro_x;
            _storia_y[i] = d.centro_y;
        }
        _storia_idx = 0;
        calcola_posizioni_scia();
    }
    else
    {
        _perimetro = calcola_perimetro(d);
        _step  = bn::fixed(SNAKE_SPACING_PX * 360).division(_perimetro);
        _delta = bn::fixed(d.velocita_x10 * 36).division(_perimetro);   // (v/10) * 360 / perimetro
        _sgn   = d.oraria ? 1 : -1;
        _fase  = wrap360(bn::fixed(d.fase_iniziale));

        calcola_posizioni_percorso();
        chr_x = _x[0];
        chr_y = _y[0];
    }

    for (int k = 0; k < SNAKE_SEGMENTS; ++k)
    {
        _segment_life[k] = d.life;

        bn::sprite_ptr s = _tiles->sheet->create_sprite(
            _x[k] - HALF_SCREEN_W, _y[k] - HALF_SCREEN_H, tile_segmento(k));
        s.set_camera(g_camera);
        s.set_bg_priority(1);
        s.set_z_order(k == 0 ? 0 : 1);
        _segs.push_back(bn::move(s));
    }
}

// Tile del segmento k secondo il tileset scelto
int snake::tile_segmento(int k) const
{
    if (k == 0)
        return (_attacco_ticks > 0 && _tiles->testa_attacco != SNAKE_TILE_NESSUNO)
            ? _tiles->testa_attacco : _tiles->testa;
    if (k == _segment_count - 1)
        return _tiles->coda;
    return (((_anim >> 3) + k) & 1) ? _tiles->corpo_a : _tiles->corpo_b;
}

// ===============================================================
// MODO PERCORSO (comportamento originale)
// ===============================================================

// Posizione sul percorso per una data fase (gradi 0..360)
void snake::punto(bn::fixed fase, bn::fixed& x, bn::fixed& y) const
{
    bn::fixed a(def.semiasse_x), b(def.semiasse_y);
    bn::fixed cx(def.centro_x),  cy(def.centro_y);

    switch (def.percorso)
    {
    case SNAKE_RETTANGOLO:
    {
        // ascissa curvilinea: velocita' costante anche con lati di lunghezza diversa
        bn::fixed s = fase.multiplication(_perimetro).division(360);
        bn::fixed w = a * 2, h = b * 2;
        if (s < w)        { x = cx - a + s;     y = cy - b; }
        else {
            s -= w;
            if (s < h)    { x = cx + a;         y = cy - b + s; }
            else {
                s -= h;
                if (s < w){ x = cx + a - s;     y = cy + b; }
                else      { x = cx - a;         y = cy + b - (s - w); }
            }
        }
        break;
    }
    case SNAKE_OTTO:
        x = cx + a.multiplication(bn::degrees_lut_sin_safe(fase));
        y = cy + b.multiplication(bn::degrees_lut_sin_safe(wrap360(fase * 2)));
        break;
    default:
        x = cx + a.multiplication(bn::degrees_lut_cos_safe(fase));
        y = cy + b.multiplication(bn::degrees_lut_sin_safe(fase));
        break;
    }
}

// Il percorso e' deterministico: il segmento k sta dove la testa era k*_step gradi fa.
void snake::calcola_posizioni_percorso()
{
    for (int k = 0; k < _segment_count; ++k)
        punto(wrap360(_fase - _step * (k * _sgn)), _x[k], _y[k]);
}

void snake::aggiorna_movimento_percorso()
{
    bn::fixed old_head = _x[0];
    bn::fixed old_tail = _x[_segment_count - 1];

    _fase = wrap360(_fase + _delta * _sgn);
    calcola_posizioni_percorso();
    chr_x = _x[0];
    chr_y = _y[0];

    bn::fixed dh = _x[0] - old_head;
    if (dh > SOGLIA_DIR)       dir = DIR_RIGHT;
    else if (dh < -SOGLIA_DIR) dir = DIR_LEFT;

    bn::fixed dt = _x[_segment_count - 1] - old_tail;
    if (dt > SOGLIA_DIR)       _dir_coda = DIR_RIGHT;
    else if (dt < -SOGLIA_DIR) _dir_coda = DIR_LEFT;
}

// ===============================================================
// MODO TERRESTRE
// ===============================================================

// Scia: il segmento k sta dove la testa era k * SNAKE_RITARDO_TICKS frame fa
void snake::registra_posizione(bn::fixed offset_y)
{
    _storia_idx = (_storia_idx + 1) % SNAKE_STORIA_SIZE;
    _storia_x[_storia_idx] = int16_t(chr_x.round_integer());
    _storia_y[_storia_idx] = int16_t((chr_y + offset_y).round_integer());
}

void snake::calcola_posizioni_scia()
{
    for (int k = 0; k < _segment_count; ++k)
    {
        int i = _storia_idx - k * SNAKE_RITARDO_TICKS;
        if (i < 0)
            i += SNAKE_STORIA_SIZE;
        _x[k] = bn::fixed(int(_storia_x[i]));
        _y[k] = bn::fixed(int(_storia_y[i]));
    }
}

// 0 = dog lontano, 1 = dog addosso
bn::fixed snake::calcola_vicinanza() const
{
    if (bn::abs(g_dog->chr_y - chr_y) > VICINO_DY)
        return ZERO;

    bn::fixed p = bn::fixed(1) - bn::abs(g_dog->chr_x - chr_x).division(VICINO_RAGGIO);
    return capzero(p, bn::fixed(1));
}

// Esamina la colonna di tile davanti alla testa, a partire dalla riga dei piedi.
// Ritorna true se c'è un muro; altezza = tile solide in colonna;
// superabile = basso abbastanza e con spazio libero sopra per scavalcarlo.
bool snake::muro_davanti(int& altezza, bool& superabile) const
{
    bn::fixed xf = chr_x + (box_halfdim + SNAKE_ANTICIPO_PX).multiplication(dir);
    int riga = (chr_y + box_dim - 1).integer() >> 4;   // riga appena sopra il terreno

    altezza = 0;
    while (altezza <= SNAKE_MURO_BASSO_MAX &&
           is_solid_at(xf, bn::fixed((riga - altezza) * 16 + 8), g_schema))
        ++altezza;

    superabile = false;
    if (altezza == 0)
        return false;

    if (altezza <= SNAKE_MURO_BASSO_MAX)
    {
        // la testa è alta 1 tile: serve spazio libero sopra la cima
        superabile = !is_solid_at(xf, bn::fixed((riga - altezza) * 16 + 8), g_schema) &&
                     !is_solid_at(xf, bn::fixed((riga - altezza - 1) * 16 + 8), g_schema);
    }
    return true;
}

void snake::inverti()
{
    dir = -dir;
    chr_vx = ZERO;
    _scavalca = false;
    _tentativi = 0;
    _libero_ticks = 0;
    _pausa = SNAKE_PAUSA_INVERSIONE;
}

// Chiamata solo a terra, quando la testa sta per avanzare
void snake::valuta_muro()
{
    int altezza = 0;
    bool superabile = false;

    if (!muro_davanti(altezza, superabile))
    {
        if (++_libero_ticks >= 30)
        {
            _libero_ticks = 30;
            _tentativi = 0;
        }
        return;
    }

    _libero_ticks = 0;

    if (superabile && _tentativi < SNAKE_MAX_TENTATIVI)
    {
        int riga = (chr_y + box_dim - 1).integer() >> 4;
        _cima_muro = (riga - altezza + 1) * 16;
        chr_vy = (altezza > 1) ? BIG_JUMP_VY : MEDIUM_JUMP_VY;   // ~50 px / ~28 px
        chr_vx = ZERO;
        onGround = false;
        _scavalca = true;
        ++_tentativi;
    }
    else
        inverti();   // muro alto, soffitto basso, bordo mappa o troppi tentativi
}

// Ondeggiamento: sposta solo la posizione registrata nella scia, non la fisica.
// Sempre verso l'alto, così non affonda nel terreno.
bn::fixed snake::aggiorna_ondulazione()
{
    bn::fixed target = (onGround && !_scavalca) ? ONDA_AMPIEZZA : ZERO;
    if (_ampiezza < target)
    {
        _ampiezza += ONDA_SMORZAMENTO;
        if (_ampiezza > target) _ampiezza = target;
    }
    else if (_ampiezza > target)
    {
        _ampiezza -= ONDA_SMORZAMENTO;
        if (_ampiezza < target) _ampiezza = target;
    }

    _fase_onda = wrap360(_fase_onda + bn::abs(chr_vx).multiplication(ONDA_GRADI_PER_PX));

    bn::fixed s = bn::degrees_lut_sin_safe(_fase_onda);   // -1..1
    return -(_ampiezza.multiplication(s + 1)).multiplication(bn::fixed(0.5));
}

void snake::muovi_testa()
{
    const bn::fixed vicinanza = calcola_vicinanza();

    // --- fase di scavalcamento: sale in verticale, poi riparte in orizzontale ---
    if (_scavalca)
    {
        if (chr_y + box_dim < bn::fixed(_cima_muro))
        {
            _scavalca = false;
            chr_vx = VELOCITA_PARTENZA.multiplication(dir);
        }
        else if (chr_vy >= ZERO)
            inverti();   // apice raggiunto (o testata) senza superare la cima
    }

    // --- decisione e movimento orizzontale ---
    if (_pausa > 0)
    {
        --_pausa;
        chr_vx = ZERO;
    }
    else if (_scavalca)
        chr_vx = ZERO;
    else
    {
        if (onGround)
            valuta_muro();   // può avviare un salto o un'inversione

        if (_pausa == 0 && !_scavalca)
        {
            bn::fixed accel = ACCEL_MIN + (ACCEL_MAX - ACCEL_MIN).multiplication(vicinanza);
            bn::fixed vmax  = VMAX_MIN + (VMAX_MAX - VMAX_MIN).multiplication(vicinanza);

            chr_vx += accel.multiplication(dir);
            chr_vx = cap(chr_vx, vmax);

            chr_x += chr_vx;
            apply_map();   // se sbatte azzera chr_vx: valuta_muro() deciderà a terra
        }
        else
            chr_vx = ZERO;
    }

    // --- gravità (apply_gravity azzera life se cade fuori mappa: la gestiamo noi) ---
    int vita = life;
    apply_gravity();
    life = vita;

    if (chr_y > get_collision_map(g_schema).map_h + 32)
        distrutto = true;   // caduto nel vuoto
}

bool snake::aggiorna_movimento_terrestre()
{
    // lontano da dog e fermo a terra: niente fisica né grafica
    if (onGround && !_scavalca && bn::abs(g_dog->chr_x - chr_x) > SNAKE_DISTANZA_SLEEP)
        return false;

    muovi_testa();
    if (distrutto)
        return false;

    registra_posizione(aggiorna_ondulazione());
    calcola_posizioni_scia();
    return true;
}

// La testa segue la velocità reale (la scia si ripiega quando inverte e darebbe un angolo instabile)
void snake::orienta_testa()
{
    bn::sprite_ptr& s = _segs[0];
    s.set_horizontal_flip(dir < 0);

    bn::fixed ax = _scavalca ? ZERO : bn::abs(chr_vx);
    int dx = (ax * 16).integer();
    int dy = (chr_vy * 16).integer();
    if (!dx && !dy)
    {
        s.set_rotation_angle_safe(0);
        return;
    }

    s.set_rotation_angle_safe(bn::degrees_atan2(dir < 0 ? dy : -dy, dx));
}

// ===============================================================
// COMUNE
// ===============================================================
void snake::update()
{
    update_segment_death_animations();

    if (is_dead())
    {
        update_death();
        return;
    }

    if (invulnerability > 0)
        invulnerability--;

    if (_terrestre)
    {
        if (!aggiorna_movimento_terrestre())
            return;
    }
    else
        aggiorna_movimento_percorso();

    if (_attacco_ticks > 0)
        _attacco_ticks--;

    _anim++;
    aggiorna_sprite();

    if (_fire_cd > 0)
        _fire_cd--;
    else if (attacca())
        _fire_cd = def.fireball_period;

    check_dog();
}

void snake::aggiorna_sprite()
{
    bool anima_corpo = (_anim & 7) == 0;
    bool visibile = invulnerability == 0 || (invulnerability % 2);

    for (int k = 0; k < _segment_count; ++k)
    {
        bn::sprite_ptr& s = _segs[k];
        s.set_x(_x[k] - HALF_SCREEN_W);
        s.set_y(_y[k] - HALF_SCREEN_H);
        s.set_visible(visibile);

        if (k == 0 || k == _segment_count - 1 || anima_corpo)
            s.set_tiles(_tiles->sheet->tiles_item(), tile_segmento(k));
    }

    int t = _segment_count - 1;
    if (_terrestre)
    {
        orienta_testa();
        int b = _segment_count > 2 ? 2 : 1;   // baseline più lunga: meno rumore sulla scia
        orient_segment(_segs[t], _x[t - b] - _x[t], _y[t - b] - _y[t]);
    }
    else
    {
        orient_segment(_segs[0], _x[0] - _x[1], _y[0] - _y[1]);
        orient_segment(_segs[t], _x[t - 1] - _x[t], _y[t - 1] - _y[t]);
    }

    for (int k = _segment_count; k < SNAKE_SEGMENTS; ++k)
        _segs[k].set_visible(false);
}

// Sceglie a caso un tipo tra quelli attivi e lo lancia. true = attacco partito.
bool snake::attacca()
{
    // origine: la testa, oppure (SNAKE_ATK_DA_CORPO) un segmento del corpo a caso
    int k = 0;
    if (_da_corpo && _segment_count > 2)
        k = 1 + g_rng.get_int(_segment_count - 2);

    bn::fixed ox = _x[k];
    bn::fixed oy = _y[k];

    if (is_solid_at(ox, oy, g_schema))
        return false;

    if (bn::abs(g_dog->chr_x - ox) > SCREEN_W)   // fuori schermo: non sprecare uno slot
        return false;

    // dalla testa: nel verso di marcia; dal corpo: verso dog
    int verso = (k == 0) ? dir : (g_dog->chr_x > ox ? DIR_RIGHT : DIR_LEFT);

    // scelta casuale tra i bit accesi
    uint16_t disponibili[7];
    int n = 0;
    for (int bit = 0; bit < 7; ++bit)
        if (_attacchi & (1 << bit))
            disponibili[n++] = uint16_t(1 << bit);
    uint16_t scelto = disponibili[g_rng.get_int(n)];

    bool partito = false;
    switch (scelto)
    {
    case SNAKE_ATK_FIREBALL:
        partito = atk_mirato(BOMB_FIREBALL, enemy_config::FIREBALL_TILE_INDEX, true,
                             enemy_config::FIREBALL_SPEED, ox, oy);
        break;
    case SNAKE_ATK_FRECCIA:
        partito = atk_mirato(BOMB_ARROW, enemy_config::ARROW_TILE_INDEX, false,
                             enemy_config::ARROW_SPEED, ox, oy);
        break;
    case SNAKE_ATK_BOMBA:
        partito = atk_bomba(ox, oy, verso);
        break;
    case SNAKE_ATK_ANELLO:
        partito = atk_anello(ox, oy, _angolo_anello);
        break;
    case SNAKE_ATK_ONDE:
        partito = atk_onde(ox, oy);
        break;
    case SNAKE_ATK_FULMINE:
        partito = atk_fulmine();
        break;
    default:   // SNAKE_ATK_MINA
        partito = atk_mina(ox, oy, verso);
        break;
    }

    if (partito)
        _attacco_ticks = ATTACCO_TESTA_TICKS;
    return partito;
}

// Contatto col cane: vale per qualunque segmento ancora vivo
void snake::check_dog()
{
    if (g_dog->invulnerability > 0)
        return;

    obj segment;
    for (int k = 0; k < _segment_count; ++k)
    {
        segment.chr_x = _x[k];
        segment.chr_y = _y[k];
        if (check_collision_16(segment))
        {
            g_dog->dog_damage_and_jump(contact_damage, g_dog->chr_x < _x[k]);
            return;
        }
    }
}

int snake::overlapping_segment(bn::fixed x, bn::fixed y, bn::fixed reach) const
{
    int first = _segment_count > 2 ? 1 : 0;
    int last = _segment_count > 2 ? _segment_count - 1 : _segment_count;
    int closest = -1;
    bn::fixed closest_distance = bn::fixed(32767);

    for (int k = first; k < last; ++k)
    {
        if (bn::abs(_x[k] - x) < reach && bn::abs(_y[k] - y) < reach)
        {
            bn::fixed distance = bn::abs(_x[k] - x) + bn::abs(_y[k] - y);
            if (closest < 0 || distance < closest_distance)
            {
                closest = k;
                closest_distance = distance;
            }
        }
    }

    return closest;
}

void snake::take_damage(int damage, int segment_index)
{
    if (is_dead())
        return;

    if (damage < 1 || segment_index < 0 || segment_index >= _segment_count)
        return;

    if (_segment_count > 2 && (segment_index == 0 || segment_index == _segment_count - 1))
        return;

    _segment_life[segment_index] -= damage;
    if (_segment_life[segment_index] < 0)
        _segment_life[segment_index] = 0;

    life = _segment_life[segment_index];
    g_healthbar->show(this);

    if (_segment_life[segment_index] == 0)
    {
        if (segment_index == 0 || segment_index == _segment_count - 1)
        {
            _dying = true;
            life = 0;
            _death_ticks = _segment_count * 4;
            invulnerability = 0;
            screen_shake(GROUND_POUND_SHAKE_TICKS, GROUND_POUND_SHAKE_AMP);
        }
        else
        {
            int effect_index = _segment_count - 1;
            bn::sprite_ptr effect = bn::sprite_items::diecloud.create_sprite(
                _x[segment_index] - HALF_SCREEN_W, _y[segment_index] - HALF_SCREEN_H,
                SEGMENT_DEATH_FIRST_TILE);
            effect.set_camera(g_camera);
            effect.set_bg_priority(1);
            effect.set_z_order(0);
            _death_sprites[effect_index] = bn::move(effect);
            _death_animations[effect_index] = bn::create_sprite_animate_action_once(
                *_death_sprites[effect_index], SEGMENT_DEATH_FRAME_TICKS,
                bn::sprite_items::diecloud.tiles_item(),
                SEGMENT_DEATH_FIRST_TILE + 0, SEGMENT_DEATH_FIRST_TILE + 1,
                SEGMENT_DEATH_FIRST_TILE + 2, SEGMENT_DEATH_FIRST_TILE + 3,
                SEGMENT_DEATH_FIRST_TILE + 4, SEGMENT_DEATH_FIRST_TILE + 5,
                SEGMENT_DEATH_FIRST_TILE + 6, SEGMENT_DEATH_FIRST_TILE + 7,
                SEGMENT_DEATH_FIRST_TILE + 8);

            for (int k = segment_index; k < _segment_count - 1; ++k)
                _segment_life[k] = _segment_life[k + 1];

            --_segment_count;
            _segs[_segment_count].set_visible(false);
        }
    }
}

void snake::be_hit_by_bark(bn::fixed power, int segment_index)
{
    int damage = (BAU_DAMAGE + power.multiplication(bn::fixed(BAU_DAMAGE))).integer();
    take_damage(damage, segment_index);
    invulnerability = 30;   // bau::update() lo sovrascrive con la durata del bau per evitare colpi multipli
}

void snake::update_segment_death_animations()
{
    for (int k = 0; k < SNAKE_SEGMENTS; ++k)
    {
        if (!_death_animations[k])
            continue;

        bn::sprite_animate_action<9>& animation = *_death_animations[k];
        if (animation.done())
        {
            _death_sprites[k]->set_visible(false);
            _death_animations[k].reset();
            _death_sprites[k].reset();
        }
        else
            animation.update();
    }
}

// Morte: i segmenti spariscono uno alla volta dalla coda verso la testa
void snake::update_death()
{
    if (_death_ticks > 0)
        _death_ticks--;

    int vivi = (_death_ticks + 3) / 4;
    for (int k = 0; k < SNAKE_SEGMENTS; ++k)
        _segs[k].set_visible(k < _segment_count && k < vivi);

    if (_death_ticks == 0)
    {
        bool animations_pending = false;
        for (const auto& animation : _death_animations)
            animations_pending = animations_pending || bool(animation);

        distrutto = !animations_pending;
    }
}