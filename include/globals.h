#pragma once

#include "bn_random.h"
#include "bn_camera_ptr.h"
#include "bn_optional.h"
#include "bn_vector.h"
#include "bn_bg_palettes.h"
#include "bn_sprite_palettes.h"
#include "bn_colors.h"
#include "bn_core.h"
#include "bn_random.h"
#include "bn_keypad.h"
#include "bn_camera_ptr.h"
#include "bn_music_items.h"
#include "bn_sprite_text_generator.h"
#include "game_constants.h"
#include "math.h"
#include "bau.h"
#include "cassa.h"
#include "boss.h"
#include "dog.h"
#include "constanti_fisica.h"
#include <cstdint>

// Forward declaration di tutte le classi di gioco:
// i .cpp che ne hanno bisogno includeranno i rispettivi header.
class bau;
class item;
class enemy;
class dog;
class game_timer;
class cassa;
class boss;
class bomb;

// --- Globali ---
// Definiti in globals.cpp, accessibili ovunque includendo questo file.

extern bn::random              g_rng;
extern bn::optional<bn::camera_ptr> g_camera;

extern bn::optional<bau>       g_bau;
extern bn::optional<bau> g_bau_carico;
extern bn::optional<dog>       g_dog;
extern bn::optional<game_timer> g_timer;

// Il vector di enemy è allocato come optional per evitare
// il costruttore globale con template non banale.
extern bn::optional<bn::vector<enemy*, MAX_ENEMIES>> g_enemies;
extern bn::optional<bn::vector<bomb*, MAX_BOMBS>> g_bombs;
extern bn::optional<bn::vector<item*, MAX_ENEMIES>> g_items;
extern bn::optional<boss> g_boss;
extern bn::optional<bn::vector<cassa*, MAX_CASSE>> g_casse;


class piattaforma;
#define MAX_PIATTAFORME 16
extern bn::optional<bn::vector<piattaforma*, MAX_PIATTAFORME>> g_piattaforme;

class lava_zona;
#define MAX_LAVA 8
extern bn::optional<bn::vector<lava_zona*, MAX_LAVA>> g_lava;

class piattaforma_mobile;
#define MAX_PIATTAFORME_MOBILI 8
extern bn::optional<bn::vector<piattaforma_mobile*, MAX_PIATTAFORME_MOBILI>> g_piattaforme_mobili;

bn::fixed cap(bn::fixed val, bn::fixed max);
bn::fixed capzero(bn::fixed val, bn::fixed max);
int capzero(int val, int max);

#define MAP_HALF_W 1536
#define MAP_HALF_H 256


extern int g_schema;
extern uint32_t g_ostacoli_ticks;

extern int g_shake_ticks;
extern int g_shake_durata;
extern int g_shake_ampiezza;
void screen_shake(int ticks, int ampiezza);

class healthbar;
extern bn::optional<healthbar> g_healthbar;


void g_fade_screen(bool to_black);
void fade_screen_except_dog(bool to_black, bn::sprite_text_generator& text_generator);

class trampolino;
#define MAX_TRAMPOLINI 8
extern bn::optional<bn::vector<trampolino*, MAX_TRAMPOLINI>> g_trampolini;


class scala;
#define MAX_SCALE 8
extern bn::optional<bn::vector<scala*, MAX_SCALE>> g_scale;


template<typename T, int N>
constexpr int array_count(const T(&)[N]) { return N; }
extern uint16_t g_powerup_pending;   // 0 = nessuna animazione; altrimenti l'attributo del power up raccolto

extern bool g_music_on;
extern bool g_difficulty_hard;

#include "bn_regular_bg_ptr.h"

void update_camera(bn::regular_bg_ptr& bg0, bn::regular_bg_ptr& bg1,
    bn::regular_bg_ptr& foreground, bn::regular_bg_ptr& foregroundfg);


extern bn::fixed g_wind_x;      // px/frame, >0 = verso destra
void wind_update();

class wind_fx;
extern bn::optional<wind_fx> g_wind_fx;


class snake;
#define MAX_SNAKES 2
extern bn::optional<bn::vector<snake*, MAX_SNAKES>> g_snakes;


  class spike;
  #define MAX_SPIKES 16
  extern bn::optional<bn::vector<spike*, MAX_SPIKES>> g_spikes;