#pragma once

#include "bn_optional.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_animate_actions.h"
#include "bn_fixed.h"
#include "game_constants.h"
#include "obj.h"

class ball;
class bau;
class dog;


// ---------- TIPO = movimento ----------
enum enemy_tipo : uint8_t
{
    MOVE_STATIC = 0,       // fermo
    MOVE_STATIC_JUMP,      // fermo, salta ogni tanto
    MOVE_PATROL,           // avanti/indietro entro patrol_range da home_x
    MOVE_CHASE,            // insegue sempre dog (entro sight_range)
    MOVE_CHASE_SHY,        // insegue solo se dog NON lo guarda
    MOVE_MELEE,            // si avvicina fino a melee_range, poi si ferma e attacca
    MOVE_GHOST,            // si avvicina passando attraverso i muri
    MOVE_GHOST_SHY,         // si avvicina passando attraverso i muri solo se dog NON lo guarda
    MOVE_TURRET,        // fermo, spara proiettili a intervalli regolari
    MOVE_HOPPER,        // salta a ripetizione verso dog
    MOVE_KITER,         // mantiene la distanza da dog
    MOVE_AMBUSH,        // fermo finché dog non è vicino, poi balza
    MOVE_FLYER,         // (già presente)
    MOVE_DASHER,        // pattuglia, avvisa e scatta in linea retta
    MOVE_BOUNCER,       // rimbalza di continuo
    MOVE_BLINKER,       // scompare e ricompare vicino a dog
    MOVE_SLEEPER,        // dorme finché dog non è vicino    
    MOVE_RAT            // pattuglia veloce, insegue dog se è alla sua altezza, solo danno da contatto
};

// ---------- ATTRIBUTO = bitmask attacco/difese ----------
enum enemy_attr : int32_t
{
    ATTR_NONE = 0,
    ATTR_CONTACT = 1 << 0,   // danno per scontro fisico (nessuna arma)
    ATTR_MELEE = 1 << 1,   // arma a mano (spada che ruota)
    ATTR_ARROW = 1 << 2,   // proiettile dritto, non rimbalza, muore sul muro
    ATTR_BOMB = 1 << 3,   // parabola + gravità + N rimbalzi + esplosione
    ATTR_SHELL = 1 << 4,   // scivola a terra, rimbalza sui muri
    ATTR_FIREBALL = 1 << 5,   // rimbalza sul pavimento, non sui muri
    ATTR_AIM = 1 << 6,   // modificatore: mira a dog (altrimenti dritto)
    ATTR_SHIELD = 1 << 7,   // para il bau se frontale
    ATTR_SUMMON = 1 << 8,
    ATTR_RESPAWN = 1 << 9,
    ATTR_PATROL = 1 << 10,
    ATTR_BASH = 1 << 11,
    ATTR_GRAVITY_ARROW = 1 << 12,
    ATTR_MINA = 1 << 13,
    ATTR_LIGHTNING = 1 << 14,
    ATTR_BULLET = 1 << 15,
    ATTR_PROJ_MASK = ATTR_ARROW | ATTR_GRAVITY_ARROW | ATTR_BOMB | ATTR_SHELL | ATTR_FIREBALL | ATTR_MINA | ATTR_BULLET | ATTR_LIGHTNING,   // maschera per proiettili
    // bit 15 = segno di int16_t: usa solo bit 0..14
};

#define WEAPON_FLICK_TIME 25

#define ACTION_STAND 0
#define ACTION_MOVE 1
#define ACTION_ATTACK 2
#define ACTION_STUN 3
#define ACTION_DEAD 4

#define MELEE_NONE     0
#define MELEE_WINDUP   1
#define MELEE_ACTIVE   2
#define MELEE_RECOVERY 3


#define BASH_MAX_VX_REST bn::fixed(0.75)
#define BASH_MAX_VX_ATTACK bn::fixed(2.0)


// Definizione statica di un nemico posizionato in uno schema.
// Le tabelle per schema stanno in <schema>_enemies.h (es. s1_enemies.h)
#define ENEMY_TILE_RANDOM 255   // valore di default: sceglie una tile a caso (comportamento vecchio)

struct enemy_def
{
    uint8_t  tipo;
    uint16_t attributo;
    int16_t  x;
    int16_t  y;
    uint16_t delay;
    uint8_t  tile = ENEMY_TILE_RANDOM;   // tile base dello sprite nella sheet enemies
};

class enemy : public live_obj
{
public:
    bn::optional<bn::sprite_animate_action<8>> actionStand;
    bn::optional<bn::sprite_animate_action<8>> actionWalk;
    void throw_bomb();
    void throw_shell();   // variante mortaio: arco alto, esplode al primo impatto
    void throw_arrow();
    void throw_mina();
    void throw_gravity_arrow();
    void throw_fireball();
    void throw_bullet();
    void throw_fulmine();
    void melee();

    uint16_t attributo = 0;
    uint8_t  tipo = 0;
    uint8_t  currentAction;
    bool     distrutto = false;
    uint16_t attack_cd = 0;
    int16_t vita_residua_ticks = -1;   // era int: il massimo è 600
    const enemy_def* def_origine = nullptr;   // != nullptr: nemico di tabella, rinasce dopo l'eliminazione
    int contact_damage = 1;   // danno a dog per contatto fisico

    __extension__ union
    {
        struct   // tutti i pattern tranne FLYER
        {
            uint16_t jump_cd;   // timer/cooldown generico
            uint8_t  fase;      // stato: AMBUSH, DASHER, BLINKER, SLEEPER
        };
        struct   // FLYER
        {
            uint16_t flyer_fase;     // angolo dell'onda, 0..359
            int16_t  flyer_home_x;
            int16_t  flyer_home_y;
        };
    };

    explicit enemy(const enemy_def& def);

    virtual void update();
    virtual ~enemy() = default;  // distruttore virtual obbligatorio

    void beHitByBark(int _dir, bn::fixed power = 0);
    bool is_intangible() const { return tipo == MOVE_BLINKER && fase == 1; }
    void beHitByDog(int danno = 10);
    void beHitByShockwave(int _dir);   // _dir: direzione in cui il nemico viene spinto (opposta al cane)
    void beHitByCassa(int damage);

    void takeDamage(int damage);

    bool is_dead() const { return currentAction == ACTION_DEAD; }
    void die(int _dir);
    void update_death();

    bool has(int32_t a) const { return (attributo & a) != 0; }
    bool blocks_bark(int from_dir) const;     // hook per bau::update()
private:
    void init(const enemy_def& def);
    void update_fantasma();
    void update_pattugliatore();

    void update_physics();
    void update_movement();
    void update_attack();
    void update_graphics();

    // movimenti
    void move_static();
    void move_static_jump();
    void move_patrol();
    void move_chase();
    void move_chase_shy();
    void move_melee();
    void move_ghost();
    void move_ghost_shy();
    void move_turret();
    void move_hopper();
    void move_kiter();
    void move_ambush();
    void move_flyer();
    void move_dasher();
    void move_bouncer();
    void move_blinker();
    void move_sleeper();
    void move_rat();
    // helper
    bool  dog_in_sight() const;
    bool  dog_is_looking_at_me() const;
    bn::fixed dist_to_dog() const;
    bn::fixed disty_to_dog() const;
    void  face_dog();
    void  walk_towards(int d, bn::fixed accel);
    void  fire(int32_t proj_type);
    int32_t pick_projectile() const;
    void throw_aimed_projectile(uint8_t tipoProjec, uint8_t tileIndex,
        bool ignoreGravity, bool ignoreWalls,
        bn::fixed speed);
};

namespace enemy_config {
    constexpr int ARROW_TILE_INDEX = 9;
    constexpr int GRAVITY_ARROW_TILE_INDEX = 24;
    constexpr int FIREBALL_TILE_INDEX = 23;
    constexpr int ORB_TILE_INDEX = 22;

    constexpr int BULLET_TILE_INDEX = 11;
    constexpr bn::fixed BULLET_SPEED = bn::fixed(2.0);

    constexpr int MINA_TILE_INDEX = 25;
    constexpr bn::fixed ARROW_SPEED = bn::fixed(2.0);
    constexpr bn::fixed FIREBALL_SPEED = bn::fixed(1.5);
    // Offset verticale di spawn rispetto al nemico (centro del sprite).
    constexpr bn::fixed SPAWN_Y_OFFSET = bn::fixed(-4);

    // --- TURRET ---
    constexpr int TURRET_FIRE_PERIOD = 90;          // frame tra due colpi
    constexpr bn::fixed TURRET_MUZZLE_X = bn::fixed(14);  // distanza della bocca dal centro, nel verso di dir
    constexpr bn::fixed TURRET_MUZZLE_Y = bn::fixed(4);   // distanza della bocca dal centro, in verticale
    // placeholder: sostituisci con gli indici reali dello spritesheet
    constexpr int TURRET_TILE_A = 20;
    constexpr int TURRET_TILE_B = 21;
    constexpr int TURRET_TILE_C = 22;
    constexpr int TURRET_TILE_D = 23;

    // --- RAT ---
    constexpr int       RAT_TILE_A = 30;
    constexpr bn::fixed RAT_MAX_VX = bn::fixed(2.0);
    constexpr bn::fixed RAT_ACCEL = bn::fixed(0.4);
    constexpr bn::fixed RAT_CHASE_DY = bn::fixed(24);  // insegue solo se dog è circa alla sua altezza
    constexpr int       RAT_LIFE = 20;
    constexpr int       RAT_CONTACT_DAMAGE = 2;
    constexpr int       RAT_FIRE_PERIOD = 90;   // frame minimi tra due colpi del topo


    // --- Coppie di tile (frame t, t+1) dei nemici volanti: sostituisci con gli indici reali ---
    constexpr int FLYER_TILE = 36;
    constexpr int GHOST_TILE = 42;
    constexpr int GHOST_SHY_TILE = 46;
}
